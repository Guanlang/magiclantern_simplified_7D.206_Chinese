/* SPDX-License-Identifier: GPL-2.0-or-later
 * FilmLab baseline JPEG export. Only one MCU of spatial data is live.
 * The JPEG sampling factors are preserved. No thumbnail is copied.
 */
#include "preview.h"
#include "engine/grain.h"
#include <string.h>

static const uint8_t zig[64] =
{
     0, 1, 8,16, 9, 2, 3,10,17,24,32,25,18,11, 4, 5,
    12,19,26,33,40,48,41,34,27,20,13, 6, 7,14,21,28,
    35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,
    58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63
};

/* JPEG Annex K sample tables. Scale the quantizers to quality 94. */
static const uint8_t quant[2][64] =
{
    {
        16,11,10,16,24,40,51,61,12,12,14,19,26,58,60,55,
        14,13,16,24,40,57,69,56,14,17,22,29,51,87,80,62,
        18,22,37,58,68,109,103,77,24,35,55,64,81,104,113,92,
        49,64,78,87,103,121,120,101,72,92,95,98,112,100,103,99
    },
    {
        17,18,24,47,99,99,99,99,18,21,26,66,99,99,99,99,
        24,26,56,99,99,99,99,99,47,66,99,99,99,99,99,99,
        99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,
        99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99
    }
};

static const uint8_t huffman[] =
{
    0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
    0x07, 0x08, 0x09, 0x0a, 0x0b, 0x01, 0x00, 0x03, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x10, 0x00,
    0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03, 0x05, 0x05, 0x04, 0x04, 0x00,
    0x00, 0x01, 0x7d, 0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21,
    0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81,
    0x91, 0xa1, 0x08, 0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0, 0x24,
    0x33, 0x62, 0x72, 0x82, 0x09, 0x0a, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x25,
    0x26, 0x27, 0x28, 0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a,
    0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56,
    0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a,
    0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x83, 0x84, 0x85, 0x86,
    0x87, 0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99,
    0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3,
    0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6,
    0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9,
    0xda, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf1,
    0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0xfa, 0x11, 0x00, 0x02,
    0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01,
    0x02, 0x77, 0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06,
    0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14,
    0x42, 0x91, 0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33, 0x52, 0xf0, 0x15, 0x62,
    0x72, 0xd1, 0x0a, 0x16, 0x24, 0x34, 0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19,
    0x1a, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a,
    0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56,
    0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a,
    0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x82, 0x83, 0x84, 0x85,
    0x86, 0x87, 0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98,
    0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2,
    0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5,
    0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8,
    0xd9, 0xda, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf2,
    0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0xfa,
};

struct code
{
    uint16_t value;
    uint8_t len;
};

struct encoder
{
    struct fl_output *out;
    const struct fl_table *film;
    unsigned used, bits, pending;
    int error, pred[3], grain;
    struct code dc[2][12], ac[2][256];
    unsigned reciprocal[2][64];
    int samples[6][64], tmp[64], dct[64];
    uint8_t rgb[4 * 64 * 3];
};

unsigned fl_encoder_size(void)
{
    return sizeof(struct encoder);
}

/* Orthonormal 8-point transform in Q12. Pair mirrored samples to reuse
 * the even and odd contributions. Intermediate pass keeps 3 extra bits.
 * Input coefficients are bounded by the decoder to [-2048,2047]. */
static void inverse(const int *p, int *q, int shift)
{
    int round = 1 << (shift - 1);
    if (!(p[1] | p[2] | p[3] | p[4] | p[5] | p[6] | p[7]))
    {
        int a = (1448 * p[0] + round) >> shift;
        for (int i = 0; i < 8; i++) q[8*i] = a;
        return;
    }
    int a = 1448 * (p[0] + p[4]) + round;
    int b = 1448 * (p[0] - p[4]) + round;
    int c = 1892 * p[2] + 784 * p[6];
    int d = 784 * p[2] - 1892 * p[6];
    int u = 2009*p[1] + 1703*p[3] + 1138*p[5] + 400*p[7];
    int v = 1703*p[1] - 400*p[3] - 2009*p[5] - 1138*p[7];
    int w = 1138*p[1] - 2009*p[3] + 400*p[5] + 1703*p[7];
    int z = 400*p[1] - 1138*p[3] + 1703*p[5] - 2009*p[7];
    q[0]  = (a + c + u) >> shift;
    q[56] = (a + c - u) >> shift;
    q[8]  = (b + d + v) >> shift;
    q[48] = (b + d - v) >> shift;
    q[16] = (b - d + w) >> shift;
    q[40] = (b - d - w) >> shift;
    q[24] = (a - c + z) >> shift;
    q[32] = (a - c - z) >> shift;
}

static void forward(const int *p, int *q, int shift)
{
    int a = p[0] + p[7], b = p[1] + p[6];
    int c = p[2] + p[5], d = p[3] + p[4];
    int u = p[0] - p[7], v = p[1] - p[6];
    int w = p[2] - p[5], z = p[3] - p[4];
    int r = 1 << (shift - 1);
    q[0] = (1448*(a+b+c+d) + r) >> shift;
    q[32] = (1448*(a-b-c+d) + r) >> shift;
    q[16] = (1892*(a-d) + 784*(b-c) + r) >> shift;
    q[48] = (784*(a-d) - 1892*(b-c) + r) >> shift;
    q[8] = (2009*u + 1703*v + 1138*w + 400*z + r) >> shift;
    q[24] = (1703*u - 400*v - 2009*w - 1138*z + r) >> shift;
    q[40] = (1138*u - 2009*v + 400*w + 1703*z + r) >> shift;
    q[56] = (400*u - 1138*v + 1703*w - 2009*z + r) >> shift;
}

static uint8_t clip(int v)
{
    return v < 0 ? 0 : v > 255 ? 255 : v;
}

static void develop(struct encoder *e, const struct fl_mcu *m)
{
    unsigned n = m->across * m->down;
    for (unsigned k = 0; k < n + 2; k++)
    {
        for (int i = 0; i < 64; i++) e->dct[zig[i]] = m->blocks[k][i];
        for (int i = 0; i < 8; i++)
            inverse(e->dct + 8*i, e->tmp + i, 9);
        for (int i = 0; i < 8; i++)
            inverse(e->tmp + 8*i, e->samples[k] + i, 15);
    }

    /* Keep pixels sharing chroma adjacent, including across Y blocks.
     * Each group emits one averaged Cb/Cr pair after applying the LUT. */
    int *u = e->samples[n], *v = e->samples[n+1];
    unsigned sx = m->across == 2, sy = m->down == 2;
    unsigned shift = sx + sy;
    uint8_t *rgb = e->rgb;
    for (unsigned i = 0; i < 64; i++)
    {
        int cb = clip(u[i] + 128) - 128;
        int cr = clip(v[i] + 128) - 128;
        int r = (359 * cr + 128) >> 8;
        int g = (88 * cb + 183 * cr + 128) >> 8;
        int b = (454 * cb + 128) >> 8;
        unsigned x = (i & 7) << sx, y = (i >> 3) << sy;
        unsigned k = (y >> 3) * m->across + (x >> 3);
        unsigned j = (y & 7) * 8 + (x & 7);
        for (unsigned t = 0; t < n; t++)
        {
            unsigned off = (t & sx) + ((t >> sx) << 3);
            int luma = clip(128 + e->samples[k][j + off]);
            *rgb++ = clip(luma + r);
            *rgb++ = clip(luma - g);
            *rgb++ = clip(luma + b);
        }
    }
    fl_color_rgb(e->film, e->rgb, 64*n);
    rgb = e->rgb;
    for (unsigned i = 0; i < 64; i++)
    {
        unsigned x = (i & 7) << sx, y = (i >> 3) << sy;
        unsigned k = (y >> 3) * m->across + (x >> 3);
        unsigned j = (y & 7) * 8 + (x & 7);
        int cb = 128 << shift, cr = 128 << shift;
        for (unsigned t = 0; t < n; t++)
        {
            int r = *rgb++, g = *rgb++, b = *rgb++;
            unsigned off = (t & sx) + ((t >> sx) << 3);
            int luma = (77*r + 150*g + 29*b + 128) >> 8;
            /* RGB is grouped by shared chroma, not in scanline order. */
            if (e->grain)
                luma = fl_grain_luma(m->x + x + (t & sx),
                                     m->y + y + (t >> sx), e->grain, luma);
            e->samples[k][j + off] = luma - 128;
            cb += 128*b - 43*r - 85*g;
            cr += 128*r - 107*g - 21*b;
        }
        u[i] = clip(128 + (cb >> (8 + shift))) - 128;
        v[i] = clip(128 + (cr >> (8 + shift))) - 128;
    }
}

static void flush(struct encoder *e)
{
    struct fl_output *out = e->out;
    if (!e->error && e->used &&
        !out->write(out->context, out->buffer, e->used)) e->error = 1;
    e->used = 0;
}

static void byte_out(struct encoder *e, unsigned v)
{
    e->out->buffer[e->used++] = v;
    if (e->used == FL_CHUNK) flush(e);
}

static void word_out(struct encoder *e, unsigned v)
{
    byte_out(e, v >> 8);
    byte_out(e, v);
}

static void store32(uint8_t *p, unsigned v)
{
    p[0] = v;
    p[1] = v >> 8;
    p[2] = v >> 16;
    p[3] = v >> 24;
}

/* IFD0 has room for 5 entries, the Exif IFD for 7. Each directory is
 * zero-initialized, including the next-IFD pointer. Data starts at 168. */
struct fl_tiff
{
    uint8_t bytes[448];
    unsigned end;
};

static void entry(struct fl_tiff *t, unsigned ifd, unsigned tag,
                  unsigned type, unsigned value, const void *data)
{
    unsigned count = 1;
    if (data)
    {
        if (type == 2) count = strlen(data) + 1;
        unsigned len = type == 2 ? count : 8;
        if ((type == 2 && len <= 1) || len > sizeof(t->bytes) - t->end)
            return;
        if (len <= 4)
        {
            uint8_t tmp[4] = {0};
            memcpy(tmp, data, len);
            value = tmp[0] | tmp[1] << 8 | tmp[2] << 16 |
                    (unsigned)tmp[3] << 24;
        }
        else
        {
            value = t->end;
            memcpy(t->bytes + value, data, len);
            t->end += (len + 1) & ~1u;
        }
    }
    uint8_t *base = t->bytes + ifd;
    if (*base >= (ifd == 8 ? 5 : 7)) return;
    uint8_t *p = base + 2 + (*base)++ * 12;
    store32(p, tag | type << 16);
    store32(p + 4, count);
    store32(p + 8, value);
}

static void write_exif(struct encoder *e, const struct fl_mcu *m)
{
    const struct fl_metadata *a = &m->meta;
    static const uint8_t zero[4] = {0};
    struct fl_tiff t = { { 'I','I',42,0,8,0,0,0 }, 168 };
    const unsigned sub = 76;
    entry(&t, 8, 0x10f, 2, 0, a->make);
    entry(&t, 8, 0x110, 2, 0, a->model);
    entry(&t, 8, 0x112, 3, m->orientation, NULL);
    entry(&t, 8, 0x132, 2, 0, a->date);
    entry(&t, 8, 0x8769, 4, sub, NULL);
    if (memcmp(a->exposure + 4, zero, 4))
        entry(&t, sub, 0x829a, 5, 0, a->exposure);
    if (memcmp(a->aperture + 4, zero, 4))
        entry(&t, sub, 0x829d, 5, 0, a->aperture);
    if (a->iso) entry(&t, sub, 0x8827, 3, a->iso, NULL);
    entry(&t, sub, 0x9003, 2, 0, a->date);
    if (memcmp(a->focal + 4, zero, 4))
        entry(&t, sub, 0x920a, 5, 0, a->focal);
    entry(&t, sub, 0xa434, 2, 0, a->lens);
    word_out(e, 0xffe1);
    word_out(e, 8 + t.end);
    const char id[] = "Exif\0";
    for (unsigned i = 0; i < sizeof(id); i++) byte_out(e, id[i]);
    for (unsigned i = 0; i < t.end; i++) byte_out(e, t.bytes[i]);
}

static void headers(struct encoder *e, const struct fl_mcu *m)
{
    e->grain = fl_camera_grain(e->film, m->meta.iso);
    word_out(e, 0xffd8);
    write_exif(e, m);
    word_out(e, 0xffdb);
    word_out(e, 132);
    for (int c = 0; c < 2; c++)
    {
        byte_out(e, c);
        for (int k = 0; k < 64; k++)
        {
            unsigned q = (12 * quant[c][zig[k]] + 50) / 100;
            e->reciprocal[c][k] = (262144 + q - 1) / q;
            byte_out(e, q);
        }
    }
    word_out(e, 0xffc0);
    word_out(e, 17);
    byte_out(e, 8);
    word_out(e, m->height);
    word_out(e, m->width);
    byte_out(e, 3);
    byte_out(e, 1);
    byte_out(e, m->across * 16 + m->down);
    byte_out(e, 0);
    for (int c = 2; c <= 3; c++)
    {
        byte_out(e, c);
        word_out(e, 0x1101);
    }
    word_out(e, 0xffc4);
    word_out(e, 2 + sizeof(huffman));
    for (unsigned i = 0; i < sizeof(huffman); i++) byte_out(e, huffman[i]);
    for (unsigned pos = 0; pos < sizeof(huffman);)
    {
        unsigned id = huffman[pos++], base = pos;
        struct code *tab = id < 2 ? e->dc[id] : e->ac[id & 1];
        pos += 16;
        unsigned code = 0;
        for (unsigned j = 0; j < 16; j++)
        {
            for (unsigned i = 0; i < huffman[base+j]; i++)
            {
                struct code *h = tab + huffman[pos++];
                h->len = j + 1;
                h->value = code++;
            }
            code <<= 1;
        }
    }
    word_out(e, 0xffda);
    word_out(e, 12);
    byte_out(e, 3);
    word_out(e, 0x0100);
    word_out(e, 0x0211);
    word_out(e, 0x0311);
    word_out(e, 63);
    byte_out(e, 0);
}

static void emit(struct encoder *e, unsigned bits, unsigned len)
{
    e->bits = (e->bits << len) | bits;
    e->pending += len;
    while (e->pending >= 8)
    {
        e->pending -= 8;
        unsigned b = (e->bits >> e->pending) & 255;
        byte_out(e, b);
        if (b == 255) byte_out(e, 0);
    }
}

static void value(struct encoder *e, const struct code *tab,
                  unsigned run, int v)
{
    unsigned a = v < 0 ? -v : v;
    unsigned n = 0;
    while (a)
    {
        n++;
        a >>= 1;
    }
    struct code h = tab[run * 16 + n];
    emit(e, h.value, h.len);
    if (n) emit(e, (v < 0 ? v - 1 : v) & ((1u << n) - 1), n);
}

static void encode(struct encoder *e, int *block, unsigned channel)
{
    unsigned c = channel != 0;
    for (int i = 0; i < 8; i++) forward(block + 8*i, e->tmp + i, 9);
    for (int i = 0; i < 8; i++) forward(e->tmp + 8*i, e->dct + i, 15);
    unsigned run = 0;
    for (int i = 0; i < 64; i++)
    {
        int v = e->dct[zig[i]];
        unsigned a = v < 0 ? -v : v;
        a = (a * e->reciprocal[c][i] + 131072) >> 18;
        if (a > 1023) a = 1023;
        v = v < 0 ? -(int)a : (int)a;
        if (!i)
        {
            value(e, e->dc[c], 0, v - e->pred[channel]);
            e->pred[channel] = v;
        }
        else if (!v) run++;
        else
        {
            while (run >= 16)
            {
                value(e, e->ac[c], 15, 0);
                run -= 16;
            }
            value(e, e->ac[c], run, v);
            run = 0;
        }
    }
    if (run) value(e, e->ac[c], 0, 0);
}

static int consume(void *ctx, const struct fl_mcu *m)
{
    struct encoder *e = ctx;
    if (!m->x)
    {
        struct fl_output *o = e->out;
        if (o->progress && !o->progress(o->context, m->y * 100 / m->height))
            return 0;
        if (!m->y) headers(e, m);
    }
    develop(e, m);
    unsigned n = m->across * m->down;
    for (unsigned k = 0; k < n; k++) encode(e, e->samples[k], 0);
    encode(e, e->samples[n], 1);
    encode(e, e->samples[n+1], 2);
    return !e->error;
}

int fl_export(struct fl_input *in, void *decoder, void *encoder,
              const struct fl_table *table, struct fl_output *out)
{
    if (!encoder || !table || (unsigned)table->grain > 100 ||
        (unsigned)table->strength > 100 || !out || !out->buffer ||
        !out->write) return 0;
    struct encoder *e = encoder;
    memset(e, 0, sizeof(*e));
    e->out = out;
    e->film = table;
    if (!fl_decode_mcus(in, decoder, consume, e)) return 0;
    if (e->pending)
    {
        unsigned pad = 8 - e->pending;
        emit(e, (1u << pad) - 1, pad);
    }
    word_out(e, 0xffd9);
    flush(e);
    return !e->error;
}
