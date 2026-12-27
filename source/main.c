/* PS Cloud - native PS3 launcher for VK Cloud Gaming and Yandex Igromir. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <ppu-types.h>
#include <sys/process.h>
#include <sysutil/sysutil.h>
#include <io/pad.h>
#include <cairo/cairo.h>

#include "app.h"
#include "font.h"
#include "rsx.h"

SYS_PROCESS_PARAM(1001, 0x100000)

static volatile int g_running = 1;

static void sysutil_callback(u64 status, u64 param, void *usrdata)
{
    (void)param;
    (void)usrdata;
    if (status == SYSUTIL_EXIT_GAME) g_running = 0;
}

static unsigned int read_pad(int *stick_x, int *stick_y)
{
    padInfo info;
    padData d;
    unsigned int raw = 0;

    *stick_x = 0;
    *stick_y = 0;
    if (ioPadGetInfo(&info) != 0) return 0;

    for (int i = 0; i < MAX_PADS && i < (int)info.max; i++) {
        if (!info.status[i]) continue;
        memset(&d, 0, sizeof(d));
        if (ioPadGetData((u32)i, &d) != 0) continue;
        if (d.len == 0) continue;

        if (d.BTN_UP)     raw |= PAD_UP;
        if (d.BTN_DOWN)   raw |= PAD_DOWN;
        if (d.BTN_LEFT)   raw |= PAD_LEFT;
        if (d.BTN_RIGHT)  raw |= PAD_RIGHT;
        if (d.BTN_CROSS)  raw |= PAD_CROSS;
        if (d.BTN_CIRCLE) raw |= PAD_CIRCLE;
        if (d.BTN_TRIANGLE) raw |= PAD_TRI;
        if (d.BTN_SQUARE) raw |= PAD_SQUARE;
        if (d.BTN_START)  raw |= PAD_START;
        if (d.BTN_SELECT) raw |= PAD_SELECT;

        *stick_x = ((int)d.ANA_L_H - 128) * 100 / 127;
        *stick_y = ((int)d.ANA_L_V - 128) * 100 / 127;
        break;
    }
    return raw;
}

int main(int argc, char **argv)
{
    RsxState rsx;
    unsigned int prev_raw = 0;
    cairo_font_options_t *fo;

    (void)argc;
    (void)argv;
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("[pscloud] " APP_NAME " " APP_VERSION " starting\n");

    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, sysutil_callback, NULL);

    if (rsx_init(&rsx) != 0) {
        printf("[pscloud] rsx_init failed\n");
        sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
        return 1;
    }
    if (font_init() != 0) {
        printf("[pscloud] font_init failed\n");
        rsx_shutdown(&rsx);
        sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
        return 1;
    }

    ioPadInit(7);
    ui_init();
    app_net_init();

    fo = cairo_font_options_create();
    cairo_font_options_set_antialias(fo, CAIRO_ANTIALIAS_GRAY);
    cairo_font_options_set_hint_style(fo, CAIRO_HINT_STYLE_NONE);
    cairo_font_options_set_hint_metrics(fo, CAIRO_HINT_METRICS_OFF);

    while (g_running && !g_app.exit_requested) {
        unsigned int raw, pressed;
        int sx = 0, sy = 0;
        uint64_t now;
        cairo_surface_t *surf;
        cairo_t *cr;

        sysUtilCheckCallback();
        app_net_poll();

        now = app_now_ms();
        ui_tick(now);

        raw = read_pad(&sx, &sy);
        pressed = raw & ~prev_raw;
        prev_raw = raw;
        if (pressed) ui_input(pressed, sx, sy);
        if (g_app.exit_requested || !g_running) break;

        int fw = rsx.buf[rsx.current].width;
        int fh = rsx.buf[rsx.current].height;
        rsx_begin_frame(&rsx);
        surf = cairo_image_surface_create_for_data((unsigned char *)rsx.buf[rsx.current].ptr,
                                                   CAIRO_FORMAT_RGB24,
                                                   fw, fh, fw * 4);
        if (surf && cairo_surface_status(surf) == CAIRO_STATUS_SUCCESS) {
            cr = cairo_create(surf);
            if (cr) {
                cairo_set_font_options(cr, fo);
                ui_draw(cr, fw, fh, now);
                cairo_destroy(cr);
            }
        }
        if (surf) cairo_surface_destroy(surf);
        rsx_present(&rsx);
    }

    printf("[pscloud] exiting\n");
    cairo_font_options_destroy(fo);
    app_net_shutdown();
    ioPadEnd();
    ui_shutdown();
    font_shutdown();
    rsx_shutdown(&rsx);
    sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
    return 0;
}
