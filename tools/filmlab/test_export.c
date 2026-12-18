/* SPDX-License-Identifier: GPL-2.0-or-later
 * Run with input.JPG or input.CR2, a new output.JPG, and look index 0..9.
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "preview.h"
#include "engine/grain.h"

static unsigned chunks, percent;
static uint8_t input[FL_CHUNK], output[FL_CHUNK];
static struct fl_table film;

static int read_chunk(void *p, uint8_t *buf, unsigned n)
{
    return fread(buf, 1, n, p) == n;
}

static int write_chunk(void *p, const uint8_t *buf, unsigned n)
{
    chunks++;
    return p && fwrite(buf, 1, n, p) == n;
}

static int progress(void *p, unsigned value)
{
    (void)p;
    assert(value >= percent && value < 100);
    percent = value;
    return 1;
}

static int cancel(void *p, unsigned value)
{
    (void)p;
    (void)value;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    int style = atoi(argv[3]);
    assert(!fl_build(&film, style, 100, 0, fl_default_grain(style)));
    FILE *src = fopen(argv[1], "rb");
    assert(src && !fseek(src, 0, SEEK_END));
    long size = ftell(src);
    assert(size > 0 && size < 67108864);
    void *decoder = malloc(fl_workspace_size());
    void *encoder = malloc(fl_encoder_size());
    assert(decoder && encoder);
    struct fl_input in = {src, read_chunk, (unsigned)size, input};
    struct fl_output out = {NULL, write_chunk, cancel, output};
    rewind(src);
    assert(!fl_export(&in, decoder, encoder, &film, &out) && !chunks);
    out.progress = NULL;
    rewind(src);
    assert(!fl_export(&in, decoder, encoder, &film, &out) && chunks == 1);
    in.size = 100;
    rewind(src);
    assert(!fl_export(&in, decoder, encoder, &film, &out) && chunks == 1);

    FILE *dst = fopen(argv[2], "wbx");
    if (!dst)
    {
        fprintf(stderr, "Need a new output path: %s\n", argv[2]);
        fclose(src);
        free(encoder);
        free(decoder);
        return 3;
    }
    out.context = dst;
    out.progress = progress;
    in.size = size;
    rewind(src);
    assert(fl_export(&in, decoder, encoder, &film, &out));
    assert(!fclose(dst));
    fclose(src);
    free(encoder);
    free(decoder);
    printf("PASS %s (%u + %u bytes of workspace)\n", argv[2],
           fl_workspace_size(), fl_encoder_size());
    return 0;
}
