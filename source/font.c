/* Font loading for PS Cloud.
 *
 * Five static instances of Golos Text (OFL) are embedded in the binary on
 * PS3 with bin2s.  The PC preview build reads the same files from data/.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include <cairo/cairo-ft.h>

#include "font.h"

#ifdef PSCLOUD_PREVIEW
#define FONT_DATA_DIR "data/"
#else
extern const unsigned char font_400_ttf[];
extern const unsigned char font_400_ttf_end[];
extern const unsigned char font_500_ttf[];
extern const unsigned char font_500_ttf_end[];
extern const unsigned char font_600_ttf[];
extern const unsigned char font_600_ttf_end[];
extern const unsigned char font_700_ttf[];
extern const unsigned char font_700_ttf_end[];
extern const unsigned char font_800_ttf[];
extern const unsigned char font_800_ttf_end[];
#endif

#define FONT_COUNT 5

static FT_Library g_ft;
static FT_Face g_faces[FONT_COUNT];
static cairo_font_face_t *g_cfaces[FONT_COUNT];
#ifdef PSCLOUD_PREVIEW
static unsigned char *g_blobs[FONT_COUNT];
#endif

#ifndef PSCLOUD_PREVIEW
static const unsigned char *const k_beg[FONT_COUNT] = {
    font_400_ttf, font_500_ttf, font_600_ttf, font_700_ttf, font_800_ttf
};
static const unsigned char *const k_end[FONT_COUNT] = {
    font_400_ttf_end, font_500_ttf_end, font_600_ttf_end, font_700_ttf_end, font_800_ttf_end
};
#else
static const char *const k_files[FONT_COUNT] = {
    "font_400.ttf", "font_500.ttf", "font_600.ttf", "font_700.ttf", "font_800.ttf"
};
#endif

int font_init(void)
{
    int i;
    if (FT_Init_FreeType(&g_ft) != 0) {
        fprintf(stderr, "[font] FT_Init_FreeType failed\n");
        return -1;
    }
    for (i = 0; i < FONT_COUNT; i++) {
#ifdef PSCLOUD_PREVIEW
        char path[512];
        FILE *f;
        long sz;
        snprintf(path, sizeof(path), "%s%s", FONT_DATA_DIR, k_files[i]);
        f = fopen(path, "rb");
        if (!f) {
            fprintf(stderr, "[font] cannot open %s\n", path);
            return -1;
        }
        fseek(f, 0, SEEK_END);
        sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        g_blobs[i] = (unsigned char *)malloc((size_t)sz);
        if (!g_blobs[i] || fread(g_blobs[i], 1, (size_t)sz, f) != (size_t)sz) {
            fclose(f);
            return -1;
        }
        fclose(f);
        if (FT_New_Memory_Face(g_ft, g_blobs[i], sz, 0, &g_faces[i]) != 0) {
            fprintf(stderr, "[font] FT_New_Memory_Face failed for %s\n", path);
            return -1;
        }
#else
        FT_Error err = FT_New_Memory_Face(g_ft, k_beg[i], (FT_Long)(k_end[i] - k_beg[i]), 0, &g_faces[i]);
        if (err != 0) {
            fprintf(stderr, "[font] FT_New_Memory_Face(%d) failed: %d\n", i, (int)err);
            return -1;
        }
#endif
        /* The point size is overridden by cairo_set_font_size; a large
         * nominal size keeps FreeType's auto-hinter from rounding advances
         * to whole pixels before cairo scales them. */
        FT_Set_Pixel_Sizes(g_faces[i], 0, 256);
        g_cfaces[i] = cairo_ft_font_face_create_for_ft_face(g_faces[i], 0);
        if (cairo_font_face_status(g_cfaces[i]) != CAIRO_STATUS_SUCCESS) {
            fprintf(stderr, "[font] cairo_ft_font_face_create failed for %d\n", i);
            return -1;
        }
    }
    return 0;
}

void font_shutdown(void)
{
    int i;
    for (i = 0; i < FONT_COUNT; i++) {
        if (g_cfaces[i]) {
            cairo_font_face_destroy(g_cfaces[i]);
            g_cfaces[i] = NULL;
        }
        if (g_faces[i]) {
            FT_Done_Face(g_faces[i]);
            g_faces[i] = NULL;
        }
#ifdef PSCLOUD_PREVIEW
        free(g_blobs[i]);
        g_blobs[i] = NULL;
#endif
    }
    if (g_ft) {
        FT_Done_FreeType(g_ft);
        g_ft = NULL;
    }
}

static int weight_index(FontWeight w)
{
    int i = (int)w;
    if (i < 0) i = 0;
    if (i >= FONT_COUNT) i = FONT_COUNT - 1;
    return i;
}

void font_apply(cairo_t *cr, FontWeight w, double px)
{
    cairo_set_font_face(cr, g_cfaces[weight_index(w)]);
    cairo_set_font_size(cr, px);
}

double text_width(cairo_t *cr, FontWeight w, double px, const char *text)
{
    cairo_text_extents_t ext;
    if (!text || !*text) return 0.0;
    font_apply(cr, w, px);
    cairo_text_extents(cr, text, &ext);
    return ext.x_advance;
}
