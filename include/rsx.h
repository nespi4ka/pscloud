#ifndef PSCLOUD_RSX_H
#define PSCLOUD_RSX_H

#include <ppu-types.h>

typedef struct {
    int width;
    int height;
    unsigned int offset;
    unsigned int *ptr;
    int id;
} RsxBuffer;

typedef struct {
    void *host_addr;
    void *context;
    RsxBuffer buf[2];
    int current;
    int ready;
} RsxState;

int  rsx_init(RsxState *st);
void rsx_shutdown(RsxState *st);
void rsx_begin_frame(RsxState *st);
void rsx_present(RsxState *st);

#endif
