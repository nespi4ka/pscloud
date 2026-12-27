#ifndef PSCLOUD_FONT_H
#define PSCLOUD_FONT_H

#include <cairo/cairo.h>

typedef enum {
    FW_REG = 0,
    FW_MED = 1,
    FW_SEMI = 2,
    FW_BOLD = 3,
    FW_BLACK = 4
} FontWeight;

int font_init(void);
void font_shutdown(void);
void font_apply(cairo_t *cr, FontWeight w, double px);
double text_width(cairo_t *cr, FontWeight w, double px, const char *text);

#endif
