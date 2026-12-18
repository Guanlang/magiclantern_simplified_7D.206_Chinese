/* SPDX-License-Identifier: GPL-2.0-or-later
 * EOS 7D baseline JPEG reader. Canon CR2 IFD0 points to an independent
 * JPEG, not the lossless raw strip. Never seek outside the selected strip.
 * Huffman fast path follows the approach used by silent/lj92-preview.h.
 */
#include "preview.h"
#include <string.h>

struct huffman
{
    uint16_t fast[256];
    uint8_t symbols[256];
    int first[16], count[16], start[16];
    int valid;
};

struct stream
{
    struct fl_input *in;
    unsigned pos, end, remaining, bits;
    int available, marker;
    struct huffman tables[4];
    uint8_t quant[4][64];
    int qt[3], dc[3], ac[3], pred[3];
    unsigned across, down, interval;
    struct fl_mcu mcu;
};

unsigned fl_workspace_size(void)
{
    return sizeof(struct stream);
}

static int refill(struct stream *s)
{
    unsigned n = s->remaining < FL_CHUNK ? s->remaining : FL_CHUNK;
    if (!n || !s->in->read(s->in->context, s->in->buffer, n))
    {
        s->remaining = 0;
        return 0;
    }
    s->pos = 0;
    s->end = n;
    s->remaining -= n;
    return 1;
}

static int byte_in(struct stream *s)
{
    if (s->pos == s->end && !refill(s)) return -1;
    return s->in->buffer[s->pos++];
}

static int word_in(struct stream *s)
{
    int a = byte_in(s);
    int b = byte_in(s);
    return a < 0 || b < 0 ? -1 : a * 256 + b;
}

static int skip(struct stream *s, unsigned n)
{
    while (n > s->end - s->pos)
    {
        n -= s->end - s->pos;
        if (!refill(s)) return 0;
    }
    s->pos += n;
    return 1;
}

static unsigned le16(const uint8_t *p)
{
    return p[0] + (p[1] << 8);
}

static unsigned le32(const uint8_t *p)
{
    return le16(p) | (le16(p + 2) << 16);
}

/* Only accept camera ASCII, with a terminator inside the declared size. */
static void text_field(char *out, unsigned capacity, const uint8_t *p,
                       unsigned len, unsigned off, unsigned size)
{
    if (size < 2 || size > capacity || off > len || size > len - off)
        return;
    unsigned i = 0;
    for (; i < size && p[off+i]; i++)
        if (p[off+i] < 32 || p[off+i] > 126) return;
    if (i && i < size) memcpy(out, p + off, i + 1);
}

/* Read the Exif IFD only if its complete entry table is in the first
 * chunk. The CR2 lens string may follow the large MakerNote, before
 * the preview. In that case copy it while skipping to the JPEG. */
static void metadata(const uint8_t *p, unsigned len, unsigned off,
                     struct fl_metadata *meta, unsigned *lens,
                     unsigned *lens_len)
{
    if (off < 8 || off > len - 2) return;
    unsigned count = le16(p + off);
    off += 2;
    if (count > (len - off) / 12) return;
    for (unsigned i = 0; i < count; i++, off += 12)
    {
        const uint8_t *entry = p + off;
        unsigned tag = le16(entry), type = le16(entry + 2);
        unsigned n = le32(entry + 4), v = le32(entry + 8);
        if (type == 5 && n == 1 && v <= len - 8 && le32(p + v + 4))
        {
            if (tag == 0x829a) memcpy(meta->exposure, p + v, 8);
            if (tag == 0x829d) memcpy(meta->aperture, p + v, 8);
            if (tag == 0x920a) memcpy(meta->focal, p + v, 8);
        }
        if (tag == 0x8827 && type == 3 && n == 1)
            meta->iso = le16(entry + 8);
        if (tag == 0x9003 && type == 2 && n == 20)
            text_field(meta->date, sizeof(meta->date), p, len, v, n);
        if (tag == 0xa434 && type == 2 && n > 4 && n <= sizeof(meta->lens))
        {
            text_field(meta->lens, sizeof(meta->lens), p, len, v, n);
            *lens = v;
            *lens_len = n;
        }
    }
}

static int locate(struct stream *s, struct fl_mcu *frame)
{
    if (!refill(s) || s->end < 20) return 0;
    const uint8_t *p = s->in->buffer;
    unsigned len = s->end;
    int cr2 = !memcmp(p, "II*\0", 4) && !memcmp(p + 8, "CR\2\0", 4);
    frame->orientation = 1;
    if (!cr2)
    {
        if (memcmp(p, "\xff\xd8\xff\xe1", 4) ||
            memcmp(p + 6, "Exif\0\0II*\0", 10)) return 1;
        unsigned app = p[4] * 256 + p[5];
        if (app < 16) return 0;
        len = (app + 4 < len ? app + 4 : len) - 12;
        p += 12;
    }
    unsigned off = le32(p + 4);
    if (off < 8 || off > len - 2) return 0;
    unsigned count = le16(p + off);
    off += 2;
    if (count > (len - off) / 12) return 0;
    unsigned start = 0, size = 0;
    unsigned exif = 0, lens = 0, lens_len = 0;
    struct fl_metadata *meta = &frame->meta;
    for (unsigned i = 0; i < count; i++, off += 12)
    {
        const uint8_t *entry = p + off;
        unsigned tag = le16(entry), type = le16(entry + 2);
        unsigned n = le32(entry + 4), v = le32(entry + 8);
        if (type == 2 && n > 4)
        {
            if (tag == 0x10f)
                text_field(meta->make, sizeof(meta->make), p, len, v, n);
            if (tag == 0x110)
                text_field(meta->model, sizeof(meta->model), p, len, v, n);
            if (tag == 0x132 && n == 20)
                text_field(meta->date, sizeof(meta->date), p, len, v, n);
        }
        if (n != 1) continue;
        if (tag == 0x8769 && type == 4) exif = v;
        if (tag == 0x112 && type == 3) frame->orientation = le16(entry + 8);
        if (tag == 0x111 && type == 4) start = le32(entry + 8);
        if (tag == 0x117 && type == 4) size = le32(entry + 8);
    }
    metadata(p, len, exif, meta, &lens, &lens_len);
    if (!cr2) return 1;
    if (!start || start > s->in->size || size < 4 ||
        size > s->in->size - start) return 0;
    if (lens_len && !meta->lens[0] && lens >= len && lens <= start &&
        lens_len <= start - lens)
    {
        if (!skip(s, lens)) return 0;
        uint8_t field[sizeof(meta->lens)];
        for (unsigned i = 0; i < lens_len; i++)
        {
            int b = byte_in(s);
            if (b < 0) return 0;
            field[i] = b;
        }
        text_field(meta->lens, sizeof(meta->lens), field, lens_len,
                   0, lens_len);
        start -= lens + lens_len;
    }
    if (!skip(s, start)) return 0;
    unsigned left = s->end - s->pos;
    if (size < left) s->end = s->pos + size;
    s->remaining = size > left ? size - left : 0;
    return 1;
}

static int read_tables(struct stream *s, int len)
{
    while (len >= 17)
    {
        int id = byte_in(s);
        if (id < 0 || (id & ~0x11)) return 0;
        struct huffman *h = &s->tables[(id & 1) + (id >> 3)];
        int code = 0, total = 0;
        for (int i = 0; i < 16; i++)
        {
            int count = byte_in(s);
            if (count < 0 || total + count > 256 ||
                code + count > (2 << i)) return 0;
            h->count[i] = count;
            h->first[i] = code;
            h->start[i] = total;
            code = (code + count) * 2;
            total += count;
        }
        if (!total || total + 17 > len) return 0;
        for (int i = 0; i < total; i++)
        {
            int v = byte_in(s);
            if (v < 0) return 0;
            h->symbols[i] = v;
        }
        memset(h->fast, 0, sizeof(h->fast));
        for (int i = 0; i < 8; i++)
        {
            int copies = 128 >> i;
            for (int k = 0; k < h->count[i]; k++)
            {
                unsigned pair = (i + 1) * 256 + h->symbols[h->start[i] + k];
                int start = (h->first[i] + k) * copies;
                for (int j = 0; j < copies; j++) h->fast[start + j] = pair;
            }
        }
        h->valid = 1;
        len -= total + 17;
    }
    return len == 0;
}

static int marker(struct stream *s)
{
    if (byte_in(s) != 255) return -1;
    int m;
    do { m = byte_in(s); } while (m == 255);
    return m;
}

static int header(struct stream *s, struct fl_mcu *f)
{
    if (word_in(s) != 0xffd8) return 0;
    for (int segment = 0; segment < 128; segment++)
    {
        int m = marker(s);
        int len = word_in(s) - 2;
        if (len < 0) return 0;
        if (m == 0xc0)
        {
            if (s->across || len != 15 || byte_in(s) != 8) return 0;
            int h = word_in(s);
            int w = word_in(s);
            if (w < 16 || h < 16 || w > FL_WIDTH * 8 ||
                h > FL_HEIGHT * 8 || byte_in(s) != 3) return 0;
            f->width = w;
            f->height = h;
            for (int c = 0; c < 3; c++)
            {
                if (byte_in(s) != c + 1) return 0;
                int sample = byte_in(s);
                if (sample != 0x11 &&
                    (c || (sample != 0x21 && sample != 0x22))) return 0;
                if (!c)
                {
                    s->across = sample >> 4;
                    s->down = sample & 15;
                }
                int q = byte_in(s);
                if (q < 0 || q > 3) return 0;
                s->qt[c] = q;
            }
        }
        else if (m == 0xdb)
        {
            if (len % 65) return 0;
            for (; len > 0; len -= 65)
            {
                int id = byte_in(s);
                if (id < 0 || id > 3) return 0;
                for (int k = 0; k < 64; k++)
                {
                    int q = byte_in(s);
                    if (q < 1) return 0;
                    s->quant[id][k] = q;
                }
            }
        }
        else if (m == 0xc4)
        {
            if (!read_tables(s, len)) return 0;
        }
        else if (m == 0xdd)
        {
            int n = word_in(s);
            if (n < 0 || len != 2) return 0;
            s->interval = n;
        }
        else if (m == 0xda)
        {
            if (!s->across || len != 10 || byte_in(s) != 3) return 0;
            for (int c = 0; c < 3; c++)
            {
                if (byte_in(s) != c + 1 || !s->quant[s->qt[c]][0])
                    return 0;
                int id = byte_in(s);
                if (id < 0 || (id & ~0x11)) return 0;
                s->dc[c] = id >> 4;
                s->ac[c] = 2 + (id & 1);
                if (!s->tables[s->dc[c]].valid ||
                    !s->tables[s->ac[c]].valid) return 0;
            }
            return word_in(s) == 63 && byte_in(s) == 0;
        }
        else if ((m >= 0xe0 && m <= 0xef) || m == 0xfe)
        {
            if (!skip(s, len)) return 0;
        }
        else return 0;
    }
    return 0;
}

static void fill(struct stream *s, int n)
{
    while (s->available < n && !s->marker)
    {
        int b = byte_in(s);
        if (b == 255)
        {
            do { s->marker = byte_in(s); } while (s->marker == 255);
            if (s->marker) return;
        }
        if (b < 0)
        {
            s->marker = -1;
            return;
        }
        s->bits = s->bits * 256 + b;
        s->available += 8;
    }
}

static int bits(struct stream *s, int n)
{
    if (s->available < n) fill(s, n);
    if (s->available < n) return -1;
    s->available -= n;
    return (s->bits >> s->available) & ((1u << n) - 1);
}

static int symbol(struct stream *s, const struct huffman *h)
{
    if (s->available < 8) fill(s, 8);
    if (s->available >= 8)
    {
        int key = (s->bits >> (s->available - 8)) & 255;
        int pair = h->fast[key];
        if (pair)
        {
            s->available -= pair >> 8;
            return pair & 255;
        }
    }
    int code = 0;
    for (int i = 0; i < 16; i++)
    {
        int bit = bits(s, 1);
        if (bit < 0) break;
        code = code * 2 + bit;
        int k = code - h->first[i];
        if (k >= 0 && k < h->count[i]) return h->symbols[h->start[i] + k];
    }
    return -1;
}

static int block(struct stream *s, int c, int *mean, int16_t *coeff)
{
    int n = symbol(s, &s->tables[s->dc[c]]);
    if (n < 0 || n > 11) return 0;
    int diff = bits(s, n);
    if (diff < 0) return 0;
    if (n && diff < (1 << (n - 1))) diff -= (1 << n) - 1;
    s->pred[c] += diff;
    if (s->pred[c] < -2048 || s->pred[c] > 2047) return 0;
    const uint8_t *q = s->quant[s->qt[c]];
    int dc = s->pred[c] * q[0];
    *mean = (dc + 4) >> 3;
    if (coeff)
    {
        if (dc < -2048 || dc > 2047) return 0;
        memset(coeff, 0, 64 * sizeof(*coeff));
        coeff[0] = dc;
    }

    /* Preview still skips the AC values entirely. */
    for (int k = 1; k < 64;)
    {
        int code = symbol(s, &s->tables[s->ac[c]]);
        if (!code) break;
        if (code < 0) return 0;
        n = code & 15;
        k += (code >> 4) + 1;
        if (k > 64 || n > 10 || (!n && code != 240)) return 0;
        int v = bits(s, n);
        if (v < 0) return 0;
        if (coeff && n)
        {
            if (v < (1 << (n - 1))) v -= (1 << n) - 1;
            v *= q[k - 1];
            if (v < -2048 || v > 2047) return 0;
            coeff[k - 1] = v;
        }
    }
    return 1;
}

static uint8_t clip(int a)
{
    return a < 0 ? 0 : a > 255 ? 255 : a;
}

static int boundary(struct stream *s, int expected)
{
    if (s->available > 7) return 0;
    int m = s->marker ? s->marker : marker(s);
    s->marker = s->available = 0;
    memset(s->pred, 0, sizeof(s->pred));
    return m == expected;
}

static int decode(struct fl_input *in, void *workspace, struct fl_frame *f,
                  fl_consumer consume, void *ctx)
{
    if (!in || !in->buffer || !in->read || !workspace) return 0;
    struct stream *s = workspace;
    memset(s, 0, sizeof(*s));
    s->in = in;
    s->remaining = in->size;
    struct fl_mcu *m = &s->mcu;
    if (!locate(s, m) || !header(s, m)) return 0;
    if (m->orientation != 1 && m->orientation != 3 &&
        m->orientation != 6 && m->orientation != 8) return 0;
    m->across = s->across;
    m->down = s->down;
    unsigned cols = (m->width + 7) / 8, rows = (m->height + 7) / 8;
    if (f)
    {
        f->width = cols;
        f->height = rows;
        f->orientation = m->orientation;
        f->iso = m->meta.iso;
    }
    unsigned count = 0, restart = 0;
    for (unsigned y = 0; y < rows; y += s->down)
    {
        for (unsigned x = 0; x < cols; x += s->across)
        {
            if (s->interval && count == s->interval)
            {
                if (!boundary(s, 0xd0 + (restart++ & 7))) return 0;
                count = 0;
            }
            count++;
            int luma[4], u, v;
            unsigned n = s->across * s->down;
            for (unsigned k = 0; k < n; k++)
            {
                if (!block(s, 0, &luma[k], consume ? m->blocks[k] : NULL))
                    return 0;
            }
            if (!block(s, 1, &u, consume ? m->blocks[n] : NULL) ||
                !block(s, 2, &v, consume ? m->blocks[n+1] : NULL)) return 0;
            if (consume)
            {
                m->x = x * 8;
                m->y = y * 8;
                if (!consume(ctx, m)) return 0;
                continue;
            }
            for (unsigned k = 0; k < n; k++)
            {
                unsigned i = x + (k & (s->across - 1));
                unsigned j = y + (k >= s->across);
                if (i >= f->width || j >= f->height) continue;
                uint8_t *rgb = f->rgb + (j * f->width + i) * 3;
                int a = 128 + luma[k];
                rgb[0] = clip(a + ((359 * v + 128) >> 8));
                rgb[1] = clip(a - ((88 * u + 183 * v + 128) >> 8));
                rgb[2] = clip(a + ((454 * u + 128) >> 8));
            }
        }
    }
    return boundary(s, 0xd9);
}

int fl_decode(struct fl_input *in, void *workspace, struct fl_frame *f)
{
    return f && decode(in, workspace, f, NULL, NULL);
}

int fl_decode_mcus(struct fl_input *in, void *workspace,
                   fl_consumer consume, void *ctx)
{
    return consume && decode(in, workspace, NULL, consume, ctx);
}
