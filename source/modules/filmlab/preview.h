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
    unsigned width, height, orientation, iso;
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

/* Bounded subset of the 7D's little-endian TIFF fields. Rationals remain
 * encoded as two little-endian uint32 values. No original offsets survive. */
struct fl_metadata
{
    char make[24], model[48], date[20], lens[72];
    uint8_t exposure[8], aperture[8], focal[8];
    unsigned iso;
};

/* One JPEG minimum coded unit. Components are Y blocks, Cb, Cr.
 * Coefficients are dequantized, in JPEG zigzag order. */
struct fl_mcu
{
    unsigned width, height, orientation, across, down, x, y;
    struct fl_metadata meta;
    int16_t blocks[6][64];
};

typedef int (*fl_consumer)(void *ctx, const struct fl_mcu *mcu);
int fl_decode_mcus(struct fl_input *in, void *workspace,
                   fl_consumer consume, void *ctx);

/* The encoder shares neither the LCD preview nor its reduced resolution. */
struct fl_output
{
    void *context;
    int (*write)(void *ctx, const uint8_t *buffer, unsigned size);
    int (*progress)(void *ctx, unsigned percent);
    uint8_t *buffer;  /* FL_CHUNK bytes */
};

unsigned fl_encoder_size(void);
int fl_export(struct fl_input *in, void *decoder, void *encoder,
              const struct fl_table *table, struct fl_output *out);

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
