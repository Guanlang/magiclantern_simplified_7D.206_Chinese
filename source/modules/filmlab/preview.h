/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef FL_PREVIEW_H
#define FL_PREVIEW_H

#include <stdint.h>
#include "engine/film.h"

#define FL_WIDTH 648
#define FL_HEIGHT 432
#define FL_CHUNK 16384

/* Only the DC coefficient of each 8x8 block is needed for the LCD. */
struct fl_frame
{
    unsigned width, height, orientation;
    uint8_t rgb[FL_WIDTH * FL_HEIGHT * 3];
};

/* read() must fill a DMA-safe buffer exactly or return zero to abort. */
struct fl_input
{
    void *context;
    int (*read)(void *context, uint8_t *buffer, unsigned size);
    unsigned size;
    uint8_t *buffer;
};

unsigned fl_workspace_size(void);
int fl_decode(struct fl_input *in, void *workspace, struct fl_frame *frame);

/* Display pixels are pairs of UYVY, with signed chroma on DIGIC 4. */
struct fl_screen
{
    unsigned width, height;
    uint32_t pairs[FL_WIDTH * FL_HEIGHT / 2];
};

int fl_preview(const struct fl_frame *frame, struct fl_screen *screen,
               struct fl_table *table, int look, int strength,
               int (*cancelled)(void));

#endif
