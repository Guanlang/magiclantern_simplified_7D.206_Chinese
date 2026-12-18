/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "preview.h"
#include "engine/grain.h"

/* Convert a pair of sRGB pixels using the DIGIC 4 signed chroma layout.
 * The two neighbours share chroma, but retain separate luma. */
static uint32_t pack(const uint8_t *p, unsigned x, unsigned y, int grain)
{
    int r = p[0] + p[3], g = p[1] + p[4], b = p[2] + p[5];
    unsigned y0 = (77 * p[0] + 150 * p[1] + 29 * p[2] + 128) >> 8;
    unsigned y1 = (77 * p[3] + 150 * p[4] + 29 * p[5] + 128) >> 8;
    if (grain)
    {
        y0 = fl_grain_luma(x, y, grain, y0);
        y1 = fl_grain_luma(x + 1, y, grain, y1);
    }
    int u = (-43 * r - 84 * g + 127 * b + 256) >> 9;
    int v = (127 * r - 106 * g - 21 * b + 256) >> 9;
    return (u & 255) | (y0 << 8) | ((v & 255) << 16) | (y1 << 24);
}

int fl_preview(const struct fl_frame *f, struct fl_screen *out,
               struct fl_table *table, int look, int strength,
               int (*cancelled)(void))
{
    if (!f || !out || !f->width || !f->height ||
        f->width > FL_WIDTH || f->height > FL_HEIGHT ||
        fl_build(table, look, strength, 0, fl_default_grain(look))) return 0;
    /* One preview sample represents an 8x8 area. Keep the LCD texture
     * subdued and leave the full recipe on the table for export. */
    int grain = (fl_camera_grain(table, f->iso) + 2) / 4;
    unsigned w = f->width, h = f->height;
    unsigned rotated = f->orientation == 6 || f->orientation == 8;
    unsigned sw = rotated ? h : w;
    unsigned sh = rotated ? w : h;
    unsigned dw = FL_WIDTH, dh = FL_HEIGHT;
    if (sw * dh < sh * dw) dw = (sw * dh / sh) & ~1u;
    else dh = sh * dw / sw;
    if (!dw || !dh) return 0;
    out->width = dw;
    out->height = dh;
    unsigned short map[FL_WIDTH];
    for (unsigned x = 0; x < dw; x++)
    {
        map[x] = (2 * x + 1) * sw / (2 * dw);
    }

    uint8_t row[FL_WIDTH * 3];
    for (unsigned y = 0; y < dh; y++)
    {
        if (cancelled && cancelled()) return 0;
        unsigned j = (2 * y + 1) * sh / (2 * dh);
        for (unsigned x = 0; x < dw; x++)
        {
            unsigned i = map[x];
            unsigned at;
            switch (f->orientation)
            {
                case 1: at = j * w + i; break;
                case 3: at = (h - 1 - j) * w + w - 1 - i; break;
                case 6: at = (h - 1 - i) * w + j; break;
                case 8: at = i * w + w - 1 - j; break;
                default: return 0;
            }
            row[x*3] = f->rgb[at*3];
            row[x*3+1] = f->rgb[at*3+1];
            row[x*3+2] = f->rgb[at*3+2];
        }
        if (strength) fl_color_rgb(table, row, dw);
        for (unsigned x = 0; x < dw; x += 2)
        {
            out->pairs[(y * dw + x) / 2] = pack(row + x * 3, x, y, grain);
        }
    }
    return 1;
}
