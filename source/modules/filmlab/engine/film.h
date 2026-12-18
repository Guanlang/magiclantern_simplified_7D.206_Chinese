/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef FILMLAB_FILM_H
#define FILMLAB_FILM_H

#include <stdint.h>

enum fl_look
{
    FL_CHROME,
    FL_NEGATIVE,
    FL_VELVIA,
    FL_ACROS,
    FL_COUNT
};

/* Caller-owned state, shared by all strips of a single render. */
struct fl_table
{
    uint8_t cube[17 * 17 * 17][3];
    uint8_t exposure[256];
    int strength;
    int grain;
};

/* strength and grain 0..100, exposure -6..6 in thirds of a stop. */
int fl_build(struct fl_table *table, int look, int strength,
             int thirds, int grain);

/* Interleaved sRGB8. bgr = 0 for RGB, 1 for Windows BGR. In-place is OK.
 * Pass absolute image coordinates so grain is independent of tiling. */
void fl_row(const struct fl_table *table, const uint8_t *src, uint8_t *dst,
            unsigned x, unsigned y, unsigned count, int bgr);

#endif
