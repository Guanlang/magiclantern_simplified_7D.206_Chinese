/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef FILMLAB_GRAIN_H
#define FILMLAB_GRAIN_H

#include "film.h"

/* Low-ISO starting points on the desktop engine's 0..100 scale. */
static inline int fl_default_grain(int look)
{
    static const uint8_t amounts[FL_COUNT] =
    {
        [FL_CHROME] = 14,
        [FL_NEGATIVE] = 22,
        [FL_VELVIA] = 9,
        [FL_ACROS] = 27,
        [FL_VELVIA_50] = 6,
        [FL_GOLD_200] = 21,
        [FL_JAPANESE] = 9,
        [FL_REALA] = 8,
        [FL_ASTIA] = 10,
        [FL_PORTRA_400] = 16
    };
    return (unsigned)look < FL_COUNT ? amounts[look] : 0;
}

/* Use the capture ISO, independent of the film name. Leave naturally
 * noisy images alone. Missing EXIF uses the low-ISO recipe. */
static inline int fl_iso_grain(int amount, unsigned iso)
{
    if (iso >= 3200) return 0;
    if (iso >= 1600) return (amount + 2) / 4;
    if (iso >= 800) return (amount + 1) / 2;
    if (iso >= 400) return (amount * 3 + 2) / 4;
    return amount;
}

static inline int fl_camera_grain(const struct fl_table *t, unsigned iso)
{
    int amount = (t->grain * t->strength + 50) / 100;
    return fl_iso_grain(amount, iso);
}

/* Deterministic triangular noise, strongest in the midtones. Use image
 * coordinates so JPEG tile size and chroma subsampling cannot repeat it. */
static inline int fl_noise(unsigned x, unsigned y, int amount, int luma)
{
    uint32_t s = x * 0x9e3779b9u + y * 0x85ebca6bu + 0x31415927u;
    s = (s ^ (s >> 16)) * 0x7feb352du;
    s ^= s >> 15;
    int n = (int)(s & 255) - (int)((s >> 8) & 255);
    return n * amount * luma * (255 - luma) / (128 * 100 * 1024);
}

static inline int fl_grain_luma(unsigned x, unsigned y, int amount, int luma)
{
    /* At amount <= 100 the largest delta is less than half the distance
     * to the nearer endpoint (255 * 255 < 128 * 1024 / 2). */
    return luma + fl_noise(x, y, amount, luma);
}

#endif
