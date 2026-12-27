/* PS Cloud - two-buffer RSX display setup.
 *
 * The flip handshake follows the pattern proven on real PS3 hardware:
 *   videoConfigure(..., blocking=1) -> wait until video state is ready ->
 *   wait for RSX idle -> allocate buffers -> set target 0;
 *   each present: wait for the previous flip, reset status, queue flip,
 *   flush, queue wait-flip, switch target to the other buffer.
 * Staying in the mode already chosen by the XMB avoids a mode switch at
 * startup; 1080p and other modes are handled by the UI scaler.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <malloc.h>

#include <ppu-types.h>
#include <rsx/rsx.h>
#include <rsx/gcm_sys.h>
#include <sysutil/video.h>

#include "rsx.h"
#include "log.h"

#define CB_SIZE   0x100000
#define HOST_SIZE (32 * 1024 * 1024)
#define LABEL_IDX 255

static gcmContextData *g_ctx;
static u32 g_depth_pitch;
static u32 g_depth_offset;
static u32 g_label_val = 1;
static int g_first_flip = 1;

static void video_wait_ready(const char *what)
{
    videoState st;
    int i;

    /* 2 seconds ceiling; a real mode change takes a few hundred ms. */
    for (i = 0; i < 200; i++) {
        if (videoGetState(0, 0, &st) != 0) return;
        /* 2 = preparing (SDK), 3 = busy (PSL1GHT header): wait for both. */
        if (st.state != 2 && st.state != 3) {
            if (i) plog("[rsx] video ready after %d ms (%s, state=%u)", i * 10, what, (unsigned)st.state);
            return;
        }
        usleep(10000);
    }
    plog("[rsx] video still busy after 2 s (%s, state=%u)", what, (unsigned)st.state);
}

static void wait_flip(void)
{
    int guard = 0;
    while (gcmGetFlipStatus() != 0) {
        usleep(200);
        if (++guard > 10000) { /* ~2 s safety net against a lost flip */
            plog("[rsx] wait_flip timeout");
            break;
        }
    }
}

static void wait_rsx_idle(void)
{
    /* Same two-label handshake as the PSL1GHT samples: queue write+wait for
     * N, queue write N+1, flush, and wait until the RSX has reached N+1. */
    u32 v1 = g_label_val++;
    u32 v2 = g_label_val++;
    rsxSetWriteBackendLabel(g_ctx, LABEL_IDX, v1);
    rsxSetWaitLabel(g_ctx, LABEL_IDX, v1);
    rsxSetWriteBackendLabel(g_ctx, LABEL_IDX, v2);
    rsxFlushBuffer(g_ctx);
    while (*(vu32 *)gcmGetLabelAddress(LABEL_IDX) != v2) usleep(30);
}

static int make_buffer(RsxBuffer *b, int w, int h, int id)
{
    u32 pitch = (u32)w * 4;
    u32 size = pitch * (u32)h;

    b->ptr = (unsigned int *)rsxMemalign(64, size);
    if (!b->ptr) return 0;
    if (rsxAddressToOffset(b->ptr, &b->offset) != 0) {
        rsxFree(b->ptr);
        b->ptr = NULL;
        return 0;
    }
    if (gcmSetDisplayBuffer(id, b->offset, pitch, (u16)w, (u16)h) != 0) {
        plog("[rsx] gcmSetDisplayBuffer(%d) failed", id);
        rsxFree(b->ptr);
        b->ptr = NULL;
        return 0;
    }
    b->width = w;
    b->height = h;
    b->id = id;
    return 1;
}

static void set_target(RsxBuffer *b)
{
    gcmSurface sf;
    memset(&sf, 0, sizeof(sf));
    sf.colorFormat = GCM_SURFACE_X8R8G8B8;
    sf.colorTarget = GCM_SURFACE_TARGET_0;
    sf.colorLocation[0] = GCM_LOCATION_RSX;
    sf.colorOffset[0] = b->offset;
    sf.colorPitch[0] = g_depth_pitch;
    sf.colorLocation[1] = GCM_LOCATION_RSX;
    sf.colorLocation[2] = GCM_LOCATION_RSX;
    sf.colorLocation[3] = GCM_LOCATION_RSX;
    sf.colorOffset[1] = 0;
    sf.colorOffset[2] = 0;
    sf.colorOffset[3] = 0;
    sf.colorPitch[1] = 64;
    sf.colorPitch[2] = 64;
    sf.colorPitch[3] = 64;
    sf.depthFormat = GCM_SURFACE_ZETA_Z24S8;
    sf.depthLocation = GCM_LOCATION_RSX;
    sf.depthOffset = g_depth_offset;
    sf.depthPitch = g_depth_pitch;
    sf.type = GCM_TEXTURE_LINEAR;
    sf.antiAlias = GCM_SURFACE_CENTER_1;
    sf.width = (u16)b->width;
    sf.height = (u16)b->height;
    sf.x = 0;
    sf.y = 0;
    rsxSetSurface(g_ctx, &sf);
}

static s32 configure_mode(u8 res_id, u8 aspect, u32 pitch)
{
    videoConfiguration vcfg;

    memset(&vcfg, 0, sizeof(vcfg));
    vcfg.resolution = res_id;
    vcfg.format = VIDEO_BUFFER_FORMAT_XRGB;
    vcfg.pitch = pitch;
    vcfg.aspect = aspect;

    wait_rsx_idle();
    /* blocking=1: do not touch RSX/framebuffers while the video engine is
     * still reconfiguring (this was the cause of black screens at 1080p). */
    s32 rval = videoConfigure(0, &vcfg, NULL, 1);
    if (rval != 0) {
        plog("[rsx] videoConfigure(res=%u) failed: 0x%08x", (unsigned)res_id, (unsigned)rval);
        return rval;
    }
    video_wait_ready("after configure");
    wait_rsx_idle();
    return 0;
}

int rsx_init(RsxState *st)
{
    videoState state;
    videoResolution res;
    unsigned int *depth;
    int w, h;
    u8 cur_res, cur_aspect;
    u32 cur_pitch;
    s32 avail720;
    int configured = 0;

    memset(st, 0, sizeof(*st));
    st->host_addr = memalign(1024 * 1024, HOST_SIZE);
    if (!st->host_addr) return -1;

    if (rsxInit(&g_ctx, CB_SIZE, HOST_SIZE, st->host_addr) != 0 || !g_ctx) {
        plog("[rsx] rsxInit failed");
        free(st->host_addr);
        st->host_addr = NULL;
        return -1;
    }

    video_wait_ready("at start");
    if (videoGetState(0, 0, &state) != 0) goto fail;
    if (videoGetResolution(state.displayMode.resolution, &res) != 0) goto fail;
    cur_res = state.displayMode.resolution;
    cur_aspect = state.displayMode.aspect;
    cur_pitch = (u32)res.width * 4;

    /* The UI is authored at 1280x720 and copies the base image straight into
     * the framebuffer in that mode.  Ask the video engine for 720p (blocking
     * and fully waited, so it is safe at 1080p); the PS3/TV scaler handles
     * the TV output.  If 720p is unavailable, stay in the XMB mode and let
     * the UI scale in software. */
    avail720 = videoGetResolutionAvailability(0, VIDEO_RESOLUTION_720, VIDEO_ASPECT_AUTO, 0);
    plog("[rsx] current resId=%u (%ux%u), 720p available=%d", (unsigned)cur_res, res.width, res.height, (int)avail720);
    if (avail720 == 1) {
        if (configure_mode(VIDEO_RESOLUTION_720, VIDEO_ASPECT_AUTO, 1280 * 4) == 0) {
            configured = 1;
            plog("[rsx] switched to 720p for fast direct rendering");
        }
    }
    if (!configured) {
        if (configure_mode(cur_res, cur_aspect, cur_pitch) != 0) goto fail;
    }

    if (videoGetState(0, 0, &state) != 0) goto fail;
    if (videoGetResolution(state.displayMode.resolution, &res) != 0) goto fail;
    w = res.width;
    h = res.height;
    if (!w || !h) goto fail;
    plog("[rsx] mode resId=%u -> %dx%d (%s)", (unsigned)state.displayMode.resolution, w, h,
         (w == 1280 && h == 720) ? "direct" : "scaled");

    gcmSetFlipMode(GCM_FLIP_VSYNC);
    g_depth_pitch = (u32)w * 4;
    depth = (unsigned int *)rsxMemalign(64, (size_t)g_depth_pitch * (size_t)h);
    if (!depth) goto fail;
    if (rsxAddressToOffset(depth, &g_depth_offset) != 0) goto fail;

    if (!make_buffer(&st->buf[0], w, h, 0)) goto fail;
    if (!make_buffer(&st->buf[1], w, h, 1)) goto fail;
    memset(st->buf[0].ptr, 0, (size_t)w * (size_t)h * 4);
    memset(st->buf[1].ptr, 0, (size_t)w * (size_t)h * 4);

    gcmResetFlipStatus();
    st->context = g_ctx;
    st->current = 0;
    st->ready = 1;
    g_first_flip = 1;
    set_target(&st->buf[0]);
    plog("[rsx] display %dx%d ready", w, h);
    return 0;

fail:
    plog("[rsx] init failed");
    if (g_ctx) {
        rsxFinish(g_ctx, 0);
        g_ctx = NULL;
    }
    free(st->host_addr);
    st->host_addr = NULL;
    return -1;
}

void rsx_begin_frame(RsxState *st)
{
    /* The render target for this frame was selected at init / after the
     * previous flip; nothing to do here. */
    (void)st;
}

void rsx_present(RsxState *st)
{
    RsxBuffer *cur = &st->buf[st->current];

    if (!g_first_flip) wait_flip();
    gcmResetFlipStatus();

    if (gcmSetFlip(g_ctx, cur->id) == 0) {
        rsxFlushBuffer(g_ctx);
        gcmSetWaitFlip(g_ctx);
    } else {
        plog("[rsx] gcmSetFlip failed for buffer %d", cur->id);
        rsxFlushBuffer(g_ctx);
    }

    st->current ^= 1;
    set_target(&st->buf[st->current]);
    g_first_flip = 0;
}

void rsx_shutdown(RsxState *st)
{
    if (!st->ready) return;
    gcmSetWaitFlip(g_ctx);
    rsxFinish(g_ctx, 1);
    g_ctx = NULL;
    free(st->host_addr);
    st->host_addr = NULL;
    st->ready = 0;
}
