/* Minimal two-buffer RSX display setup for the PS Cloud Cairo UI. */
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
    gcmResetFlipStatus();
}

static int flip_buffer(int id)
{
    if (gcmSetFlip(g_ctx, id) == 0) {
        rsxFlushBuffer(g_ctx);
        gcmSetWaitFlip(g_ctx);
        return 1;
    }
    plog("[rsx] gcmSetFlip failed for buffer %d", id);
    return 0;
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
    sf.depthFormat = GCM_SURFACE_ZETA_Z16;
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

int rsx_init(RsxState *st)
{
    videoState state;
    videoConfiguration vcfg;
    videoResolution res;
    unsigned int *depth;
    int w, h;

    memset(st, 0, sizeof(*st));
    st->host_addr = memalign(1024 * 1024, HOST_SIZE);
    if (!st->host_addr) return -1;

    if (rsxInit(&g_ctx, CB_SIZE, HOST_SIZE, st->host_addr) != 0 || !g_ctx) {
        free(st->host_addr);
        return -1;
    }

    if (videoGetState(0, 0, &state) != 0) goto fail;
    if (videoGetResolution(state.displayMode.resolution, &res) != 0) goto fail;

    memset(&vcfg, 0, sizeof(vcfg));
    vcfg.resolution = state.displayMode.resolution;
    vcfg.format = VIDEO_BUFFER_FORMAT_XRGB;
    vcfg.pitch = res.width * 4;
    vcfg.aspect = state.displayMode.aspect;

    /* Stay in the display mode chosen by the XMB / user.  Forcing another
     * resolution here can black-screen some TVs, so non-720p modes are
     * handled by the UI scaler instead. */
    wait_rsx_idle();
    if (videoConfigure(0, &vcfg, NULL, 0) != 0) {
        plog("[rsx] videoConfigure failed (res=%d)", vcfg.resolution);
        goto fail;
    }
    if (videoGetState(0, 0, &state) != 0) goto fail;
    if (videoGetResolution(state.displayMode.resolution, &res) != 0) goto fail;

    w = res.width;
    h = res.height;
    plog("[rsx] mode resId=%d -> %dx%d", vcfg.resolution, w, h);

    gcmSetFlipMode(GCM_FLIP_VSYNC);
    g_depth_pitch = (u32)w * 4;
    depth = (unsigned int *)rsxMemalign(64, (size_t)g_depth_pitch * (size_t)h * 2);
    if (!depth) goto fail;
    if (rsxAddressToOffset(depth, &g_depth_offset) != 0) goto fail;
    gcmResetFlipStatus();

    if (!make_buffer(&st->buf[0], w, h, 0)) goto fail;
    if (!make_buffer(&st->buf[1], w, h, 1)) goto fail;
    memset(st->buf[0].ptr, 0, (size_t)w * (size_t)h * 4);
    memset(st->buf[1].ptr, 0, (size_t)w * (size_t)h * 4);

    st->context = g_ctx;
    st->current = 0;
    st->ready = 1;
    plog("[rsx] display %dx%d ready", w, h);
    flip_buffer(st->buf[1].id);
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
    set_target(&st->buf[st->current]);
    wait_flip();
}

void rsx_present(RsxState *st)
{
    flip_buffer(st->buf[st->current].id);
    st->current ^= 1;
}

void rsx_shutdown(RsxState *st)
{
    if (!st->ready) return;
    gcmSetWaitFlip(g_ctx);
    for (int i = 0; i < 2; i++) {
        if (st->buf[i].ptr) {
            rsxFree(st->buf[i].ptr);
            st->buf[i].ptr = NULL;
        }
    }
    rsxFinish(g_ctx, 1);
    g_ctx = NULL;
    free(st->host_addr);
    st->host_addr = NULL;
    st->ready = 0;
}
