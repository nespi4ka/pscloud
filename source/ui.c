/* PS Cloud - lightweight PS3 runtime UI.
 *
 * Static screens are pre-rendered at build time (see tools/bake_assets.sh) and
 * embedded as big-endian XRGB images.  This file only blits the right base
 * image and paints the few live elements (top pills, service statuses,
 * connection rows) with Cairo.  Nothing is redrawn until state changes, which
 * keeps the UI fast on the PS3 PPU.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

#include <cairo/cairo.h>

#include "app.h"
#include "font.h"

AppState g_app;

#define ASSET_W 1280
#define ASSET_H 720
#define ASSET_BYTES (ASSET_W * ASSET_H * 4)

enum {
    ASSET_HOME_VK = 0,
    ASSET_HOME_YANDEX,
    ASSET_DETAIL_VK,
    ASSET_DETAIL_YANDEX,
    ASSET_HELP,
    ASSET_LAUNCH_OK,
    ASSET_LAUNCH_ERR,
    ASSET_COUNT
};

#ifdef PSCLOUD_PREVIEW
/* PC preview: load the big-endian raw assets from disk and byte-swap them to
 * native RGB24 pixels. */
static unsigned char *g_asset_bufs[ASSET_COUNT];
static const unsigned char *k_assets[ASSET_COUNT];

static const char *const k_asset_names[ASSET_COUNT] = {
    "ui_home_vk.raw", "ui_home_yandex.raw", "ui_detail_vk.raw", "ui_detail_yandex.raw",
    "ui_help.raw", "ui_launch_ok.raw", "ui_launch_err.raw"
};

int ui_preview_load_assets(const char *dir)
{
    for (int i = 0; i < ASSET_COUNT; i++) {
        char path[1024];
        FILE *f;
        snprintf(path, sizeof(path), "%s/%s", dir, k_asset_names[i]);
        f = fopen(path, "rb");
        if (!f) { fprintf(stderr, "cannot open %s\n", path); return -1; }
        g_asset_bufs[i] = (unsigned char *)malloc(ASSET_BYTES);
        if (!g_asset_bufs[i] || fread(g_asset_bufs[i], 1, ASSET_BYTES, f) != ASSET_BYTES) {
            fclose(f);
            return -1;
        }
        fclose(f);
        unsigned int *px = (unsigned int *)g_asset_bufs[i];
        for (int p = 0; p < ASSET_W * ASSET_H; p++) {
            unsigned int v = px[p];
            px[p] = ((v & 0xFFu) << 24) | ((v & 0xFF00u) << 8) | ((v >> 8) & 0xFF00u) | ((v >> 24) & 0xFFu);
        }
        k_assets[i] = g_asset_bufs[i];
    }
    return 0;
}
#else
extern const unsigned char ui_home_vk_raw[];
extern const unsigned char ui_home_yandex_raw[];
extern const unsigned char ui_detail_vk_raw[];
extern const unsigned char ui_detail_yandex_raw[];
extern const unsigned char ui_help_raw[];
extern const unsigned char ui_launch_ok_raw[];
extern const unsigned char ui_launch_err_raw[];

static const unsigned char *const k_assets[ASSET_COUNT] = {
    ui_home_vk_raw,
    ui_home_yandex_raw,
    ui_detail_vk_raw,
    ui_detail_yandex_raw,
    ui_help_raw,
    ui_launch_ok_raw,
    ui_launch_err_raw
};
#endif

/* Composition buffer used only when the framebuffer is not 1280x720
 * (allocated on demand, so the normal 720p path does not reserve 3.7 MB). */
static unsigned int *g_canvas;
static volatile int g_dirty = 1;
static int g_stick_latch = 0;

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define C_TEXT_R 0.969
#define C_TEXT_G 0.976
#define C_TEXT_B 1.000
#define C_SEC_R  0.682
#define C_SEC_G  0.710
#define C_SEC_B  0.796
#define C_MUT_R  0.490
#define C_MUT_G  0.529
#define C_MUT_B  0.643

/* ------------------------------------------------------------------ */
/* Cairo helpers (live elements only)                                 */
/* ------------------------------------------------------------------ */

static void col(cairo_t *cr, double r, double g, double b, double a)
{
    cairo_set_source_rgba(cr, r, g, b, a);
}

static void rrect(cairo_t *cr, double x, double y, double w, double h, double r)
{
    if (r > w * 0.5) r = w * 0.5;
    if (r > h * 0.5) r = h * 0.5;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI * 0.5, 0.0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0.0, M_PI * 0.5);
    cairo_arc(cr, x + r, y + h - r, r, M_PI * 0.5, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, M_PI * 1.5);
    cairo_close_path(cr);
}

static void fill_rrect(cairo_t *cr, double x, double y, double w, double h, double r,
                       double rr, double gg, double bb, double aa)
{
    rrect(cr, x, y, w, h, r);
    col(cr, rr, gg, bb, aa);
    cairo_fill(cr);
}

static void stroke_rrect(cairo_t *cr, double x, double y, double w, double h, double r,
                         double rr, double gg, double bb, double aa, double lw)
{
    rrect(cr, x, y, w, h, r);
    col(cr, rr, gg, bb, aa);
    cairo_set_line_width(cr, lw);
    cairo_stroke(cr);
}

static void draw_text(cairo_t *cr, double x, double y, double px, FontWeight w,
                      double r, double g, double b, double a, int align, const char *s)
{
    double tw;
    if (!s || !*s) return;
    font_apply(cr, w, px);
    col(cr, r, g, b, a);
    if (align != 0) {
        tw = text_width(cr, w, px, s);
        if (align == 1) x -= tw * 0.5;
        else if (align == 2) x -= tw;
    }
    cairo_move_to(cr, x, y);
    cairo_show_text(cr, s);
}

static double tracked_width(cairo_t *cr, double px, FontWeight w, double tracking, const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    char ch[8];
    double width = 0.0;
    int count = 0;
    while (*p) {
        int n = 1;
        if ((*p & 0xE0) == 0xC0) n = 2;
        else if ((*p & 0xF0) == 0xE0) n = 3;
        else if ((*p & 0xF8) == 0xF0) n = 4;
        if (n > 4) n = 1;
        memcpy(ch, p, (size_t)n);
        ch[n] = 0;
        width += text_width(cr, w, px, ch);
        count++;
        p += n;
    }
    if (count > 1) width += tracking * (count - 1);
    return width;
}

static void draw_text_tracked(cairo_t *cr, double x, double y, double px, FontWeight w,
                              double r, double g, double b, double a, double tracking,
                              const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    char ch[8];
    font_apply(cr, w, px);
    col(cr, r, g, b, a);
    while (*p) {
        int n = 1;
        if ((*p & 0xE0) == 0xC0) n = 2;
        else if ((*p & 0xF0) == 0xE0) n = 3;
        else if ((*p & 0xF8) == 0xF0) n = 4;
        if (n > 4) n = 1;
        memcpy(ch, p, (size_t)n);
        ch[n] = 0;
        cairo_move_to(cr, x, y);
        cairo_show_text(cr, ch);
        x += text_width(cr, w, px, ch) + tracking;
        p += n;
    }
}

static void tone_rgb(int tone, double *r, double *g, double *b)
{
    switch (tone) {
    case 1: *r = 0.239; *g = 0.863; *b = 0.592; break;
    case 2: *r = 1.000; *g = 0.710; *b = 0.282; break;
    case 3: *r = 1.000; *g = 0.361; *b = 0.478; break;
    case 4: *r = 0.451; *g = 0.678; *b = 1.000; break;
    default: *r = 0.620; *g = 0.663; *b = 0.773; break;
    }
}

/* Static loading ring (no animation on purpose: avoids periodic redraws). */
static void draw_spinner_static(cairo_t *cr, double cx, double cy, double rad, double lw,
                                double r, double g, double b)
{
    cairo_set_line_width(cr, lw);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    col(cr, r, g, b, 0.22);
    cairo_arc(cr, cx, cy, rad, 0.0, 2.0 * M_PI);
    cairo_stroke(cr);
    col(cr, r, g, b, 1.0);
    cairo_arc(cr, cx, cy, rad, -0.55, 1.15);
    cairo_stroke(cr);
}

static void draw_status_dot(cairo_t *cr, double cx, double cy, int tone, int loading)
{
    double r, g, b;
    if (loading) {
        draw_spinner_static(cr, cx, cy, 6.5, 2.0, 0.50, 0.72, 1.0);
        return;
    }
    tone_rgb(tone, &r, &g, &b);
    cairo_arc(cr, cx, cy, 6.5, 0.0, 2.0 * M_PI);
    col(cr, r, g, b, 0.18);
    cairo_fill(cr);
    cairo_arc(cr, cx, cy, 3.6, 0.0, 2.0 * M_PI);
    col(cr, r, g, b, 1.0);
    cairo_fill(cr);
}

/* ------------------------------------------------------------------ */
/* Status logic (mirrors the static UI)                               */
/* ------------------------------------------------------------------ */

typedef struct {
    const char *text;
    int tone;
    int loading;
} StatusView;

static void set_status(StatusView *v, const char *text, int tone, int loading)
{
    v->text = text;
    v->tone = tone;
    v->loading = loading;
}

static int probe_timed_out(int idx, uint64_t now_ms)
{
    ServiceProbe *pr = &g_app.probe[idx];
    if (pr->state != PROBE_DNS && pr->state != PROBE_TCP) return 0;
    if (pr->started_ms == 0) return 0;
    return (uint32_t)now_ms - (uint32_t)pr->started_ms > 7500u;
}

static void service_status(int idx, uint64_t now_ms, StatusView *v)
{
    ServiceProbe *pr = &g_app.probe[idx];
    int ns = g_app.net_state;

    if (ns == NET_OFFLINE) { set_status(v, "Нет сети", 2, 0); return; }
    if (ns == NET_UNKNOWN || ns == NET_CONNECTING) { set_status(v, "Подключение…", 2, 1); return; }
    if (probe_timed_out(idx, now_ms)) { set_status(v, "Нет ответа", 2, 0); return; }
    switch (pr->state) {
    case PROBE_OK:       set_status(v, "Сервис доступен", 1, 0); break;
    case PROBE_FAIL_DNS: set_status(v, "DNS не отвечает", 3, 0); break;
    case PROBE_FAIL_TCP: set_status(v, "Сервер не отвечает", 3, 0); break;
    case PROBE_IDLE:     set_status(v, "Ожидание проверки", 0, 0); break;
    default:             set_status(v, "Проверка…", 4, 1); break;
    }
}

/* ------------------------------------------------------------------ */
/* Live elements                                                      */
/* ------------------------------------------------------------------ */

static double draw_top_pill(cairo_t *cr, double right_x, double cy, const char *text,
                            int tone, int loading)
{
    double tw = tracked_width(cr, 12.5, FW_SEMI, 0.7, text);
    double w = 16.0 + 12.0 + 8.0 + tw + 16.0;
    double x = right_x - w;
    double r, g, b;

    fill_rrect(cr, x, cy - 17.0, w, 34.0, 17.0, 1.0, 1.0, 1.0, 0.050);
    stroke_rrect(cr, x + 0.5, cy - 16.5, w - 1.0, 33.0, 16.5, 1.0, 1.0, 1.0, 0.075, 1.0);
    if (loading) {
        draw_spinner_static(cr, x + 22.0, cy, 5.5, 1.8, 0.70, 0.80, 1.0);
    } else {
        tone_rgb(tone, &r, &g, &b);
        cairo_arc(cr, x + 22.0, cy, 4.2, 0.0, 2.0 * M_PI);
        col(cr, r, g, b, 1.0);
        cairo_fill(cr);
    }
    draw_text_tracked(cr, x + 36.0, cy + 4.5, 12.5, FW_SEMI, 0.86, 0.89, 0.96, 0.95, 0.7, text);
    return x;
}

static void draw_topbar_live(cairo_t *cr)
{
    double x;
    int ns = g_app.net_state;
    const char *ntext;
    int ntone, nloading = 0;

    if (ns == NET_ONLINE) { ntext = "В СЕТИ"; ntone = 1; }
    else if (ns == NET_OFFLINE) { ntext = "НЕТ СЕТИ"; ntone = 2; }
    else { ntext = "ПОДКЛЮЧЕНИЕ"; ntone = 2; nloading = 1; }
    x = draw_top_pill(cr, 1216.0, 58.0, ntext, ntone, nloading);

    {
        int ws = g_app.webman_state;
        const char *wtext;
        int wtone, wloading = 0;
        if (ws == WEBMAN_READY) { wtext = "WEBMAN ГОТОВ"; wtone = 1; }
        else if (ws == WEBMAN_MISSING) { wtext = "WEBMAN НЕ НАЙДЕН"; wtone = 0; }
        else { wtext = "WEBMAN…"; wtone = 2; wloading = 1; }
        draw_top_pill(cr, x - 10.0, 58.0, wtext, wtone, wloading);
    }
}

static void draw_home_live(cairo_t *cr, uint64_t now_ms)
{
    for (int idx = 0; idx < SVC_COUNT; idx++) {
        double x = 64.0 + idx * (564.0 + 24.0);
        double y = 264.0 - (idx == g_app.selected ? 10.0 : 0.0);
        double tr, tg, tb;
        StatusView sv;

        service_status(idx, now_ms, &sv);
        tone_rgb(sv.tone, &tr, &tg, &tb);
        draw_status_dot(cr, x + 40.0, y + 302.0, sv.tone, sv.loading);
        draw_text(cr, x + 56.0, y + 307.5, 15.5, FW_MED, tr, tg, tb, 0.98, 0, sv.text);
    }
}

static void draw_detail_row_live(cairo_t *cr, double y, const char *value, int tone, int loading)
{
    double r, g, b;
    double right_x = 732.0;
    double tw;
    double cy = y;

    tone_rgb(tone, &r, &g, &b);
    tw = text_width(cr, FW_SEMI, 15.5, value);
    draw_text(cr, right_x, cy + 5.5, 15.5, FW_SEMI, r, g, b, 0.98, 2, value);
    if (loading) {
        draw_spinner_static(cr, right_x - tw - 17.0, cy, 6.0, 1.9, r, g, b);
    } else {
        cairo_arc(cr, right_x - tw - 17.0, cy, 6.0, 0.0, 2.0 * M_PI);
        col(cr, r, g, b, 0.20);
        cairo_fill(cr);
        cairo_arc(cr, right_x - tw - 17.0, cy, 3.4, 0.0, 2.0 * M_PI);
        col(cr, r, g, b, 1.0);
        cairo_fill(cr);
    }
}

static void draw_detail_live(cairo_t *cr, uint64_t now_ms)
{
    int idx = g_app.detail_service;
    const ServiceDef *s = &g_services[idx];
    ServiceProbe *pr = &g_app.probe[idx];
    char buf[128];
    int tone;

    /* Row 1: PS3 network */
    {
        int ns = g_app.net_state;
        const char *val;
        int ld = 0;
        if (ns == NET_ONLINE) {
            tone = 1;
            if (g_app.iface[0]) snprintf(buf, sizeof(buf), "Подключено • %s", g_app.iface);
            else snprintf(buf, sizeof(buf), "Подключено");
            val = buf;
        } else if (ns == NET_OFFLINE) {
            tone = 2; val = "Нет подключения";
        } else {
            tone = 2; ld = 1; val = "Подключение…";
        }
        draw_detail_row_live(cr, 314.0, val, tone, ld);
    }
    /* Row 2: DNS */
    {
        int ns = g_app.net_state;
        const char *val;
        int ld = 0;
        if (ns == NET_OFFLINE) { tone = 2; val = "Нет сети"; }
        else if (pr->state == PROBE_FAIL_DNS) { tone = 3; val = "Не удалось определить IP"; }
        else if (pr->state == PROBE_OK || pr->state == PROBE_TCP || pr->state == PROBE_FAIL_TCP) {
            tone = 1;
            snprintf(buf, sizeof(buf), "%s → %s", s->domain, pr->ip[0] ? pr->ip : "…");
            val = buf;
        } else if (pr->state == PROBE_DNS || probe_timed_out(idx, now_ms)) {
            tone = 4; ld = 1; val = "Определение адреса…";
        } else { tone = 0; val = "Ожидание"; }
        draw_detail_row_live(cr, 358.0, val, tone, ld);
    }
    /* Row 3: TCP 443 */
    {
        int ns = g_app.net_state;
        const char *val;
        int ld = 0;
        if (ns == NET_OFFLINE) { tone = 2; val = "Нет сети"; }
        else if (probe_timed_out(idx, now_ms)) { tone = 2; val = "Нет ответа"; }
        else if (pr->state == PROBE_OK) { tone = 1; val = "Доступен (порт 443)"; }
        else if (pr->state == PROBE_FAIL_TCP) { tone = 3; val = "Не отвечает"; }
        else if (pr->state == PROBE_FAIL_DNS) { tone = 3; val = "Недоступен"; }
        else if (pr->state == PROBE_TCP || pr->state == PROBE_DNS) { tone = 4; ld = 1; val = "Проверка…"; }
        else { tone = 0; val = "Ожидание"; }
        draw_detail_row_live(cr, 402.0, val, tone, ld);
    }
    /* Row 4: webMAN */
    {
        int ws = g_app.webman_state;
        const char *val;
        int ld = 0;
        if (ws == WEBMAN_READY) {
            tone = 1;
            if (g_app.webman_port && g_app.webman_port != 80) snprintf(buf, sizeof(buf), "Готов (порт %d)", g_app.webman_port);
            else snprintf(buf, sizeof(buf), "Готов (порт 80)");
            val = buf;
        } else if (ws == WEBMAN_MISSING) { tone = 2; val = "Не найден"; }
        else { tone = 4; ld = 1; val = "Проверка…"; }
        draw_detail_row_live(cr, 446.0, val, tone, ld);
    }
}

/* ------------------------------------------------------------------ */
/* Change detection                                                   */
/* ------------------------------------------------------------------ */

typedef struct {
    int net_state, webman_state, webman_port;
    int probe_state[SVC_COUNT], probe_attempt[SVC_COUNT], probe_timeout[SVC_COUNT];
    char probe_ip[SVC_COUNT][32];
    char iface[32];
    int launch_state, screen, selected, overlay, detail_service;
} UiSnap;

static UiSnap g_snap;
static int g_snap_valid = 0;

static void ui_update_snapshot(uint64_t now_ms)
{
    UiSnap cur;
    memset(&cur, 0, sizeof(cur));
    cur.net_state = g_app.net_state;
    cur.webman_state = g_app.webman_state;
    cur.webman_port = g_app.webman_port;
    for (int i = 0; i < SVC_COUNT; i++) {
        cur.probe_state[i] = g_app.probe[i].state;
        cur.probe_attempt[i] = g_app.probe[i].attempt;
        cur.probe_timeout[i] = probe_timed_out(i, now_ms);
        snprintf(cur.probe_ip[i], sizeof(cur.probe_ip[i]), "%s", g_app.probe[i].ip);
    }
    snprintf(cur.iface, sizeof(cur.iface), "%s", g_app.iface);
    cur.launch_state = g_app.launch_state;
    cur.screen = g_app.screen;
    cur.selected = g_app.selected;
    cur.overlay = g_app.overlay;
    cur.detail_service = g_app.detail_service;

    if (!g_snap_valid || memcmp(&cur, &g_snap, sizeof(cur)) != 0) {
        g_snap = cur;
        g_snap_valid = 1;
        g_dirty = 1;
    }
}

/* ------------------------------------------------------------------ */
/* Public API                                                         */
/* ------------------------------------------------------------------ */

void ui_init(void)
{
    memset(&g_app, 0, sizeof(g_app));
    g_app.net_state = NET_UNKNOWN;
    g_app.webman_state = WEBMAN_UNKNOWN;
    g_app.webman_port = 80;
    g_app.screen = SCREEN_HOME;
    g_app.selected = SVC_VK;
    g_app.overlay = OVERLAY_NONE;
    g_app.detail_service = SVC_VK;
    g_app.launch_state = LAUNCH_IDLE;
    g_app.probe[SVC_VK].state = PROBE_IDLE;
    g_app.probe[SVC_YANDEX].state = PROBE_IDLE;
    g_snap_valid = 0;
    g_stick_latch = 0;
    g_dirty = 1;
}

void ui_shutdown(void)
{
}

int ui_should_redraw(void)
{
    return g_dirty;
}

static void ui_close_overlay(void)
{
    if (g_app.overlay == OVERLAY_LAUNCH_ERR) g_app.launch_state = LAUNCH_IDLE;
    g_app.overlay = OVERLAY_NONE;
    g_dirty = 1;
}

static void ui_do_launch(void)
{
    int svc = g_app.detail_service;
    const ServiceDef *s = &g_services[svc];
    int ok;

    if (g_app.launch_state == LAUNCH_SENDING || g_app.launch_state == LAUNCH_SUCCESS) return;
    if (g_app.overlay == OVERLAY_LAUNCH_ERR) {
        g_app.overlay = OVERLAY_NONE;
        g_app.launch_state = LAUNCH_IDLE;
    }

    g_app.launch_service = svc;
    if (g_app.webman_state != WEBMAN_READY) {
        app_net_request_webman();
        g_app.launch_state = LAUNCH_NO_WEBMAN;
        g_app.overlay = OVERLAY_LAUNCH_ERR;
        g_dirty = 1;
        return;
    }

    g_app.launch_state = LAUNCH_SENDING;
    ok = app_net_webman_open(s->url);
    g_app.launch_started_ms = (int)(unsigned int)app_now_ms();
    if (ok) {
        g_app.launch_state = LAUNCH_SUCCESS;
        g_app.overlay = OVERLAY_LAUNCH_OK;
    } else {
        g_app.webman_state = WEBMAN_UNKNOWN;
        app_net_request_webman();
        g_app.launch_state = LAUNCH_FAILED;
        g_app.overlay = OVERLAY_LAUNCH_ERR;
    }
    g_dirty = 1;
}

void ui_tick(uint64_t now_ms)
{
    ui_update_snapshot(now_ms);

    if (g_app.launch_state == LAUNCH_SUCCESS && g_app.overlay == OVERLAY_LAUNCH_OK) {
        if ((uint32_t)now_ms - (uint32_t)(unsigned int)g_app.launch_started_ms > 2000u) {
            g_app.exit_requested = 1;
        }
    }
}

void ui_input(unsigned int pressed, int stick_x, int stick_y)
{
    (void)stick_y;

    if (g_app.overlay == OVERLAY_HELP) {
        if (pressed & (PAD_CROSS | PAD_CIRCLE | PAD_TRI)) ui_close_overlay();
        return;
    }
    if (g_app.overlay == OVERLAY_LAUNCH_ERR) {
        if (pressed & PAD_CROSS) ui_do_launch();
        else if (pressed & PAD_CIRCLE) ui_close_overlay();
        return;
    }
    if (g_app.overlay == OVERLAY_LAUNCH_OK) return;

    if (g_app.screen == SCREEN_HOME) {
        int newsel = g_app.selected;
        if (pressed & PAD_LEFT) newsel = SVC_VK;
        if (pressed & PAD_RIGHT) newsel = SVC_YANDEX;
        if (stick_x > 55 && !g_stick_latch) { newsel = SVC_YANDEX; g_stick_latch = 1; }
        else if (stick_x < -55 && !g_stick_latch) { newsel = SVC_VK; g_stick_latch = 1; }
        else if (abs(stick_x) < 30) g_stick_latch = 0;
        if (newsel != g_app.selected) {
            g_app.selected = newsel;
            g_dirty = 1;
        }
        if (pressed & PAD_CROSS) {
            g_app.detail_service = g_app.selected;
            g_app.launch_state = LAUNCH_IDLE;
            g_app.overlay = OVERLAY_NONE;
            g_app.screen = SCREEN_DETAIL;
            g_dirty = 1;
            app_net_request_webman();
            app_net_request_probes();
        } else if (pressed & PAD_TRI) {
            g_app.overlay = OVERLAY_HELP;
            g_dirty = 1;
        } else if (pressed & PAD_CIRCLE) {
            g_app.exit_requested = 1;
        } else if (pressed & PAD_SQUARE) {
            app_net_request_probes();
            app_net_request_webman();
            g_dirty = 1;
        }
        return;
    }

    /* detail screen */
    if (pressed & (PAD_CROSS | PAD_START)) {
        ui_do_launch();
    } else if (pressed & PAD_CIRCLE) {
        g_app.overlay = OVERLAY_NONE;
        g_app.launch_state = LAUNCH_IDLE;
        g_app.screen = SCREEN_HOME;
        g_dirty = 1;
    } else if (pressed & PAD_TRI) {
        g_app.overlay = OVERLAY_HELP;
        g_dirty = 1;
    } else if (pressed & PAD_SQUARE) {
        app_net_request_probes();
        app_net_request_webman();
        g_dirty = 1;
    }
}

static int pick_asset(void)
{
    if (g_app.overlay == OVERLAY_HELP) return ASSET_HELP;
    if (g_app.overlay == OVERLAY_LAUNCH_OK) return ASSET_LAUNCH_OK;
    if (g_app.overlay == OVERLAY_LAUNCH_ERR) return ASSET_LAUNCH_ERR;
    if (g_app.screen == SCREEN_HOME)
        return g_app.selected == SVC_VK ? ASSET_HOME_VK : ASSET_HOME_YANDEX;
    return g_app.detail_service == SVC_VK ? ASSET_DETAIL_VK : ASSET_DETAIL_YANDEX;
}

static void draw_live(cairo_t *cr, uint64_t now_ms)
{
    if (g_app.overlay != OVERLAY_NONE) return; /* overlays are fully baked */
    draw_topbar_live(cr);
    if (g_app.screen == SCREEN_HOME) draw_home_live(cr, now_ms);
    else draw_detail_live(cr, now_ms);
}

void ui_draw(cairo_t *cr, int w, int h, uint64_t now_ms)
{
    int asset = pick_asset();

    if (w == ASSET_W && h == ASSET_H) {
        unsigned char *fb = (unsigned char *)cairo_image_surface_get_data(cairo_get_target(cr));
        int stride = cairo_image_surface_get_stride(cairo_get_target(cr));
        unsigned char *base = (unsigned char *)(uintptr_t)k_assets[asset];
        if (stride == ASSET_W * 4) {
            memcpy(fb, base, ASSET_BYTES);
        } else {
            for (int y = 0; y < ASSET_H; y++)
                memcpy(fb + y * stride, base + y * ASSET_W * 4, ASSET_W * 4);
        }
        cairo_save(cr);
        draw_live(cr, now_ms);
        cairo_restore(cr);
    } else {
        /* Fallback for non-720p modes: compose at 720p, then scale. */
        if (!g_canvas) g_canvas = (unsigned int *)malloc(ASSET_BYTES);
        if (!g_canvas) return;
        cairo_surface_t *canvas_surf = cairo_image_surface_create_for_data(
            (unsigned char *)g_canvas, CAIRO_FORMAT_RGB24, ASSET_W, ASSET_H, ASSET_W * 4);
        cairo_t *cc = cairo_create(canvas_surf);
        cairo_font_options_t *fo = cairo_font_options_create();
        cairo_font_options_set_antialias(fo, CAIRO_ANTIALIAS_GRAY);
        cairo_font_options_set_hint_style(fo, CAIRO_HINT_STYLE_NONE);
        cairo_font_options_set_hint_metrics(fo, CAIRO_HINT_METRICS_OFF);
        cairo_set_font_options(cc, fo);
        cairo_font_options_destroy(fo);
        memcpy(g_canvas, k_assets[asset], ASSET_BYTES);
        draw_live(cc, now_ms);
        cairo_destroy(cc);
        cairo_surface_flush(canvas_surf);

        cairo_save(cr);
        cairo_scale(cr, (double)w / (double)ASSET_W, (double)h / (double)ASSET_H);
        cairo_set_source_surface(cr, canvas_surf, 0.0, 0.0);
        cairo_paint(cr);
        cairo_restore(cr);
        cairo_surface_destroy(canvas_surf);
    }
    g_dirty = 0;
}
