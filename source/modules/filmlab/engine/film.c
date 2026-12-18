/* SPDX-License-Identifier: GPL-2.0-or-later
 * Original FilmLab looks. No camera-specific code, heap or floating point.
 */
#include "film.h"

const char fl_prefix[FL_COUNT][3] =
{
    "CC", "CN", "VE", "AC", "V5", "G2", "JP", "RA", "AS", "P4"
};

struct recipe
{
    /* Equal-spaced points from black to white. */
    uint8_t curve[9];
    /* RGB deviations from luma, mixed at 100% = unity. */
    int16_t mix[3][3];
    int8_t shadow[3];
    int8_t light[3];
};

static const struct recipe recipes[FL_COUNT] =
{
    /* Muted greens, steel blue shadows, a soft white point. */
    { { 9, 30, 57, 93, 131, 167, 198, 226, 248 },
      { { 86,  0,  0 }, { 0, 72,  7 }, { 0,  4, 76 } },
      { -5, 1, 7 }, { 5, 2, -5 } },
    /* Cyan toe, amber shoulder, deeper reds and olive greens. */
    { { 10, 26, 48, 86, 133, 177, 211, 232, 247 },
      { { 98, 15, -5 }, { -5, 85,  4 }, { 0, -10, 84 } },
      { -12, 7, 6 }, { 12, 2, -13 } },
    /* More separation in foliage and skies, gentler on warm skin. */
    { { 1, 23, 52, 90, 130, 170, 205, 234, 254 },
      { { 114, 0, 0 }, { 0, 120, -2 }, { 0, -4, 123 } },
      { 0, 0, 2 }, { 2, 1, -2 } },
    /* Yellow-filter monochrome. */
    { { 3, 18, 49, 89, 134, 177, 211, 237, 253 },
      { { 0 } }, { 0 }, { 0 } },
    /* Velvia 50: deeper toe and strong blue/green separation. */
    { { 1, 16, 41, 82, 129, 176, 215, 240, 253 },
      { { 119, -4, 1 }, { -5, 126, -5 }, { 2, -8, 131 } },
      { 1, -3, 6 }, { 4, 1, -2 } },
    /* Gold 200: golden mids, amber shoulder, slightly cooler blacks. */
    { { 10, 32, 62, 101, 141, 177, 207, 232, 248 },
      { { 108, 5, -3 }, { 4, 96, -1 }, { -5, 6, 92 } },
      { 2, 1, 4 }, { 16, 7, -18 } },
    /* Japanese Air: high key, cyan shadows and pastel colours. */
    { { 18, 50, 86, 121, 157, 189, 216, 238, 253 },
      { { 82, -1, 3 }, { 2, 81, 2 }, { 2, 6, 79 } },
      { -10, 6, 12 }, { -2, 4, 5 } },
    /* Reala: a near-neutral white point with a defined toe. */
    { { 3, 25, 57, 94, 130, 166, 200, 229, 253 },
      { { 98, 2, 0 }, { 1, 99, -1 }, { -1, 2, 101 } },
      { -3, 1, 3 }, { 2, 1, 0 } },
    /* Astia: soft warm colours, preserve blues in open shade. */
    { { 6, 33, 68, 106, 142, 176, 206, 232, 251 },
      { { 93, -2, 0 }, { 3, 96, -2 }, { 5, -3, 110 } },
      { 3, 0, 4 }, { 6, 1, -1 } },
    /* Portra 400: peach highlights, restrained blues, lifted toe. */
    { { 15, 39, 69, 104, 140, 174, 202, 226, 245 },
      { { 94, 4, -1 }, { 4, 86, 2 }, { 3, 6, 81 } },
      { -5, 4, 2 }, { 13, 4, -9 } }
};

static uint8_t clip(int v)
{
    return (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v));
}

/* Approximate the two sRGB segments near the toe. The upper segment
 * scales (code + 14) by 2^(EV/2.4), the lower by 2^EV. Q12 gains. */
static uint8_t expose(int v, int ev)
{
    static const int upper[] =
    {
        2299, 2531, 2787, 3069, 3379, 3720, 4096,
        4510, 4966, 5468, 6020, 6628, 7298
    };
    static const int lower[] =
    {
        1024, 1290, 1625, 2048, 2580, 3251, 4096,
        5161, 6502, 8192, 10321, 13004, 16384
    };
    int a = ((v + 14) * upper[6 + ev] + 2048) / 4096 - 14;
    int b = (v * lower[6 + ev] + 2048) / 4096;
    return clip(ev > 0 ? (a < b ? a : b) : (a > b ? a : b));
}

static void make_node(uint8_t *out, int look, int r, int g, int b)
{
    const struct recipe *p = &recipes[look];
    int y = (54 * r + 183 * g + 19 * b + 128) / 256;
    if (look == FL_ACROS)
    {
        y = (83 * r + 156 * g + 17 * b + 128) / 256;
    }

    int i = y / 32;
    int f = y % 32;
    int tone = (p->curve[i] * (32 - f) + p->curve[i+1] * f + 16) / 32;
    int dark = (255 - y) * (255 - y) / 255;
    int light = y * y / 255;
    /* Keep deep blacks and specular reflections close to neutral. */
    if (y < 32)
    {
        dark = dark * (32 + 3 * y) / 128;
    }
    if (y > 223)
    {
        light = light * (32 + 3 * (255 - y)) / 128;
    }
    for (int c = 0; c < 3; c++)
    {
        const int16_t *m = p->mix[c];
        int chroma = m[0] * (r - y) + m[1] * (g - y) + m[2] * (b - y);
        int bias = p->shadow[c] * dark + p->light[c] * light;
        int value = tone + chroma / 100 + bias / 255;
        if ((look == FL_VELVIA || look == FL_VELVIA_50) && value > 238)
        {
            value = 238 + (value - 238) * 17 / (value - 221);
        }
        out[c] = clip(value);
    }
}

int fl_build(struct fl_table *t, int look, int strength, int ev, int grain)
{
    if (!t || (unsigned)look >= FL_COUNT || (unsigned)strength > 100 ||
        ev < -6 || ev > 6 || (unsigned)grain > 100)
    {
        return -1;
    }
    t->strength = strength;
    t->grain = grain;
    for (int i = 0; i < 256; i++)
    {
        t->exposure[i] = expose(i, ev);
    }
    for (int i = 0; i < 17 * 17 * 17; i++)
    {
        int r = ((i / 289) * 255 + 8) / 16;
        int g = ((i / 17 % 17) * 255 + 8) / 16;
        int b = ((i % 17) * 255 + 8) / 16;
        make_node(t->cube[i], look, r, g, b);
    }
    return 0;
}

/* Select one of the six tetrahedra in a cell. Sorting the fractions
 * also gives the two intermediate vertices on its diagonal path. */
static void sort_pair(int *a, int *b, int *da, int *db)
{
    if (*a < *b)
    {
        int tmp = *a;
        *a = *b;
        *b = tmp;
        tmp = *da;
        *da = *db;
        *db = tmp;
    }
}

static int cell(int *v)
{
    /* Exact for all 256 codes, with 255 in the last cell at weight 255. */
    int i = *v >> 4;
    *v = (*v & 15) * 16 + i;
    return i;
}

static int noise(unsigned x, unsigned y, int amount, int luma)
{
    uint32_t s = x * 0x9e3779b9u + y * 0x85ebca6bu + 0x31415927u;
    s = (s ^ (s >> 16)) * 0x7feb352du;
    s ^= s >> 15;
    int n = (int)(s & 255) - (int)((s >> 8) & 255);
    return n * amount * luma * (255 - luma) / (128 * 100 * 1024);
}

static inline void interpolate(const struct fl_table *t, int r, int g, int b,
                               uint8_t *dst)
{
    int base = cell(&r) * 289 + cell(&g) * 17 + cell(&b);
    int dr = 289, dg = 17, db = 1;
    sort_pair(&r, &g, &dr, &dg);
    sort_pair(&g, &b, &dg, &db);
    sort_pair(&r, &g, &dr, &dg);
    const uint8_t (*v)[3] = t->cube + base;
    for (int c = 0; c < 3; c++)
    {
        unsigned mix = v[0][c] * (255 - r) + v[dr][c] * (r - g) +
                       v[dr + dg][c] * (g - b) + v[307][c] * b;
        /* Round to nearest /255 exactly, without a software divide. */
        mix += 128;
        dst[c] = (uint8_t)((mix + (mix >> 8)) >> 8);
    }
}

void fl_row(const struct fl_table *t, const uint8_t *src, uint8_t *dst,
            unsigned x, unsigned y, unsigned count, int bgr)
{
    /* The camera always uses the complete preset with zero grain. */
    if (!bgr && t->strength == 100 && !t->grain)
    {
        for (unsigned j = 0; j < count; j++, src += 3, dst += 3)
        {
            interpolate(t, t->exposure[src[0]], t->exposure[src[1]],
                        t->exposure[src[2]], dst);
        }
        return;
    }
    for (unsigned j = 0; j < count; j++, src += 3, dst += 3)
    {
        int r = t->exposure[src[2 * bgr]];
        int g = t->exposure[src[1]];
        int b = t->exposure[src[2 - 2 * bgr]];
        int rgb[3] = { r, g, b };
        uint8_t mapped[3];
        interpolate(t, r, g, b, mapped);
        int luma = (rgb[0] + 2 * rgb[1] + rgb[2]) / 4;
        int n = t->grain ? noise(x + j, y, t->grain, luma) : 0;
        for (int c = 0; c < 3; c++)
        {
            int film = mapped[c] + n;
            int value = rgb[c] * (100 - t->strength) + film * t->strength;
            dst[bgr ? 2 - c : c] = clip((value + 50) / 100);
        }
    }
}
