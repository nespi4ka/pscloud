/* PC preview of the lightweight PS3 runtime: bakes dynamic elements onto the
 * pre-rendered raw assets, so coordinates can be checked without a console. */
#ifdef PSCLOUD_PREVIEW
#include <stdio.h>
#include <string.h>
#include <cairo/cairo.h>

#include "app.h"
#include "font.h"

int ui_preview_load_assets(const char *dir);

static void setup_online(void)
{
    g_app.net_state = NET_ONLINE;
    snprintf(g_app.ip, sizeof(g_app.ip), "192.168.1.42");
    snprintf(g_app.iface, sizeof(g_app.iface), "Wi-Fi");
    g_app.webman_state = WEBMAN_READY;
    g_app.webman_port = 80;
    for (int i = 0; i < SVC_COUNT; i++) {
        g_app.probe[i].state = PROBE_OK;
        g_app.probe[i].started_ms = (int)app_now_ms() - 900;
        snprintf(g_app.probe[i].ip, sizeof(g_app.probe[i].ip), "%s",
                 i == SVC_VK ? "95.163.248.10" : "77.88.55.88");
    }
    g_app.launch_state = LAUNCH_IDLE;
    g_app.overlay = OVERLAY_NONE;
}

static int render_sized(const char *name, const char *outdir, int w, int h)
{
    char path[1024];
    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h);
    cairo_t *cr = cairo_create(surf);
    cairo_font_options_t *fo = cairo_font_options_create();
    cairo_font_options_set_antialias(fo, CAIRO_ANTIALIAS_GRAY);
    cairo_font_options_set_hint_style(fo, CAIRO_HINT_STYLE_NONE);
    cairo_font_options_set_hint_metrics(fo, CAIRO_HINT_METRICS_OFF);
    cairo_set_font_options(cr, fo);
    cairo_font_options_destroy(fo);

    ui_draw(cr, w, h, (uint64_t)(uint32_t)app_now_ms());

    snprintf(path, sizeof(path), "%s/%s.png", outdir, name);
    cairo_surface_write_to_png(surf, path);
    cairo_destroy(cr);
    cairo_surface_destroy(surf);
    printf("wrote %s\n", path);
    return 0;
}

static int render(const char *name, const char *outdir)
{
    return render_sized(name, outdir, 1280, 720);
}

int main(int argc, char **argv)
{
    const char *outdir = argc > 1 ? argv[1] : "build-preview";
    if (font_init() != 0) return 1;
    if (ui_preview_load_assets("data") != 0) return 1;

    /* Home, VK selected, VK ok / Yandex error (also test the 1080p scaler path) */
    ui_init();
    setup_online();
    g_app.selected = SVC_VK;
    g_app.probe[SVC_YANDEX].state = PROBE_FAIL_TCP;
    render("runtime_home_vk", outdir);
    render_sized("runtime_home_vk_1080", outdir, 1920, 1080);

    /* Home, Yandex selected, webMAN missing */
    ui_init();
    setup_online();
    g_app.selected = SVC_YANDEX;
    g_app.webman_state = WEBMAN_MISSING;

    render("runtime_home_yandex", outdir);

    /* Home, offline */
    ui_init();
    g_app.net_state = NET_OFFLINE;
    g_app.iface[0] = 0;
    g_app.webman_state = WEBMAN_MISSING;
    g_app.probe[SVC_VK].state = PROBE_IDLE;
    g_app.probe[SVC_YANDEX].state = PROBE_IDLE;
    render("runtime_home_offline", outdir);

    /* Detail VK, all good */
    ui_init();
    setup_online();
    g_app.screen = SCREEN_DETAIL;
    g_app.detail_service = SVC_VK;
    render("runtime_detail_vk", outdir);

    /* Detail Yandex, loading */
    ui_init();
    setup_online();
    g_app.screen = SCREEN_DETAIL;
    g_app.detail_service = SVC_YANDEX;
    g_app.webman_state = WEBMAN_CHECKING;
    g_app.probe[SVC_YANDEX].state = PROBE_TCP;
    g_app.probe[SVC_YANDEX].started_ms = (int)(uint32_t)app_now_ms();
    render("runtime_detail_yandex_loading", outdir);

    /* Detail Yandex, webMAN missing + error overlay */
    ui_init();
    setup_online();
    g_app.screen = SCREEN_DETAIL;
    g_app.detail_service = SVC_YANDEX;
    g_app.webman_state = WEBMAN_MISSING;
    g_app.launch_state = LAUNCH_NO_WEBMAN;
    g_app.overlay = OVERLAY_LAUNCH_ERR;
    render("runtime_launch_err", outdir);

    /* Help overlay */
    ui_init();
    setup_online();
    g_app.overlay = OVERLAY_HELP;
    render("runtime_help", outdir);

    /* Launch ok overlay */
    ui_init();
    setup_online();
    g_app.screen = SCREEN_DETAIL;
    g_app.detail_service = SVC_YANDEX;
    g_app.launch_state = LAUNCH_SUCCESS;
    g_app.overlay = OVERLAY_LAUNCH_OK;
    g_app.launch_started_ms = (int)(uint32_t)app_now_ms();
    render("runtime_launch_ok", outdir);

    font_shutdown();
    return 0;
}
#endif
