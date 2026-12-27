/* PS Cloud - user interface (Cairo, portable between PS3 and the PC preview). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

#include <cairo/cairo.h>

#include "app.h"
#include "font.h"

AppState g_app;

/* Set by the PC asset baker: omit elements that the PS3 runtime draws live. */
int g_bake_static = 0;

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ------------------------------------------------------------------ */
/* Small helpers                                                      */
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
                       double cr_, double cg, double cb, double ca)
{
    rrect(cr, x, y, w, h, r);
    col(cr, cr_, cg, cb, ca);
    cairo_fill(cr);
}

static void stroke_rrect(cairo_t *cr, double x, double y, double w, double h, double r,
                         double cr_, double cg, double cb, double ca, double lw)
{
    rrect(cr, x, y, w, h, r);
    col(cr, cr_, cg, cb, ca);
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

static double draw_text_tracked(cairo_t *cr, double x, double y, double px, FontWeight w,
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
    return x;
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

/* Draw word-wrapped text. y is the baseline of the first line. Returns lines drawn. */
static int draw_wrapped(cairo_t *cr, double x, double y, double maxw, double px, FontWeight w,
                        double r, double g, double b, double a, double lh, int max_lines,
                        const char *text)
{
    char line[1024];
    char candidate[1024];
    const char *p = text;
    int lines = 0;

    line[0] = 0;
    while (*p && lines < max_lines) {
        const char *we;
        int wlen;
        while (*p == ' ' || *p == '\n') {
            if (*p == '\n' && line[0]) break;
            p++;
        }
        if (!*p) break;
        we = p;
        while (*we && *we != ' ' && *we != '\n') we++;
        wlen = (int)(we - p);
        if (wlen > 1000) wlen = 1000;
        if (line[0])
            snprintf(candidate, sizeof(candidate), "%s %.*s", line, wlen, p);
        else
            snprintf(candidate, sizeof(candidate), "%.*s", wlen, p);

        if (line[0] && text_width(cr, w, px, candidate) > maxw) {
            draw_text(cr, x, y + lines * lh, px, w, r, g, b, a, 0, line);
            lines++;
            line[0] = 0;
            if (lines >= max_lines) break;
            snprintf(line, sizeof(line), "%.*s", wlen, p);
        } else {
            snprintf(line, sizeof(line), "%s", candidate);
        }
        p = we;
        if (*p == '\n') p++;
    }
    if (line[0] && lines < max_lines) {
        draw_text(cr, x, y + lines * lh, px, w, r, g, b, a, 0, line);
        lines++;
    }
    return lines;
}

/* ------------------------------------------------------------------ */
/* Colors and tones                                                   */
/* ------------------------------------------------------------------ */

#define C_TEXT_R 0.969
#define C_TEXT_G 0.976
#define C_TEXT_B 1.000
#define C_SEC_R  0.682
#define C_SEC_G  0.710
#define C_SEC_B  0.796
#define C_MUT_R  0.490
#define C_MUT_G  0.529
#define C_MUT_B  0.643

static void tone_rgb(int tone, double *r, double *g, double *b)
{
    switch (tone) {
    case 1: *r = 0.239; *g = 0.863; *b = 0.592; break;   /* ok */
    case 2: *r = 1.000; *g = 0.710; *b = 0.282; break;   /* warn */
    case 3: *r = 1.000; *g = 0.361; *b = 0.478; break;   /* error */
    case 4: *r = 0.451; *g = 0.678; *b = 1.000; break;   /* accent */
    default: *r = 0.620; *g = 0.663; *b = 0.773; break;  /* muted */
    }
}

/* ------------------------------------------------------------------ */
/* Vector artwork                                                     */
/* ------------------------------------------------------------------ */

static void cloud_subpaths(cairo_t *cr, double cx, double cy, double s)
{
    /* s is roughly the half-width of the cloud */
    cairo_new_sub_path(cr);
    cairo_arc(cr, cx - 0.56 * s, cy + 0.18 * s, 0.40 * s, 0.0, 2.0 * M_PI);
    cairo_close_path(cr);
    cairo_new_sub_path(cr);
    cairo_arc(cr, cx - 0.04 * s, cy - 0.16 * s, 0.50 * s, 0.0, 2.0 * M_PI);
    cairo_close_path(cr);
    cairo_new_sub_path(cr);
    cairo_arc(cr, cx + 0.48 * s, cy + 0.14 * s, 0.42 * s, 0.0, 2.0 * M_PI);
    cairo_close_path(cr);
    rrect(cr, cx - 0.58 * s, cy + 0.08 * s, 1.10 * s, 0.52 * s, 0.24 * s);
}

static void draw_cloud(cairo_t *cr, double cx, double cy, double s, double r, double g, double b, double a)
{
    cloud_subpaths(cr, cx, cy, s);
    col(cr, r, g, b, a);
    cairo_fill(cr);
}

static void draw_play_triangle(cairo_t *cr, double cx, double cy, double s,
                               double r, double g, double b, double a)
{
    cairo_move_to(cr, cx - 0.22 * s, cy - 0.34 * s);
    cairo_line_to(cr, cx - 0.22 * s, cy + 0.34 * s);
    cairo_line_to(cr, cx + 0.38 * s, cy);
    cairo_close_path(cr);
    col(cr, r, g, b, a);
    cairo_fill(cr);
}

/* Rounded square with a vertical gradient and a soft top highlight. */
static void icon_tile(cairo_t *cr, double x, double y, double size,
                      double r1, double g1, double b1, double r2, double g2, double b2)
{
    cairo_pattern_t *p;
    double rad = size * 0.27;

    /* soft drop shadow */
    for (int i = 0; i < 5; i++) {
        double e = 2.0 + i * 2.5;
        fill_rrect(cr, x - e * 0.4, y + 4.0 - e * 0.2, size + e * 0.8, size + e * 0.8, rad + e * 0.5,
                   0.0, 0.0, 0.0, 0.035);
    }

    p = cairo_pattern_create_linear(x, y, x, y + size);
    cairo_pattern_add_color_stop_rgb(p, 0.0, r1, g1, b1);
    cairo_pattern_add_color_stop_rgb(p, 1.0, r2, g2, b2);
    rrect(cr, x, y, size, size, rad);
    cairo_set_source(cr, p);
    cairo_fill(cr);
    cairo_pattern_destroy(p);

    /* glossy highlight in the top half */
    cairo_save(cr);
    rrect(cr, x, y, size, size, rad);
    cairo_clip(cr);
    p = cairo_pattern_create_linear(x, y, x, y + size * 0.55);
    cairo_pattern_add_color_stop_rgba(p, 0.0, 1.0, 1.0, 1.0, 0.24);
    cairo_pattern_add_color_stop_rgba(p, 1.0, 1.0, 1.0, 1.0, 0.0);
    cairo_rectangle(cr, x, y, size, size * 0.6);
    cairo_set_source(cr, p);
    cairo_fill(cr);
    cairo_pattern_destroy(p);
    cairo_restore(cr);

    stroke_rrect(cr, x + 0.5, y + 0.5, size - 1.0, size - 1.0, rad - 0.5, 1.0, 1.0, 1.0, 0.18, 1.0);
}

static void draw_brand_tile(cairo_t *cr, double x, double y, double size)
{
    icon_tile(cr, x, y, size, 0.235, 0.604, 1.0, 0.031, 0.322, 0.980);
    draw_cloud(cr, x + size * 0.50, y + size * 0.52, size * 0.27, 1.0, 1.0, 1.0, 1.0);
    draw_play_triangle(cr, x + size * 0.505, y + size * 0.515, size * 0.20, 0.035, 0.322, 0.980, 1.0);
}

static void draw_vk_icon(cairo_t *cr, double x, double y, double size)
{
    icon_tile(cr, x, y, size, 0.286, 0.647, 1.0, 0.031, 0.322, 0.980);
    draw_cloud(cr, x + size * 0.50, y + size * 0.51, size * 0.27, 1.0, 1.0, 1.0, 1.0);
    draw_play_triangle(cr, x + size * 0.505, y + size * 0.505, size * 0.20, 0.035, 0.322, 0.980, 1.0);
}

static void draw_yandex_icon(cairo_t *cr, double x, double y, double size)
{
    double cx = x + size * 0.5;
    double cy = y + size * 0.5;
    double s = size;

    icon_tile(cr, x, y, size, 1.0, 0.478, 0.271, 0.925, 0.114, 0.325);

    /* white gamepad silhouette */
    col(cr, 1.0, 1.0, 1.0, 1.0);
    rrect(cr, x + 0.15 * s, y + 0.335 * s, 0.70 * s, 0.26 * s, 0.115 * s);
    cairo_fill(cr);
    cairo_arc(cr, x + 0.265 * s, y + 0.575 * s, 0.118 * s, 0.0, 2.0 * M_PI);
    cairo_fill(cr);
    cairo_arc(cr, x + 0.735 * s, y + 0.575 * s, 0.118 * s, 0.0, 2.0 * M_PI);
    cairo_fill(cr);
    /* smooth the gap between body and grips */
    cairo_rectangle(cr, x + 0.22 * s, y + 0.50 * s, 0.56 * s, 0.12 * s);
    cairo_fill(cr);

    /* d-pad */
    col(cr, 0.925, 0.114, 0.325, 1.0);
    rrect(cr, cx - 0.235 * s, cy - 0.030 * s, 0.20 * s, 0.068 * s, 0.025 * s);
    cairo_fill(cr);
    rrect(cr, cx - 0.168 * s, cy - 0.100 * s, 0.068 * s, 0.20 * s, 0.025 * s);
    cairo_fill(cr);
    /* face buttons */
    cairo_arc(cr, cx + 0.155 * s, cy - 0.045 * s, 0.040 * s, 0.0, 2.0 * M_PI);
    cairo_fill(cr);
    cairo_arc(cr, cx + 0.245 * s, cy + 0.040 * s, 0.040 * s, 0.0, 2.0 * M_PI);
    cairo_fill(cr);
    cairo_arc(cr, cx + 0.065 * s, cy + 0.040 * s, 0.040 * s, 0.0, 2.0 * M_PI);
    cairo_fill(cr);
}

static void draw_service_icon(cairo_t *cr, int idx, double x, double y, double size)
{
    if (idx == SVC_VK) draw_vk_icon(cr, x, y, size);
    else draw_yandex_icon(cr, x, y, size);
}

static void draw_watermark(cairo_t *cr, int idx, double cx, double cy, double s, double alpha)
{
    if (idx == SVC_VK) {
        draw_cloud(cr, cx, cy, s, 1.0, 1.0, 1.0, alpha);
    } else {
        /* oversized gamepad outline */
        cairo_set_line_width(cr, s * 0.11);
        col(cr, 1.0, 1.0, 1.0, alpha);
        rrect(cr, cx - 0.72 * s, cy - 0.28 * s, 1.44 * s, 0.58 * s, 0.26 * s);
        cairo_stroke(cr);
        cairo_arc(cr, cx - 0.48 * s, cy + 0.30 * s, 0.28 * s, 0.0, 2.0 * M_PI);
        cairo_stroke(cr);
        cairo_arc(cr, cx + 0.48 * s, cy + 0.30 * s, 0.28 * s, 0.0, 2.0 * M_PI);
        cairo_stroke(cr);
        cairo_move_to(cr, cx - 0.18 * s, cy - 0.06 * s);
        cairo_line_to(cr, cx + 0.02 * s, cy - 0.06 * s);
        cairo_move_to(cr, cx - 0.08 * s, cy - 0.16 * s);
        cairo_line_to(cr, cx - 0.08 * s, cy + 0.04 * s);
        cairo_stroke(cr);
        cairo_arc(cr, cx + 0.26 * s, cy - 0.06 * s, 0.045 * s, 0.0, 2.0 * M_PI);
        cairo_fill(cr);
    }
}

/* ------------------------------------------------------------------ */
/* Controller glyphs                                                  */
/* ------------------------------------------------------------------ */

enum {
    GLYPH_CROSS = 0,
    GLYPH_CIRCLE,
    GLYPH_TRIANGLE,
    GLYPH_SQUARE,
    GLYPH_LEFT,
    GLYPH_RIGHT
};

static void draw_glyph(cairo_t *cr, double cx, double cy, double rad, int kind, int on_accent)
{
    double lw = rad * 0.17;
    if (on_accent) fill_rrect(cr, cx - rad, cy - rad, rad * 2, rad * 2, rad, 1.0, 1.0, 1.0, 0.20);
    else fill_rrect(cr, cx - rad, cy - rad, rad * 2, rad * 2, rad, 1.0, 1.0, 1.0, 0.075);

    cairo_set_line_width(cr, lw);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);

    if (kind == GLYPH_CROSS) {
        double d = rad * 0.36;
        col(cr, on_accent ? 1.0 : 0.50, on_accent ? 1.0 : 0.72, on_accent ? 1.0 : 1.0, 1.0);
        cairo_move_to(cr, cx - d, cy - d); cairo_line_to(cr, cx + d, cy + d);
        cairo_move_to(cr, cx + d, cy - d); cairo_line_to(cr, cx - d, cy + d);
        cairo_stroke(cr);
    } else if (kind == GLYPH_CIRCLE) {
        col(cr, 1.0, on_accent ? 1.0 : 0.56, on_accent ? 1.0 : 0.64, 1.0);
        cairo_arc(cr, cx, cy, rad * 0.38, 0.0, 2.0 * M_PI);
        cairo_stroke(cr);
    } else if (kind == GLYPH_TRIANGLE) {
        col(cr, on_accent ? 1.0 : 0.42, on_accent ? 1.0 : 0.88, on_accent ? 1.0 : 0.70, 1.0);
        cairo_move_to(cr, cx, cy - rad * 0.42);
        cairo_line_to(cr, cx + rad * 0.42, cy + rad * 0.34);
        cairo_line_to(cr, cx - rad * 0.42, cy + rad * 0.34);
        cairo_close_path(cr);
        cairo_stroke(cr);
    } else if (kind == GLYPH_SQUARE) {
        col(cr, on_accent ? 1.0 : 0.82, on_accent ? 1.0 : 0.67, on_accent ? 1.0 : 1.0, 1.0);
        rrect(cr, cx - rad * 0.36, cy - rad * 0.36, rad * 0.72, rad * 0.72, rad * 0.10);
        cairo_stroke(cr);
    } else if (kind == GLYPH_LEFT || kind == GLYPH_RIGHT) {
        double d = rad * 0.30 * (kind == GLYPH_LEFT ? 1.0 : -1.0);
        col(cr, 0.82, 0.86, 0.95, 1.0);
        cairo_move_to(cr, cx - d, cy);
        cairo_line_to(cr, cx + d, cy - rad * 0.36);
        cairo_line_to(cr, cx + d, cy + rad * 0.36);
        cairo_close_path(cr);
        cairo_fill(cr);
    }
}

static double draw_hint(cairo_t *cr, double x, double yc, int glyph, const char *label,
                        double px, int on_accent, double r, double g, double b, double a)
{
    draw_glyph(cr, x + 12.0, yc, 12.0, glyph, on_accent);
    draw_text(cr, x + 32.0, yc + 5.5, px, FW_MED, r, g, b, a, 0, label);
    return x + 32.0 + text_width(cr, FW_MED, px, label);
}

static void draw_spinner(cairo_t *cr, double cx, double cy, double rad, double t_ms,
                         double r, double g, double b, double lw)
{
    double a0 = fmod(t_ms * 0.006, 2.0 * M_PI);
    cairo_set_line_width(cr, lw);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    col(cr, r, g, b, 0.22);
    cairo_arc(cr, cx, cy, rad, 0.0, 2.0 * M_PI);
    cairo_stroke(cr);
    col(cr, r, g, b, 1.0);
    cairo_arc(cr, cx, cy, rad, a0, a0 + 1.55);
    cairo_stroke(cr);
}

/* ------------------------------------------------------------------ */
/* Background                                                         */
/* ------------------------------------------------------------------ */

static void paint_radial(cairo_t *cr, double cx, double cy, double rad,
                         double r, double g, double b, double a0)
{
    cairo_pattern_t *p = cairo_pattern_create_radial(cx, cy, 0.0, cx, cy, rad);
    cairo_pattern_add_color_stop_rgba(p, 0.0, r, g, b, a0);
    cairo_pattern_add_color_stop_rgba(p, 0.55, r, g, b, a0 * 0.38);
    cairo_pattern_add_color_stop_rgba(p, 1.0, r, g, b, 0.0);
    cairo_set_source(cr, p);
    cairo_paint(cr);
    cairo_pattern_destroy(p);
}

static void draw_background(cairo_t *cr, double t_ms)
{
    cairo_pattern_t *p;
    double s1 = sin(t_ms * 0.00016);
    double s2 = cos(t_ms * 0.00013);
    double s3 = sin(t_ms * 0.00011 + 1.2);

    p = cairo_pattern_create_linear(0.0, 0.0, 0.0, UI_H);
    cairo_pattern_add_color_stop_rgb(p, 0.0, 0.027, 0.043, 0.094);
    cairo_pattern_add_color_stop_rgb(p, 0.55, 0.043, 0.063, 0.133);
    cairo_pattern_add_color_stop_rgb(p, 1.0, 0.035, 0.047, 0.106);
    cairo_set_source(cr, p);
    cairo_paint(cr);
    cairo_pattern_destroy(p);

    paint_radial(cr, 230.0 + s1 * 34.0, 40.0 + s2 * 22.0, 600.0, 0.110, 0.420, 1.000, 0.30);
    paint_radial(cr, 1080.0 + s2 * 36.0, 710.0 + s3 * 22.0, 600.0, 1.000, 0.200, 0.340, 0.20);
    paint_radial(cr, 680.0 + s3 * 24.0, -80.0, 470.0, 0.200, 0.720, 1.000, 0.10);

    /* grid */
    cairo_set_line_width(cr, 1.0);
    for (int x = 0; x <= UI_W; x += 80) {
        col(cr, 1.0, 1.0, 1.0, 0.020);
        cairo_move_to(cr, x + 0.5, 0.0);
        cairo_line_to(cr, x + 0.5, UI_H);
        cairo_stroke(cr);
    }
    for (int y = 0; y <= UI_H; y += 80) {
        col(cr, 1.0, 1.0, 1.0, 0.020);
        cairo_move_to(cr, 0.0, y + 0.5);
        cairo_line_to(cr, UI_W, y + 0.5);
        cairo_stroke(cr);
    }
    /* little plus marks at a few intersections */
    for (int i = 0; i < 7; i++) {
        static const double xs[7] = { 160, 400, 640, 880, 1120, 240, 1040 };
        static const double ys[7] = { 160, 80, 240, 160, 80, 560, 480 };
        col(cr, 1.0, 1.0, 1.0, 0.085);
        cairo_move_to(cr, xs[i] - 4.0, ys[i]); cairo_line_to(cr, xs[i] + 4.0, ys[i]);
        cairo_move_to(cr, xs[i], ys[i] - 4.0); cairo_line_to(cr, xs[i], ys[i] + 4.0);
        cairo_stroke(cr);
    }

    /* large decorative rings */
    cairo_set_line_width(cr, 1.4);
    col(cr, 0.55, 0.72, 1.0, 0.055);
    cairo_arc(cr, 1140.0, -60.0, 330.0, 0.0, 2.0 * M_PI);
    cairo_stroke(cr);
    col(cr, 1.0, 0.45, 0.55, 0.045);
    cairo_arc(cr, 1140.0, -60.0, 395.0, 0.0, 2.0 * M_PI);
    cairo_stroke(cr);
    col(cr, 0.55, 0.72, 1.0, 0.040);
    cairo_arc(cr, 40.0, 770.0, 280.0, 0.0, 2.0 * M_PI);
    cairo_stroke(cr);

    /* vignette */
    p = cairo_pattern_create_radial(UI_W * 0.5, UI_H * 0.48, UI_H * 0.25, UI_W * 0.5, UI_H * 0.5, UI_W * 0.72);
    cairo_pattern_add_color_stop_rgba(p, 0.0, 0.0, 0.0, 0.0, 0.0);
    cairo_pattern_add_color_stop_rgba(p, 1.0, 0.0, 0.0, 0.0, 0.34);
    cairo_set_source(cr, p);
    cairo_paint(cr);
    cairo_pattern_destroy(p);
}

/* ------------------------------------------------------------------ */
/* Status logic                                                       */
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

    if (ns == NET_OFFLINE) {
        set_status(v, "Нет сети", 2, 0);
        return;
    }
    if (ns == NET_UNKNOWN || ns == NET_CONNECTING) {
        set_status(v, "Подключение…", 2, 1);
        return;
    }
    if (probe_timed_out(idx, now_ms)) {
        set_status(v, "Нет ответа", 2, 0);
        return;
    }
    switch (pr->state) {
    case PROBE_OK:       set_status(v, "Сервис доступен", 1, 0); break;
    case PROBE_FAIL_DNS: set_status(v, "DNS не отвечает", 3, 0); break;
    case PROBE_FAIL_TCP: set_status(v, "Сервер не отвечает", 3, 0); break;
    case PROBE_IDLE:     set_status(v, "Ожидание проверки", 0, 0); break;
    default:             set_status(v, "Проверка…", 4, 1); break;
    }
}

static void draw_status_dot(cairo_t *cr, double cx, double cy, int tone, int loading, double t_ms)
{
    double r, g, b;
    if (loading) {
        draw_spinner(cr, cx, cy, 6.5, t_ms, 0.50, 0.72, 1.0, 2.0);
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
/* Top bar                                                            */
/* ------------------------------------------------------------------ */

static double draw_top_pill(cairo_t *cr, double right_x, double cy, const char *text,
                            int tone, int loading, double t_ms)
{
    double tw = tracked_width(cr, 12.5, FW_SEMI, 0.7, text);
    double w = 16.0 + 12.0 + 8.0 + tw + 16.0;
    double x = right_x - w;
    double r, g, b;

    fill_rrect(cr, x, cy - 17.0, w, 34.0, 17.0, 1.0, 1.0, 1.0, 0.050);
    stroke_rrect(cr, x + 0.5, cy - 16.5, w - 1.0, 33.0, 16.5, 1.0, 1.0, 1.0, 0.075, 1.0);
    if (loading) {
        draw_spinner(cr, x + 22.0, cy, 5.5, t_ms, 0.70, 0.80, 1.0, 1.8);
    } else {
        tone_rgb(tone, &r, &g, &b);
        cairo_arc(cr, x + 22.0, cy, 4.2, 0.0, 2.0 * M_PI);
        col(cr, r, g, b, 1.0);
        cairo_fill(cr);
    }
    draw_text_tracked(cr, x + 36.0, cy + 4.5, 12.5, FW_SEMI, 0.86, 0.89, 0.96, 0.95, 0.7, text);
    return x;
}

static void draw_topbar(cairo_t *cr, uint64_t t_ms)
{
    double x, y;

    draw_brand_tile(cr, 64.0, 36.0, 44.0);
    draw_text(cr, 120.0, 66.0, 25.0, FW_BLACK, C_TEXT_R, C_TEXT_G, C_TEXT_B, 1.0, 0, "PS CLOUD");

    /* version pill */
    x = 120.0 + text_width(cr, FW_BLACK, 25.0, "PS CLOUD") + 12.0;
    fill_rrect(cr, x, 48.0, 54.0, 24.0, 12.0, 1.0, 1.0, 1.0, 0.06);
    draw_text(cr, x + 27.0, 64.0, 11.5, FW_SEMI, 0.68, 0.74, 0.88, 0.95, 1, "v" APP_VERSION);

    if (g_bake_static) return;

    /* right side pills */
    {
        int ns = g_app.net_state;
        const char *ntext;
        int ntone, nloading = 0;
        if (ns == NET_ONLINE) { ntext = "В СЕТИ"; ntone = 1; }
        else if (ns == NET_OFFLINE) { ntext = "НЕТ СЕТИ"; ntone = 2; }
        else { ntext = "ПОДКЛЮЧЕНИЕ"; ntone = 2; nloading = 1; }
        x = draw_top_pill(cr, 1216.0, 58.0, ntext, ntone, nloading, (double)t_ms);
    }
    {
        int ws = g_app.webman_state;
        const char *wtext;
        int wtone, wloading = 0;
        if (ws == WEBMAN_READY) { wtext = "WEBMAN ГОТОВ"; wtone = 1; }
        else if (ws == WEBMAN_MISSING) { wtext = "WEBMAN НЕ НАЙДЕН"; wtone = 0; }
        else { wtext = "WEBMAN…"; wtone = 2; wloading = 1; }
        draw_top_pill(cr, x - 10.0, 58.0, wtext, wtone, wloading, (double)t_ms);
    }
    (void)y;
}

/* ------------------------------------------------------------------ */
/* Home screen                                                        */
/* ------------------------------------------------------------------ */

static void draw_card(cairo_t *cr, int idx, double anim, uint64_t t_ms)
{
    const ServiceDef *s = &g_services[idx];
    double w = 564.0, h = 336.0;
    double x = 64.0 + idx * (w + 24.0);
    double y = 264.0 - 10.0 * anim;
    double ar = s->accent_r, ag = s->accent_g, ab = s->accent_b;
    double a2r = s->accent2_r, a2g = s->accent2_g, a2b = s->accent2_b;
    cairo_pattern_t *p;
    StatusView sv;

    /* soft accent glow around the selected card */
    if (anim > 0.01) {
        for (int i = 0; i < 9; i++) {
            double e = 3.0 + i * 3.2;
            stroke_rrect(cr, x - e, y - e, w + 2.0 * e, h + 2.0 * e, 28.0 + e,
                         ar, ag, ab, 0.040 * anim * (1.0 - i / 9.5), 7.0);
        }
        for (int i = 0; i < 4; i++) {
            double e = 2.0 + i * 2.2;
            fill_rrect(cr, x - e * 0.4, y + 14.0 - e * 0.2, w + e * 0.8, h + e * 0.8, 28.0 + e * 0.4,
                       0.0, 0.0, 0.0, 0.05 * anim);
        }
    }

    cairo_save(cr);
    rrect(cr, x, y, w, h, 28.0);
    cairo_clip(cr);

    /* base gradient */
    p = cairo_pattern_create_linear(x, y, x + w * 0.65, y + h);
    if (idx == SVC_VK) {
        cairo_pattern_add_color_stop_rgb(p, 0.0, 0.070 + 0.025 * anim, 0.180 + 0.030 * anim, 0.430 + 0.045 * anim);
        cairo_pattern_add_color_stop_rgb(p, 0.55, 0.045 + 0.012 * anim, 0.095 + 0.016 * anim, 0.240 + 0.024 * anim);
        cairo_pattern_add_color_stop_rgb(p, 1.0, 0.027 + 0.006 * anim, 0.050 + 0.008 * anim, 0.130 + 0.012 * anim);
    } else {
        cairo_pattern_add_color_stop_rgb(p, 0.0, 0.250 + 0.035 * anim, 0.080 + 0.015 * anim, 0.145 + 0.020 * anim);
        cairo_pattern_add_color_stop_rgb(p, 0.55, 0.130 + 0.016 * anim, 0.055 + 0.010 * anim, 0.110 + 0.012 * anim);
        cairo_pattern_add_color_stop_rgb(p, 1.0, 0.075 + 0.010 * anim, 0.038 + 0.006 * anim, 0.080 + 0.008 * anim);
    }
    cairo_set_source(cr, p);
    cairo_paint(cr);
    cairo_pattern_destroy(p);

    /* accent glow in the upper-right corner */
    {
        double gx = x + w * 0.86, gy = y + h * 0.04;
        double a = 0.30 + 0.22 * anim;
        p = cairo_pattern_create_radial(gx, gy, 0.0, gx, gy, 420.0);
        cairo_pattern_add_color_stop_rgba(p, 0.0, ar, ag, ab, a);
        cairo_pattern_add_color_stop_rgba(p, 0.45, ar, ag, ab, a * 0.42);
        cairo_pattern_add_color_stop_rgba(p, 1.0, ar, ag, ab, 0.0);
        cairo_set_source(cr, p);
        cairo_paint(cr);
        cairo_pattern_destroy(p);
    }
    /* second glow, lower-left, in accent2 */
    {
        double gx = x + w * 0.06, gy = y + h * 0.98;
        p = cairo_pattern_create_radial(gx, gy, 0.0, gx, gy, 300.0);
        cairo_pattern_add_color_stop_rgba(p, 0.0, a2r, a2g, a2b, 0.22 + 0.10 * anim);
        cairo_pattern_add_color_stop_rgba(p, 1.0, a2r, a2g, a2b, 0.0);
        cairo_set_source(cr, p);
        cairo_paint(cr);
        cairo_pattern_destroy(p);
    }

    /* decorative rings and watermark */
    cairo_set_line_width(cr, 1.3);
    col(cr, 1.0, 1.0, 1.0, 0.055);
    cairo_arc(cr, x + w - 10.0, y + h - 4.0, 150.0, 0.0, 2.0 * M_PI);
    cairo_stroke(cr);
    col(cr, 1.0, 1.0, 1.0, 0.035);
    cairo_arc(cr, x + w - 10.0, y + h - 4.0, 195.0, 0.0, 2.0 * M_PI);
    cairo_stroke(cr);
    draw_watermark(cr, idx, x + w - 74.0, y + h - 46.0, 78.0, 0.060 + 0.015 * anim);

    /* subtle top edge highlight */
    p = cairo_pattern_create_linear(x, y, x, y + 90.0);
    cairo_pattern_add_color_stop_rgba(p, 0.0, 1.0, 1.0, 1.0, 0.10 + 0.04 * anim);
    cairo_pattern_add_color_stop_rgba(p, 1.0, 1.0, 1.0, 1.0, 0.0);
    cairo_rectangle(cr, x, y, w, 90.0);
    cairo_set_source(cr, p);
    cairo_fill(cr);
    cairo_pattern_destroy(p);
    cairo_restore(cr);

    /* border */
    stroke_rrect(cr, x + 0.75, y + 0.75, w - 1.5, h - 1.5, 27.5,
                 1.0, 1.0, 1.0, 0.08 + 0.02 * anim, 1.5);
    if (anim > 0.01) {
        stroke_rrect(cr, x + 1.0, y + 1.0, w - 2.0, h - 2.0, 27.0, ar, ag, ab, 0.55 + 0.35 * anim, 1.8);
    }

    /* icon */
    draw_service_icon(cr, idx, x + 32.0, y + 30.0, 92.0);

    /* domain pill (top-right) */
    {
        double tw = text_width(cr, FW_SEMI, 13.0, s->domain);
        double pw = 14.0 + 7.0 + 7.0 + tw + 14.0;
        double px = x + w - 32.0 - pw;
        fill_rrect(cr, px, y + 40.0, pw, 32.0, 16.0, 1.0, 1.0, 1.0, 0.075);
        stroke_rrect(cr, px + 0.5, y + 40.5, pw - 1.0, 31.0, 15.5, 1.0, 1.0, 1.0, 0.09, 1.0);
        cairo_arc(cr, px + 17.0, y + 56.0, 3.6, 0.0, 2.0 * M_PI);
        col(cr, ar, ag, ab, 1.0);
        cairo_fill(cr);
        draw_text(cr, px + 28.0, y + 60.5, 13.0, FW_SEMI, 0.90, 0.93, 0.98, 0.90, 0, s->domain);
    }

    /* title */
    draw_text(cr, x + 32.0, y + 176.0, 38.0, FW_BLACK, 0.985, 0.990, 1.0, 1.0, 0, s->name);

    /* tagline */
    draw_wrapped(cr, x + 32.0, y + 212.0, w - 64.0, 17.0, FW_REG, 1.0, 1.0, 1.0, 0.76, 24.0, 2, s->tagline);

    /* divider */
    col(cr, 1.0, 1.0, 1.0, 0.09);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, x + 32.0, y + 266.5);
    cairo_line_to(cr, x + w - 32.0, y + 266.5);
    cairo_stroke(cr);

    /* status row (drawn live on PS3) */
    if (!g_bake_static) {
        service_status(idx, t_ms, &sv);
        {
            double tr, tg, tb;
            double cy = y + 302.0;
            tone_rgb(sv.tone, &tr, &tg, &tb);
            draw_status_dot(cr, x + 40.0, cy, sv.tone, sv.loading, (double)t_ms);
            draw_text(cr, x + 56.0, cy + 5.5, 15.5, FW_MED, tr, tg, tb, 0.98, 0, sv.text);
        }
    }

    /* action pill */
    {
        double pw = 150.0, ph = 38.0;
        double px = x + w - 32.0 - pw, py = y + 302.0 - ph * 0.5;
        if (anim > 0.5) {
            p = cairo_pattern_create_linear(px, py, px + pw, py + ph);
            cairo_pattern_add_color_stop_rgb(p, 0.0, ar, ag, ab);
            cairo_pattern_add_color_stop_rgb(p, 1.0, a2r, a2g, a2b);
            rrect(cr, px, py, pw, ph, 19.0);
            cairo_set_source(cr, p);
            cairo_fill(cr);
            cairo_pattern_destroy(p);
            stroke_rrect(cr, px + 0.5, py + 0.5, pw - 1.0, ph - 1.0, 18.5, 1.0, 1.0, 1.0, 0.22, 1.0);
            draw_text(cr, px + 22.0, py + 24.5, 15.5, FW_SEMI, 1.0, 1.0, 1.0, 1.0, 0, "Запустить");
            /* arrow */
            col(cr, 1.0, 1.0, 1.0, 0.95);
            cairo_set_line_width(cr, 2.2);
            cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
            cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
            cairo_move_to(cr, px + pw - 36.0, py + 19.0);
            cairo_line_to(cr, px + pw - 26.0, py + 19.0);
            cairo_move_to(cr, px + pw - 30.5, py + 14.5);
            cairo_line_to(cr, px + pw - 26.0, py + 19.0);
            cairo_line_to(cr, px + pw - 30.5, py + 23.5);
            cairo_stroke(cr);
        } else {
            fill_rrect(cr, px, py, pw, ph, 19.0, 1.0, 1.0, 1.0, 0.070);
            stroke_rrect(cr, px + 0.5, py + 0.5, pw - 1.0, ph - 1.0, 18.5, 1.0, 1.0, 1.0, 0.11, 1.0);
            draw_text(cr, px + 22.0, py + 24.5, 15.5, FW_SEMI, 1.0, 1.0, 1.0, 0.80, 0, "Запустить");
            col(cr, 1.0, 1.0, 1.0, 0.65);
            cairo_set_line_width(cr, 2.2);
            cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
            cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
            cairo_move_to(cr, px + pw - 36.0, py + 19.0);
            cairo_line_to(cr, px + pw - 26.0, py + 19.0);
            cairo_move_to(cr, px + pw - 30.5, py + 14.5);
            cairo_line_to(cr, px + pw - 26.0, py + 19.0);
            cairo_line_to(cr, px + pw - 30.5, py + 23.5);
            cairo_stroke(cr);
        }
    }
}

static void draw_home(cairo_t *cr, uint64_t t_ms)
{
    /* heading */
    {
        double tw = tracked_width(cr, 12.0, FW_SEMI, 1.2, "ОБЛАЧНЫЕ СЕРВИСЫ");
        double pw = 14.0 + 7.0 + 8.0 + tw + 16.0;
        fill_rrect(cr, 64.0, 108.0, pw, 28.0, 14.0, 0.18, 0.42, 0.95, 0.22);
        stroke_rrect(cr, 64.5, 108.5, pw - 1.0, 27.0, 13.5, 0.45, 0.68, 1.0, 0.30, 1.0);
        cairo_arc(cr, 82.0, 122.0, 3.5, 0.0, 2.0 * M_PI);
        col(cr, 0.48, 0.72, 1.0, 1.0);
        cairo_fill(cr);
        draw_text_tracked(cr, 94.0, 126.5, 12.0, FW_SEMI, 0.74, 0.85, 1.0, 0.98, 1.2, "ОБЛАЧНЫЕ СЕРВИСЫ");
    }

    draw_text(cr, 64.0, 184.0, 48.0, FW_BLACK, C_TEXT_R, C_TEXT_G, C_TEXT_B, 1.0, 0, "Облачный гейминг на PS3");
    draw_text(cr, 66.0, 220.0, 19.0, FW_REG, C_SEC_R, C_SEC_G, C_SEC_B, 0.96, 0,
              "Запускайте VK Cloud Gaming и Яндекс Игромир с консоли");

    draw_card(cr, SVC_VK, g_app.sel_anim[SVC_VK] / 1000.0, t_ms);
    draw_card(cr, SVC_YANDEX, g_app.sel_anim[SVC_YANDEX] / 1000.0, t_ms);

    /* note above the bottom bar */
    draw_text(cr, 640.0, 626.0, 14.5, FW_REG, C_MUT_R, C_MUT_G, C_MUT_B, 0.95, 1,
              "Сервисы требуют современный браузер  •  подробности в справке");

    /* bottom bar */
    fill_rrect(cr, 64.0, 646.0, 1152.0, 48.0, 16.0, 1.0, 1.0, 1.0, 0.040);
    stroke_rrect(cr, 64.5, 646.5, 1151.0, 47.0, 15.5, 1.0, 1.0, 1.0, 0.065, 1.0);

    {
        double x = 90.0, yc = 670.0;
        x = draw_hint(cr, x, yc, GLYPH_CROSS, "Запустить", 15.5, 0, C_TEXT_R, C_TEXT_G, C_TEXT_B, 0.95) + 26.0;
        x = draw_hint(cr, x, yc, GLYPH_TRIANGLE, "Справка", 15.5, 0, C_TEXT_R, C_TEXT_G, C_TEXT_B, 0.88) + 26.0;
        x = draw_hint(cr, x, yc, GLYPH_CIRCLE, "Выход", 15.5, 0, C_TEXT_R, C_TEXT_G, C_TEXT_B, 0.88);
    }
    {
        double x = 1188.0, yc = 670.0;
        double tw = text_width(cr, FW_MED, 15.0, "Выбор сервиса");
        draw_text(cr, x, yc + 5.5, 15.0, FW_MED, C_SEC_R, C_SEC_G, C_SEC_B, 0.92, 2, "Выбор сервиса");
        x -= tw + 12.0;
        draw_glyph(cr, x - 40.0, yc, 12.0, GLYPH_LEFT, 0);
        draw_glyph(cr, x - 12.0, yc, 12.0, GLYPH_RIGHT, 0);
    }
}

/* ------------------------------------------------------------------ */
/* Detail screen                                                      */
/* ------------------------------------------------------------------ */

static void draw_qr(cairo_t *cr, const ServiceDef *s, double x, double y, double tile)
{
    double pad = 13.0;
    double inner = tile - pad * 2.0;
    double mod = floor(inner / s->qr_size);
    double total = mod * s->qr_size;
    double ox = x + (tile - total) * 0.5;
    double oy = y + (tile - total) * 0.5;

    fill_rrect(cr, x, y, tile, tile, 18.0, 1.0, 1.0, 1.0, 1.0);
    col(cr, 0.027, 0.063, 0.129, 1.0);
    for (int r = 0; r < s->qr_size; r++) {
        const char *row = s->qr[r];
        for (int c = 0; c < s->qr_size; c++) {
            if (row[c] == '1') {
                cairo_rectangle(cr, ox + c * mod, oy + r * mod, mod + 0.02, mod + 0.02);
            }
        }
    }
    cairo_fill(cr);
}

static void draw_detail_row(cairo_t *cr, double y, const char *label, const char *value,
                            int tone, int loading, double t_ms)
{
    double r, g, b;
    double x_label = 92.0;
    double x_right = 732.0;
    double tw;

    tone_rgb(tone, &r, &g, &b);
    draw_text(cr, x_label, y + 5.5, 16.0, FW_MED, 0.87, 0.90, 0.96, 0.96, 0, label);
    if (g_bake_static) return;
    tw = text_width(cr, FW_SEMI, 15.5, value);
    draw_text(cr, x_right, y + 5.5, 15.5, FW_SEMI, r, g, b, 0.98, 2, value);
    if (loading) {
        draw_spinner(cr, x_right - tw - 17.0, y, 6.0, t_ms, r, g, b, 1.9);
    } else {
        cairo_arc(cr, x_right - tw - 17.0, y, 6.0, 0.0, 2.0 * M_PI);
        col(cr, r, g, b, 0.20);
        cairo_fill(cr);
        cairo_arc(cr, x_right - tw - 17.0, y, 3.4, 0.0, 2.0 * M_PI);
        col(cr, r, g, b, 1.0);
        cairo_fill(cr);
    }
}

static void draw_detail(cairo_t *cr, uint64_t t_ms)
{
    int idx = g_app.detail_service;
    const ServiceDef *s = &g_services[idx];
    ServiceProbe *pr = &g_app.probe[idx];
    char buf[128];
    int tone;
    double r, g, b;

    /* header */
    {
        double tw = tracked_width(cr, 12.0, FW_SEMI, 1.2, s->name_short);
        double pw = 14.0 + 8.0 + tw + 16.0;
        fill_rrect(cr, 64.0, 104.0, pw, 28.0, 14.0, s->accent_r, s->accent_g, s->accent_b, 0.22);
        stroke_rrect(cr, 64.5, 104.5, pw - 1.0, 27.0, 13.5, s->accent_r, s->accent_g, s->accent_b, 0.45, 1.0);
        cairo_arc(cr, 82.0, 118.0, 3.5, 0.0, 2.0 * M_PI);
        col(cr, s->accent_r, s->accent_g, s->accent_b, 1.0);
        cairo_fill(cr);
        draw_text_tracked(cr, 94.0, 122.5, 12.0, FW_SEMI, 0.95, 0.96, 1.0, 0.98, 1.2, s->name_short);
    }
    draw_text(cr, 64.0, 176.0, 46.0, FW_BLACK, C_TEXT_R, C_TEXT_G, C_TEXT_B, 1.0, 0, s->name);
    draw_wrapped(cr, 66.0, 204.0, 696.0, 16.0, FW_REG, C_SEC_R, C_SEC_G, C_SEC_B, 0.95, 22.0, 2, s->description);

    /* left: connection panel */
    fill_rrect(cr, 64.0, 246.0, 696.0, 248.0, 24.0, 1.0, 1.0, 1.0, 0.038);
    stroke_rrect(cr, 64.5, 246.5, 695.0, 247.0, 23.5, 1.0, 1.0, 1.0, 0.065, 1.0);
    draw_text_tracked(cr, 92.0, 278.0, 12.5, FW_SEMI, C_MUT_R, C_MUT_G, C_MUT_B, 0.98, 1.0, "ПРОВЕРКА ПОДКЛЮЧЕНИЯ");

    /* rows */
    {
        /* row 1: PS3 network */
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
        draw_detail_row(cr, 314.0, "Сеть PlayStation 3", val, tone, ld, (double)t_ms);
    }
    {
        /* row 2: DNS */
        int ns = g_app.net_state;
        const char *val;
        int ld = 0;
        if (ns == NET_OFFLINE) { tone = 2; val = "Нет сети"; }
        else if (pr->state == PROBE_FAIL_DNS) { tone = 3; val = "Не удалось определить IP"; }
        else if (pr->state == PROBE_OK || pr->state == PROBE_TCP || pr->state == PROBE_FAIL_TCP) {
            tone = 1;
            snprintf(buf, sizeof(buf), "%s → %s", s->domain, pr->ip[0] ? pr->ip : "…");
            val = buf;
        } else if (pr->state == PROBE_DNS || probe_timed_out(idx, t_ms)) {
            tone = 4; ld = 1; val = "Определение адреса…";
        } else { tone = 0; val = "Ожидание"; }
        draw_detail_row(cr, 358.0, "DNS сервиса", val, tone, ld, (double)t_ms);
    }
    {
        /* row 3: TCP 443 */
        int ns = g_app.net_state;
        const char *val;
        int ld = 0;
        if (ns == NET_OFFLINE) { tone = 2; val = "Нет сети"; }
        else if (probe_timed_out(idx, t_ms)) { tone = 2; val = "Нет ответа"; }
        else if (pr->state == PROBE_OK) { tone = 1; val = "Доступен (порт 443)"; }
        else if (pr->state == PROBE_FAIL_TCP) { tone = 3; val = "Не отвечает"; }
        else if (pr->state == PROBE_FAIL_DNS) { tone = 3; val = "Недоступен"; }
        else if (pr->state == PROBE_TCP || pr->state == PROBE_DNS) { tone = 4; ld = 1; val = "Проверка…"; }
        else { tone = 0; val = "Ожидание"; }
        draw_detail_row(cr, 402.0, "Сервер сервиса (TCP 443)", val, tone, ld, (double)t_ms);
    }
    {
        /* row 4: webMAN */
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
        draw_detail_row(cr, 446.0, "webMAN MOD • запуск браузера", val, tone, ld, (double)t_ms);
    }
    /* separators */
    for (int i = 0; i < 3; i++) {
        double y = 336.0 + i * 44.0;
        col(cr, 1.0, 1.0, 1.0, 0.055);
        cairo_set_line_width(cr, 1.0);
        cairo_move_to(cr, 92.0, y + 0.5);
        cairo_line_to(cr, 732.0, y + 0.5);
        cairo_stroke(cr);
    }

    /* left: requirements panel */
    fill_rrect(cr, 64.0, 508.0, 696.0, 124.0, 24.0, 1.0, 1.0, 1.0, 0.038);
    stroke_rrect(cr, 64.5, 508.5, 695.0, 123.0, 23.5, 1.0, 1.0, 1.0, 0.065, 1.0);
    draw_text_tracked(cr, 92.0, 536.0, 12.5, FW_SEMI, C_MUT_R, C_MUT_G, C_MUT_B, 0.98, 1.0, "ТРЕБОВАНИЯ СЕРВИСА");
    {
        double cx = 92.0, cy = 552.0;
        for (int i = 0; i < 3; i++) {
            double tw = text_width(cr, FW_MED, 14.0, s->requirements[i]);
            double cw = tw + 28.0;
            if (cx + cw > 736.0) break;
            fill_rrect(cr, cx, cy, cw, 30.0, 15.0, 1.0, 1.0, 1.0, 0.055);
            stroke_rrect(cr, cx + 0.5, cy + 0.5, cw - 1.0, 29.0, 14.5, 1.0, 1.0, 1.0, 0.075, 1.0);
            draw_text(cr, cx + 14.0, cy + 20.0, 14.0, FW_MED, 0.90, 0.92, 0.97, 0.95, 0, s->requirements[i]);
            cx += cw + 10.0;
        }
    }
    {
        double nx = 92.0;
        cairo_arc(cr, nx + 6.0, 605.0, 5.5, 0.0, 2.0 * M_PI);
        col(cr, 1.0, 0.72, 0.36, 1.0);
        cairo_fill(cr);
        draw_text(cr, nx + 20.0, 610.0, 13.5, FW_MED, 1.0, 0.78, 0.48, 0.96, 0, s->note);
    }

    /* right: QR panel */
    fill_rrect(cr, 792.0, 246.0, 424.0, 386.0, 24.0, 1.0, 1.0, 1.0, 0.038);
    stroke_rrect(cr, 792.5, 246.5, 423.0, 385.0, 23.5, 1.0, 1.0, 1.0, 0.065, 1.0);
    draw_text(cr, 816.0, 282.0, 21.0, FW_BOLD, C_TEXT_R, C_TEXT_G, C_TEXT_B, 1.0, 0, "Открыть на телефоне");
    draw_wrapped(cr, 816.0, 306.0, 376.0, 14.0, FW_REG, C_SEC_R, C_SEC_G, C_SEC_B, 0.92, 20.0, 2,
                 "Наведите камеру — сервис откроется на устройстве, где он работает.");
    draw_qr(cr, s, 792.0 + (424.0 - 250.0) * 0.5, 336.0, 250.0);
    draw_text(cr, 1004.0, 612.0, 13.5, FW_MED, C_SEC_R, C_SEC_G, C_SEC_B, 0.92, 1, s->url);

    /* bottom action bar */
    {
        int sending = (g_app.launch_state == LAUNCH_SENDING);
        int failed = (g_app.launch_state == LAUNCH_FAILED || g_app.launch_state == LAUNCH_NO_WEBMAN);
        double bx = 64.0, by = 646.0, bw = 360.0, bh = 48.0;
        cairo_pattern_t *p = cairo_pattern_create_linear(bx, by, bx + bw, by + bh);
        if (failed) {
            cairo_pattern_add_color_stop_rgb(p, 0.0, 1.0, 0.55, 0.28);
            cairo_pattern_add_color_stop_rgb(p, 1.0, 0.93, 0.22, 0.36);
        } else {
            cairo_pattern_add_color_stop_rgb(p, 0.0, s->accent_r, s->accent_g, s->accent_b);
            cairo_pattern_add_color_stop_rgb(p, 1.0, s->accent2_r, s->accent2_g, s->accent2_b);
        }
        for (int i = 0; i < 5; i++) {
            double e = 2.0 + i * 2.4;
            stroke_rrect(cr, bx - e, by - e, bw + 2.0 * e, bh + 2.0 * e, 16.0 + e,
                         s->accent_r, s->accent_g, s->accent_b, 0.035 * (1.0 - i / 6.0), 5.0);
        }
        rrect(cr, bx, by, bw, bh, 16.0);
        cairo_set_source(cr, p);
        cairo_fill(cr);
        cairo_pattern_destroy(p);
        stroke_rrect(cr, bx + 0.5, by + 0.5, bw - 1.0, bh - 1.0, 15.5, 1.0, 1.0, 1.0, 0.22, 1.0);

        if (sending) {
            draw_spinner(cr, bx + 30.0, by + 24.0, 9.0, (double)t_ms, 1.0, 1.0, 1.0, 2.4);
            draw_text(cr, bx + 52.0, by + 30.0, 17.0, FW_SEMI, 1.0, 1.0, 1.0, 1.0, 0, "Отправляю команду…");
        } else {
            draw_glyph(cr, bx + 30.0, by + 24.0, 12.0, GLYPH_CROSS, 1);
            draw_text(cr, bx + 52.0, by + 30.0, 17.0, FW_SEMI, 1.0, 1.0, 1.0, 1.0, 0,
                      failed ? "Повторить запуск" : "Запустить в браузере PS3");
        }
    }
    {
        double x = 446.0, yc = 670.0;
        x = draw_hint(cr, x, yc, GLYPH_CIRCLE, "Назад", 15.5, 0, C_TEXT_R, C_TEXT_G, C_TEXT_B, 0.90) + 24.0;
        x = draw_hint(cr, x, yc, GLYPH_TRIANGLE, "Справка", 15.5, 0, C_TEXT_R, C_TEXT_G, C_TEXT_B, 0.90) + 24.0;
        draw_hint(cr, x, yc, GLYPH_SQUARE, "Обновить", 15.5, 0, C_TEXT_R, C_TEXT_G, C_TEXT_B, 0.90);
    }
    (void)r; (void)g; (void)b;
}

/* ------------------------------------------------------------------ */
/* Overlays                                                           */
/* ------------------------------------------------------------------ */

static void draw_help_overlay(cairo_t *cr)
{
    double px = 140.0, py = 60.0, pw = 1000.0, ph = 600.0;

    col(cr, 0.012, 0.022, 0.055, 0.86);
    cairo_paint(cr);

    for (int i = 0; i < 8; i++) {
        double e = 4.0 + i * 4.0;
        stroke_rrect(cr, px - e, py - e, pw + 2.0 * e, ph + 2.0 * e, 28.0 + e, 0.25, 0.48, 1.0, 0.022, 8.0);
    }
    fill_rrect(cr, px, py, pw, ph, 28.0, 0.055, 0.090, 0.180, 0.985);
    stroke_rrect(cr, px + 0.5, py + 0.5, pw - 1.0, ph - 1.0, 27.5, 1.0, 1.0, 1.0, 0.11, 1.0);

    draw_text(cr, 184.0, 122.0, 36.0, FW_BLACK, C_TEXT_R, C_TEXT_G, C_TEXT_B, 1.0, 0, "Как это работает");
    draw_text(cr, 186.0, 150.0, 16.0, FW_REG, C_SEC_R, C_SEC_G, C_SEC_B, 0.95, 0,
              "Коротко о запуске облачных сервисов с PlayStation 3");

    {
        double x = 1096.0;
        double tw = text_width(cr, FW_MED, 15.0, "Закрыть");
        draw_text(cr, x, 126.0, 15.0, FW_MED, C_SEC_R, C_SEC_G, C_SEC_B, 0.95, 2, "Закрыть");
        draw_glyph(cr, x - tw - 24.0, 120.5, 12.0, GLYPH_CIRCLE, 0);
    }

    col(cr, 1.0, 1.0, 1.0, 0.08);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, 184.0, 168.5);
    cairo_line_to(cr, 1096.0, 168.5);
    cairo_stroke(cr);

    {
        struct { int n; double ty; const char *title; const char *body; } items[4] = {
            { 1, 204.0, "Выберите сервис",
              "Переключайтесь между VK Cloud Gaming и Яндекс Игромир стрелками ← → или левым стиком." },
            { 2, 278.0, "Запуск с консоли",
              "Кнопка «Запустить» отправляет ссылку встроенному браузеру PS3 через webMAN MOD. В настройках webMAN должен быть включён локальный веб-сервер (порт 80)." },
            { 3, 374.0, "Важное ограничение",
              "VK Cloud Gaming и Яндекс Игромир работают только в современных браузерах (Chrome 109+, Edge 109+, Яндекс Браузер 23+) с WebRTC. Штатный браузер PlayStation 3 не поддерживается, поэтому полноценно играть в облаке прямо на PS3 не получится." },
            { 4, 482.0, "Запасной вариант",
              "На экране сервиса есть QR-код: отсканируйте его телефоном или откройте ссылку на ПК — там облачный гейминг работает полноценно." }
        };
        for (int i = 0; i < 4; i++) {
            double cy = items[i].ty - 6.0;
            cairo_arc(cr, 202.0, cy, 17.0, 0.0, 2.0 * M_PI);
            col(cr, 0.18, 0.42, 0.95, 0.35);
            cairo_fill(cr);
            cairo_arc(cr, 202.0, cy, 17.0, 0.0, 2.0 * M_PI);
            col(cr, 0.50, 0.72, 1.0, 0.55);
            cairo_set_line_width(cr, 1.2);
            cairo_stroke(cr);
            {
                char num[4];
                snprintf(num, sizeof(num), "%d", items[i].n);
                draw_text(cr, 202.0, cy + 6.5, 17.0, FW_BOLD, 0.82, 0.90, 1.0, 1.0, 1, num);
            }
            draw_text(cr, 236.0, items[i].ty, 19.0, FW_BOLD, C_TEXT_R, C_TEXT_G, C_TEXT_B, 1.0, 0, items[i].title);
            draw_wrapped(cr, 236.0, items[i].ty + 25.0, 850.0, 15.5, FW_REG, C_SEC_R, C_SEC_G, C_SEC_B, 0.96, 22.0, 3, items[i].body);
        }
    }

    col(cr, 1.0, 1.0, 1.0, 0.07);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, 184.0, 566.5);
    cairo_line_to(cr, 1096.0, 566.5);
    cairo_stroke(cr);

    draw_text(cr, 184.0, 590.0, 13.5, FW_REG, C_MUT_R, C_MUT_G, C_MUT_B, 0.95, 0,
              "PS Cloud — неофициальный homebrew-лаунчер. Не связан с VK, Яндексом, Sony или webMAN.");
    draw_text(cr, 184.0, 610.0, 13.5, FW_REG, C_MUT_R, C_MUT_G, C_MUT_B, 0.95, 0,
              "VK Cloud Gaming и Яндекс Игромир — товарные знаки их правообладателей.");

    {
        double x = 184.0, yc = 636.0;
        x = draw_hint(cr, x, yc, GLYPH_CROSS, "Закрыть", 14.5, 0, C_TEXT_R, C_TEXT_G, C_TEXT_B, 0.90) + 24.0;
        draw_hint(cr, x, yc, GLYPH_CIRCLE, "Назад", 14.5, 0, C_TEXT_R, C_TEXT_G, C_TEXT_B, 0.90);
        draw_text(cr, 1096.0, yc + 5.0, 13.5, FW_MED, C_MUT_R, C_MUT_G, C_MUT_B, 0.90, 2, "PS Cloud v" APP_VERSION);
    }
}

static void draw_launch_error_overlay(cairo_t *cr, uint64_t t_ms)
{
    double px = 300.0, py = 190.0, pw = 680.0, ph = 320.0;
    const char *msg;
    (void)t_ms;

    col(cr, 0.012, 0.022, 0.055, 0.82);
    cairo_paint(cr);

    for (int i = 0; i < 8; i++) {
        double e = 4.0 + i * 4.0;
        stroke_rrect(cr, px - e, py - e, pw + 2.0 * e, ph + 2.0 * e, 26.0 + e, 1.0, 0.55, 0.30, 0.022, 8.0);
    }
    fill_rrect(cr, px, py, pw, ph, 26.0, 0.060, 0.092, 0.180, 0.99);
    stroke_rrect(cr, px + 0.5, py + 0.5, pw - 1.0, ph - 1.0, 25.5, 1.0, 0.75, 0.45, 0.30, 1.0);

    /* warning icon */
    cairo_arc(cr, px + 58.0, py + 62.0, 26.0, 0.0, 2.0 * M_PI);
    col(cr, 1.0, 0.70, 0.28, 0.16);
    cairo_fill(cr);
    cairo_arc(cr, px + 58.0, py + 62.0, 26.0, 0.0, 2.0 * M_PI);
    col(cr, 1.0, 0.74, 0.36, 0.70);
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);
    draw_text(cr, px + 58.0, py + 72.0, 30.0, FW_BLACK, 1.0, 0.80, 0.44, 1.0, 1, "!");

    draw_text(cr, px + 100.0, py + 70.0, 26.0, FW_BOLD, C_TEXT_R, C_TEXT_G, C_TEXT_B, 1.0, 0, "Браузер не запустился");

    (void)g_app.launch_state;
    msg = "webMAN MOD не найден или не принял команду. Установите webMAN MOD, включите локальный веб-сервер (порт 80) и повторите попытку.";
    draw_wrapped(cr, px + 40.0, py + 126.0, pw - 80.0, 16.0, FW_REG, 0.88, 0.91, 0.97, 0.96, 23.0, 2, msg);
    draw_wrapped(cr, px + 40.0, py + 184.0, pw - 80.0, 15.0, FW_REG, C_SEC_R, C_SEC_G, C_SEC_B, 0.94, 22.0, 2,
                 "А пока отсканируйте QR-код на экране сервиса — он откроет сервис на телефоне или ПК, где облачный гейминг работает.");

    {
        double x = px + 40.0, yc = py + ph - 38.0;
        x = draw_hint(cr, x, yc, GLYPH_CROSS, "Повторить", 15.0, 0, C_TEXT_R, C_TEXT_G, C_TEXT_B, 0.92) + 26.0;
        draw_hint(cr, x, yc, GLYPH_CIRCLE, "Закрыть", 15.0, 0, C_TEXT_R, C_TEXT_G, C_TEXT_B, 0.92);
    }
}

static void draw_launch_ok_overlay(cairo_t *cr, uint64_t t_ms)
{
    double px = 330.0, py = 206.0, pw = 620.0, ph = 300.0;

    col(cr, 0.012, 0.022, 0.055, 0.88);
    cairo_paint(cr);

    for (int i = 0; i < 9; i++) {
        double e = 4.0 + i * 4.0;
        stroke_rrect(cr, px - e, py - e, pw + 2.0 * e, ph + 2.0 * e, 28.0 + e, 0.25, 0.55, 1.0, 0.025, 8.0);
    }
    fill_rrect(cr, px, py, pw, ph, 28.0, 0.060, 0.095, 0.190, 0.99);
    stroke_rrect(cr, px + 0.5, py + 0.5, pw - 1.0, ph - 1.0, 27.5, 0.45, 0.68, 1.0, 0.45, 1.4);

    /* animated spinner + check mark (spinner is live-only; the static check is baked) */
    if (!g_bake_static) {
        draw_spinner(cr, px + pw * 0.5, py + 92.0, 32.0, (double)t_ms, 0.50, 0.72, 1.0, 4.0);
    }
    col(cr, 0.48, 0.88, 0.68, 1.0);
    cairo_set_line_width(cr, 4.0);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, px + pw * 0.5 - 12.0, py + 93.0);
    cairo_line_to(cr, px + pw * 0.5 - 3.0, py + 102.0);
    cairo_line_to(cr, px + pw * 0.5 + 14.0, py + 82.0);
    cairo_stroke(cr);

    draw_text(cr, px + pw * 0.5, py + 174.0, 28.0, FW_BOLD, C_TEXT_R, C_TEXT_G, C_TEXT_B, 1.0, 1, "Браузер PS3 запускается…");
    draw_text(cr, px + pw * 0.5, py + 208.0, 16.5, FW_REG, C_SEC_R, C_SEC_G, C_SEC_B, 0.96, 1, "Команда отправлена через webMAN MOD.");
    draw_text(cr, px + pw * 0.5, py + 238.0, 14.0, FW_REG, C_MUT_R, C_MUT_G, C_MUT_B, 0.95, 1,
              "Если браузер не открылся, проверьте настройки webMAN.");
}

/* ------------------------------------------------------------------ */
/* Public API                                                         */
/* ------------------------------------------------------------------ */

void ui_init(void)
{
    memset(&g_app, 0, sizeof(g_app));
    g_app.net_state = NET_UNKNOWN;
    g_app.webman_state = WEBMAN_UNKNOWN;
    g_app.screen = SCREEN_HOME;
    g_app.selected = SVC_VK;
    g_app.overlay = OVERLAY_NONE;
    g_app.detail_service = SVC_VK;
    g_app.sel_anim[SVC_VK] = 1000;
    g_app.sel_anim[SVC_YANDEX] = 0;
    g_app.fade = 1000;
    g_app.fade_dir = 0;
    g_app.pending_screen = -1;
    g_app.launch_state = LAUNCH_IDLE;
    g_app.webman_port = 80;
    g_app.probe[SVC_VK].state = PROBE_IDLE;
    g_app.probe[SVC_YANDEX].state = PROBE_IDLE;
}

void ui_shutdown(void)
{
}

static void ui_begin_screen(int screen)
{
    if (screen == g_app.screen) return;
    if (g_app.pending_screen >= 0) return;
    g_app.pending_screen = screen;
    g_app.fade_dir = -1;
}

static void ui_open_detail(int idx)
{
    g_app.detail_service = idx;
    g_app.launch_state = LAUNCH_IDLE;
    ui_begin_screen(SCREEN_DETAIL);
}

static void ui_close_overlay(void)
{
    if (g_app.overlay == OVERLAY_LAUNCH_ERR) {
        g_app.launch_state = LAUNCH_IDLE;
    }
    g_app.overlay = OVERLAY_NONE;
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
    g_app.launch_started_ms = (int)app_now_ms();

    if (g_app.webman_state != WEBMAN_READY) {
        /* Try a fresh probe next time; show a clear explanation right now. */
        app_net_request_webman();
        g_app.launch_state = LAUNCH_NO_WEBMAN;
        g_app.overlay = OVERLAY_LAUNCH_ERR;
        return;
    }

    g_app.launch_state = LAUNCH_SENDING;
    ok = app_net_webman_open(s->url);
    if (ok) {
        g_app.launch_state = LAUNCH_SUCCESS;
        g_app.overlay = OVERLAY_LAUNCH_OK;
    } else {
        g_app.webman_state = WEBMAN_UNKNOWN;
        app_net_request_webman();
        g_app.launch_state = LAUNCH_FAILED;
        g_app.overlay = OVERLAY_LAUNCH_ERR;
    }
}

void ui_tick(uint64_t now_ms)
{
    int dt = (int)(now_ms - (uint64_t)g_app.tick_ms);
    if (dt < 0) dt = 0;
    if (dt > 100) dt = 100;
    g_app.tick_ms = (int)now_ms;

    /* selection animation */
    for (int i = 0; i < SVC_COUNT; i++) {
        int target = (i == g_app.selected) ? 1000 : 0;
        int cur = g_app.sel_anim[i];
        int diff = target - cur;
        int step = (int)(diff * (1.0 - exp(-(double)dt / 70.0)));
        if (step == 0 && diff != 0) step = diff > 0 ? 1 : -1;
        cur += step;
        if ((diff > 0 && cur > target) || (diff < 0 && cur < target)) cur = target;
        g_app.sel_anim[i] = cur;
    }

    /* screen transition */
    if (g_app.fade_dir < 0) {
        g_app.fade -= (int)(dt * 4.2);
        if (g_app.fade <= 0) {
            g_app.fade = 0;
            if (g_app.pending_screen >= 0) {
                g_app.screen = g_app.pending_screen;
                g_app.pending_screen = -1;
            }
            g_app.fade_dir = 1;
            app_net_request_webman();
            app_net_request_probes();
        }
    } else if (g_app.fade_dir > 0) {
        g_app.fade += (int)(dt * 3.2);
        if (g_app.fade >= 1000) {
            g_app.fade = 1000;
            g_app.fade_dir = 0;
        }
    }

    /* launch success -> leave the app so webMAN can bring up the browser */
    if (g_app.launch_state == LAUNCH_SUCCESS && g_app.overlay == OVERLAY_LAUNCH_OK) {
        if ((uint32_t)now_ms - (uint32_t)(unsigned int)g_app.launch_started_ms > 2000u) {
            g_app.exit_requested = 1;
        }
    }
}

void ui_input(unsigned int pressed, int stick_x, int stick_y)
{
    static int stick_latch = 0;
    (void)stick_y;

    if (g_app.fade_dir < 0) return; /* screen is fading out */

    /* overlays first */
    if (g_app.overlay == OVERLAY_HELP) {
        if (pressed & (PAD_CROSS | PAD_CIRCLE | PAD_TRI)) {
            g_app.btn_flash_ms = (int)app_now_ms();
            ui_close_overlay();
        }
        return;
    }
    if (g_app.overlay == OVERLAY_LAUNCH_ERR) {
        if (pressed & PAD_CROSS) {
            g_app.btn_flash_ms = (int)app_now_ms();
            ui_do_launch();
        } else if (pressed & PAD_CIRCLE) {
            g_app.btn_flash_ms = (int)app_now_ms();
            ui_close_overlay();
        }
        return;
    }
    if (g_app.overlay == OVERLAY_LAUNCH_OK) {
        return;
    }

    if (g_app.screen == SCREEN_HOME) {
        int newsel = g_app.selected;
        if (pressed & PAD_LEFT) newsel = SVC_VK;
        if (pressed & PAD_RIGHT) newsel = SVC_YANDEX;
        if (stick_x > 55 && !stick_latch) { newsel = SVC_YANDEX; stick_latch = 1; }
        else if (stick_x < -55 && !stick_latch) { newsel = SVC_VK; stick_latch = 1; }
        else if (abs(stick_x) < 30) stick_latch = 0;
        if (newsel != g_app.selected) {
            g_app.selected = newsel;
            g_app.btn_flash_ms = (int)app_now_ms();
        }

        if (pressed & PAD_CROSS) {
            g_app.btn_flash_ms = (int)app_now_ms();
            ui_open_detail(g_app.selected);
        } else if (pressed & PAD_TRI) {
            g_app.btn_flash_ms = (int)app_now_ms();
            g_app.overlay = OVERLAY_HELP;
        } else if (pressed & PAD_CIRCLE) {
            g_app.btn_flash_ms = (int)app_now_ms();
            g_app.exit_requested = 1;
        } else if (pressed & PAD_SQUARE) {
            g_app.btn_flash_ms = (int)app_now_ms();
            app_net_request_probes();
            app_net_request_webman();
        }
        return;
    }

    /* detail screen */
    if (pressed & PAD_CROSS) {
        g_app.btn_flash_ms = (int)app_now_ms();
        ui_do_launch();
    } else if (pressed & PAD_CIRCLE) {
        g_app.btn_flash_ms = (int)app_now_ms();
        g_app.overlay = OVERLAY_NONE;
        ui_begin_screen(SCREEN_HOME);
    } else if (pressed & PAD_TRI) {
        g_app.btn_flash_ms = (int)app_now_ms();
        g_app.overlay = OVERLAY_HELP;
    } else if (pressed & PAD_SQUARE) {
        g_app.btn_flash_ms = (int)app_now_ms();
        app_net_request_probes();
        app_net_request_webman();
    } else if (pressed & PAD_START) {
        g_app.btn_flash_ms = (int)app_now_ms();
        ui_do_launch();
    }
}

void ui_draw(cairo_t *cr, int w, int h, uint64_t now_ms)
{
    double sx = (double)w / (double)UI_W;
    double sy = (double)h / (double)UI_H;

    cairo_save(cr);
    cairo_scale(cr, sx, sy);
    cairo_rectangle(cr, 0.0, 0.0, UI_W, UI_H);
    cairo_clip(cr);

    draw_background(cr, (double)now_ms);
    draw_topbar(cr, now_ms);

    if (g_app.screen == SCREEN_HOME) draw_home(cr, now_ms);
    else draw_detail(cr, now_ms);

    if (g_app.overlay == OVERLAY_HELP) draw_help_overlay(cr);
    else if (g_app.overlay == OVERLAY_LAUNCH_ERR) draw_launch_error_overlay(cr, now_ms);
    else if (g_app.overlay == OVERLAY_LAUNCH_OK) draw_launch_ok_overlay(cr, now_ms);

    /* transition fade */
    if (g_app.fade < 1000) {
        double a = 1.0 - (double)g_app.fade / 1000.0;
        if (a < 0.0) a = 0.0;
        if (a > 1.0) a = 1.0;
        col(cr, 0.020, 0.031, 0.070, a);
        cairo_paint(cr);
    }
    cairo_restore(cr);
}
