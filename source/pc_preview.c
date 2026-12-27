#ifdef PSCLOUD_PREVIEW
/* PC preview renderer: draws the same UI as the PS3 build to PNG files.
 * Build: see tools/build_preview.sh
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cairo/cairo.h>

#include "app.h"
#include "font.h"

static void setup_online(void)
{
    g_app.net_state = NET_ONLINE;
    snprintf(g_app.ip, sizeof(g_app.ip), "192.168.1.42");
    snprintf(g_app.iface, sizeof(g_app.iface), "Wi-Fi");
}

static void set_probe(int idx, int state, const char *ip)
{
    g_app.probe[idx].state = state;
    g_app.probe[idx].started_ms = (int)app_now_ms() - 900;
    snprintf(g_app.probe[idx].ip, sizeof(g_app.probe[idx].ip), "%s", ip ? ip : "");
}

static void scene_home(int yandex_sel, int mode)
{
    ui_init();
    setup_online();
    g_app.webman_state = WEBMAN_READY;
    g_app.webman_port = 80;
    set_probe(SVC_VK, PROBE_OK, "95.163.248.10");
    set_probe(SVC_YANDEX, PROBE_OK, "77.88.55.88");
    if (mode == 1) {
        /* Yandex unavailable, no webMAN */
        g_app.webman_state = WEBMAN_MISSING;
        set_probe(SVC_YANDEX, PROBE_FAIL_TCP, "77.88.55.88");
    } else if (mode == 2) {
        /* offline */
        g_app.net_state = NET_OFFLINE;
        g_app.iface[0] = 0;
        g_app.ip[0] = 0;
        set_probe(SVC_VK, PROBE_IDLE, "");
        set_probe(SVC_YANDEX, PROBE_IDLE, "");
        g_app.webman_state = WEBMAN_MISSING;
    } else if (mode == 3) {
        /* checking */
        g_app.webman_state = WEBMAN_CHECKING;
        set_probe(SVC_VK, PROBE_TCP, "");
        set_probe(SVC_YANDEX, PROBE_DNS, "");
    }
    g_app.selected = yandex_sel ? SVC_YANDEX : SVC_VK;
    g_app.sel_anim[SVC_VK] = yandex_sel ? 0 : 1000;
    g_app.sel_anim[SVC_YANDEX] = yandex_sel ? 1000 : 0;
    g_app.fade = 1000;
}

static void scene_detail(int idx, int webman, int probe_state, int overlay, int launch)
{
    ui_init();
    setup_online();
    g_app.webman_state = webman;
    g_app.webman_port = 80;
    g_app.probe[SVC_VK].state = PROBE_OK;
    g_app.probe[SVC_VK].started_ms = (int)app_now_ms() - 900;
    snprintf(g_app.probe[SVC_VK].ip, sizeof(g_app.probe[SVC_VK].ip), "95.163.248.10");
    g_app.probe[SVC_YANDEX].state = PROBE_OK;
    g_app.probe[SVC_YANDEX].started_ms = (int)app_now_ms() - 900;
    snprintf(g_app.probe[SVC_YANDEX].ip, sizeof(g_app.probe[SVC_YANDEX].ip), "77.88.55.88");
    set_probe(idx, probe_state, idx == SVC_VK ? "95.163.248.10" : "77.88.55.88");
    g_app.screen = SCREEN_DETAIL;
    g_app.detail_service = idx;
    g_app.overlay = overlay;
    g_app.launch_state = launch;
    g_app.launch_started_ms = (int)app_now_ms() - 500;
    g_app.fade = 1000;
    g_app.sel_anim[SVC_VK] = 1000;
}

static int render(const char *path, int w, int h, uint64_t t_ms)
{
    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h);
    cairo_t *cr = cairo_create(surf);
    cairo_font_options_t *fo = cairo_font_options_create();
    cairo_font_options_set_antialias(fo, CAIRO_ANTIALIAS_GRAY);
    cairo_font_options_set_hint_style(fo, CAIRO_HINT_STYLE_NONE);
    cairo_font_options_set_hint_metrics(fo, CAIRO_HINT_METRICS_OFF);
    cairo_set_font_options(cr, fo);
    cairo_font_options_destroy(fo);

    ui_draw(cr, w, h, t_ms);
    cairo_destroy(cr);
    cairo_status_t st = cairo_surface_write_to_png(surf, path);
    cairo_surface_destroy(surf);
    if (st != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "write %s failed: %s\n", path, cairo_status_to_string(st));
        return 1;
    }
    printf("wrote %s\n", path);
    return 0;
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "preview";
    int w = argc > 2 ? atoi(argv[2]) : 1280;
    int h = argc > 3 ? atoi(argv[3]) : 720;
    uint64_t t = 123456;
    char path[1024];

    if (font_init() != 0) {
        fprintf(stderr, "font_init failed\n");
        return 1;
    }

    scene_home(0, 0);
    snprintf(path, sizeof(path), "%s/home.png", out);
    render(path, w, h, t);

    scene_home(1, 1);
    snprintf(path, sizeof(path), "%s/home_yandex.png", out);
    render(path, w, h, t);

    scene_home(0, 2);
    snprintf(path, sizeof(path), "%s/home_offline.png", out);
    render(path, w, h, t);

    scene_home(1, 3);
    snprintf(path, sizeof(path), "%s/home_checking.png", out);
    render(path, w, h, t);

    scene_detail(SVC_VK, WEBMAN_READY, PROBE_OK, OVERLAY_NONE, LAUNCH_IDLE);
    snprintf(path, sizeof(path), "%s/detail_vk.png", out);
    render(path, w, h, t);

    scene_detail(SVC_YANDEX, WEBMAN_READY, PROBE_OK, OVERLAY_NONE, LAUNCH_IDLE);
    snprintf(path, sizeof(path), "%s/detail_yandex.png", out);
    render(path, w, h, t);

    scene_home(0, 0);
    g_app.overlay = OVERLAY_HELP;
    snprintf(path, sizeof(path), "%s/help.png", out);
    render(path, w, h, t);

    scene_detail(SVC_VK, WEBMAN_MISSING, PROBE_OK, OVERLAY_LAUNCH_ERR, LAUNCH_NO_WEBMAN);
    snprintf(path, sizeof(path), "%s/launch_error.png", out);
    render(path, w, h, t);

    scene_detail(SVC_YANDEX, WEBMAN_READY, PROBE_OK, OVERLAY_LAUNCH_OK, LAUNCH_SUCCESS);
    snprintf(path, sizeof(path), "%s/launch_ok.png", out);
    render(path, w, h, t);

    font_shutdown();
    return 0;
}
#endif /* PSCLOUD_PREVIEW */
