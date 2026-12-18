/* Exercise the camera's actual JPEG/CR2 reader and signed UYVY output.
 * Pass one or more original 7D photos. No files are created or modified. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "preview.h"
#include "engine/grain.h"

static struct fl_frame frame;
static struct fl_screen screen;
static struct fl_table table;
static uint8_t chunk[FL_CHUNK];
static unsigned calls;

static int read_file(void *file, uint8_t *buf, unsigned n)
{
    calls++;
    return fread(buf, 1, n, file) == n;
}

static int stop(void)
{
    return 1;
}

static void test_file(const char *path)
{
    FILE *file = fopen(path, "rb");
    assert(file);
    assert(!fseek(file, 0, SEEK_END));
    long size = ftell(file);
    assert(size > 0 && size < 64000000);
    void *work = malloc(fl_workspace_size());
    assert(work);
    struct fl_input input = {file, read_file, (unsigned)size, chunk};
    rewind(file);
    calls = 0;
    assert(fl_decode(&input, work, &frame));
    printf("%s: %ux%u orientation %u, %u reads\n", path, frame.width,
           frame.height, frame.orientation, calls);
    assert(!fl_preview(&frame, &screen, &table, 0, 100, stop));
    unsigned hashes[FL_COUNT + 1] = {0};
    for (int i = 0; i <= FL_COUNT; i++)
    {
        assert(fl_preview(&frame, &screen, &table, i ? i - 1 : 0,
                          i ? 100 : 0, NULL));
        if (i) assert(table.grain == fl_default_grain(i - 1));
        else assert(!fl_camera_grain(&table, frame.iso));
        unsigned n = screen.width * screen.height / 2;
        assert(n && n <= FL_WIDTH * FL_HEIGHT / 2);
        for (unsigned j = 0; j < n; j++)
        {
            uint32_t p = screen.pairs[j];
            if (i == FL_ACROS + 1) assert(!(p & 0x00ff00ff));
            hashes[i] = (hashes[i] ^ p) * 16777619u;
        }
        for (int j = 0; j < i; j++) assert(hashes[j] != hashes[i]);
    }
    printf("  LCD %ux%u, %d distinct renders\n", screen.width,
           screen.height, FL_COUNT + 1);
    rewind(file);
    input.size = 100;
    assert(!fl_decode(&input, work, &frame));
    rewind(file);
    input.size = FL_CHUNK / 2;
    if (input.size >= (unsigned)size) input.size = (unsigned)size / 2;
    assert(!fl_decode(&input, work, &frame));
    free(work);
    fclose(file);
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    for (int i = 1; i < argc; i++) test_file(argv[i]);
    puts("Preview tests passed.");
    return 0;
}
