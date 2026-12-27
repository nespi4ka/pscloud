/* PC asset baker: renders static 1280x720 screens with the full Cairo UI and
 * writes big-endian XRGB raw images for the PS3 runtime, plus PNG previews.
 */
#ifdef PSCLOUD_PREVIEW
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cairo/cairo.h>

#include "app.h"
#include "font.h"

extern int g_bake_static;

static void setup_online(void)
{
    g_app.net_state = NET_ONLINE;
    snprintf(g_app.ip, sizeof(g_app.ip), "192.168.1.42");
    snprintf(g_app.iface, sizeof(g_app.iface), "Wi-Fi");
    g_app.webman_state = WEBMAN_READY;
    g_app.webman_port = 80;
    for (int i = 0; i < SVC_COUNT; i++) {
        g_app.probe[i].state = PROBE_OK;
        g_app.probe[i].started_ms = 1000;
        snprintf(g_app.probe[i].ip, sizeof(g_app.probe[i].ip), "%s",
                 i == SVC_VK ? "95.163.248.10" : "77.88.55.88");
    }
    g_app.fade = 1000;
    g_app.launch_state = LAUNCH_IDLE;
    g_app.overlay = OVERLAY_NONE;
}

static void base_home(int selected)
{
    ui_init();
    setup_online();
    g_app.screen = SCREEN_HOME;
    g_app.selected = selected;
    g_app.sel_anim[SVC_VK] = selected == SVC_VK ? 1000 : 0;
    g_app.sel_anim[SVC_YANDEX] = selected == SVC_YANDEX ? 1000 : 0;
}

static void base_detail(int svc)
{
    ui_init();
    setup_online();
    g_app.screen = SCREEN_DETAIL;
    g_app.detail_service = svc;
    g_app.selected = svc;
    g_app.sel_anim[svc] = 1000;
}

static int write_asset(const char *name, const char *raw_dir, const char *png_dir)
{
    const int W = 1280, H = 720;
    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
    cairo_t *cr = cairo_create(surf);
    cairo_font_options_t *fo = cairo_font_options_create();
    cairo_font_options_set_antialias(fo, CAIRO_ANTIALIAS_GRAY);
    cairo_font_options_set_hint_style(fo, CAIRO_HINT_STYLE_NONE);
    cairo_font_options_set_hint_metrics(fo, CAIRO_HINT_METRICS_OFF);
    cairo_set_font_options(cr, fo);
    cairo_font_options_destroy(fo);

    ui_draw(cr, W, H, 123456);
    cairo_destroy(cr);
    cairo_surface_flush(surf);

    unsigned char *data = cairo_image_surface_get_data(surf);
    int stride = cairo_image_surface_get_stride(surf);
    char path[1024];

    snprintf(path, sizeof(path), "%s/%s.raw", raw_dir, name);
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "cannot write %s\n", path);
        cairo_surface_destroy(surf);
        return 1;
    }
    unsigned char row[1280 * 4];
    for (int y = 0; y < H; y++) {
        const unsigned int *src = (const unsigned int *)(data + y * stride);
        for (int x = 0; x < W; x++) {
            unsigned int px = src[x];
            row[x * 4 + 0] = 0;
            row[x * 4 + 1] = (unsigned char)((px >> 16) & 0xFF);
            row[x * 4 + 2] = (unsigned char)((px >> 8) & 0xFF);
            row[x * 4 + 3] = (unsigned char)(px & 0xFF);
        }
        fwrite(row, 1, sizeof(row), f);
    }
    fclose(f);

    snprintf(path, sizeof(path), "%s/%s.png", png_dir, name);
    cairo_surface_write_to_png(surf, path);
    cairo_surface_destroy(surf);
    printf("baked %s\n", name);
    return 0;
}

int main(int argc, char **argv)
{
    const char *raw_dir = argc > 1 ? argv[1] : "data";
    const char *png_dir = argc > 2 ? argv[2] : "docs/bake";
    int rc = 0;

    if (font_init() != 0) return 1;
    g_bake_static = 1;

    base_home(SVC_VK);
    rc |= write_asset("ui_home_vk", raw_dir, png_dir);

    base_home(SVC_YANDEX);
    rc |= write_asset("ui_home_yandex", raw_dir, png_dir);

    base_detail(SVC_VK);
    rc |= write_asset("ui_detail_vk", raw_dir, png_dir);

    base_detail(SVC_YANDEX);
    rc |= write_asset("ui_detail_yandex", raw_dir, png_dir);

    base_home(SVC_VK);
    g_app.overlay = OVERLAY_HELP;
    rc |= write_asset("ui_help", raw_dir, png_dir);

    base_detail(SVC_YANDEX);
    g_app.overlay = OVERLAY_LAUNCH_OK;
    g_app.launch_state = LAUNCH_SUCCESS;
    rc |= write_asset("ui_launch_ok", raw_dir, png_dir);

    base_detail(SVC_VK);
    g_app.overlay = OVERLAY_LAUNCH_ERR;
    g_app.launch_state = LAUNCH_NO_WEBMAN;
    rc |= write_asset("ui_launch_err", raw_dir, png_dir);

    font_shutdown();
    return rc;
}
#endif /* PSCLOUD_PREVIEW */
