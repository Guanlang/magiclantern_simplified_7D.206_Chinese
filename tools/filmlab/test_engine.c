/* Host regression tests. Run via build.cmd or a native C11 compiler. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "film.h"
#include "grain.h"

static struct fl_table table;

static void test_exposure(void)
{
    for (int ev = -6; ev <= 6; ev++)
    {
        assert(!fl_build(&table, 0, 100, ev, 0));
        assert(table.exposure[0] == 0);
        for (int i = 1; i < 256; i++)
        {
            assert(table.exposure[i] >= table.exposure[i-1]);
            if (ev == 0)
            {
                assert(table.exposure[i] == i);
            }
        }
    }
    assert(!fl_build(&table, 0, 100, 3, 0));
    assert(table.exposure[128] >= 175 && table.exposure[128] <= 177);
}

static void test_rows(void)
{
    uint8_t src[256 * 3], whole[sizeof(src)], split[sizeof(src)];
    uint8_t bgr[sizeof(src)];
    for (int i = 0; i < 256; i++)
    {
        src[3*i] = (uint8_t)i;
        src[3*i+1] = (uint8_t)(i * 137);
        src[3*i+2] = (uint8_t)(255 - i);
    }
    for (int look = 0; look < FL_COUNT; look++)
    {
        assert(!fl_build(&table, look, 0, 0, 100));
        fl_row(&table, src, whole, 0, 0, 256, 0);
        assert(!memcmp(src, whole, sizeof(src)));
        assert(!fl_build(&table, look, 100, -1, 63));
        fl_row(&table, src, whole, 0, 17, 256, 0);
        memcpy(split, src, sizeof(src));
        fl_row(&table, split, split, 0, 17, 31, 0);
        fl_row(&table, split + 93, split + 93, 31, 17, 225, 0);
        assert(!memcmp(whole, split, sizeof(src)));
        for (int i = 0; i < 256; i++)
        {
            for (int c = 0; c < 3; c++)
            {
                bgr[3*i+c] = src[3*i+2-c];
            }
        }
        fl_row(&table, bgr, bgr, 0, 17, 256, 1);
        for (int i = 0; i < 256; i++)
        {
            for (int c = 0; c < 3; c++)
            {
                assert(bgr[3*i+c] == whole[3*i+2-c]);
                if (look == FL_ACROS)
                {
                    assert(whole[3*i+c] == whole[3*i]);
                }
            }
        }
    }
}

static void test_cube(void)
{
    uint8_t src[3], dst[FL_COUNT][3];
    for (int look = 0; look < FL_COUNT; look++)
    {
        assert(!fl_build(&table, look, 100, 0, 0));
        for (int i = 0; i < 8; i++)
        {
            for (int c = 0; c < 3; c++)
            {
                src[c] = (i & (4 >> c)) ? 255 : 0;
            }
            int corner = 16 * (289 * (i >> 2) + 17 * (i / 2 % 2) + i % 2);
            fl_row(&table, src, dst[look], 0, 0, 1, 0);
            assert(!memcmp(dst[look], table.cube[corner], 3));
        }
        const uint8_t blue[] = { 60, 134, 185 };
        fl_row(&table, blue, dst[look], 0, 0, 1, 0);
        for (int i = 0; i < look; i++)
        {
            assert(memcmp(dst[i], dst[look], 3));
        }
    }
}

/* Full-strength camera pixels and the desktop BGR path must agree. */
static void test_direct(void)
{
    uint8_t rgb[768], bgr[768];
    for (int look = 0; look < FL_COUNT; look++)
    {
        assert(!fl_build(&table, look, 100, 0, 0));
        for (int i = 0; i < 256; i++)
        {
            rgb[3*i] = bgr[3*i+2] = (uint8_t)i;
            rgb[3*i+1] = bgr[3*i+1] = (uint8_t)(i * 29);
            rgb[3*i+2] = bgr[3*i] = (uint8_t)(255-i);
        }
        fl_row(&table, rgb, rgb, 0, 0, 256, 0);
        fl_row(&table, bgr, bgr, 0, 0, 256, 1);
        for (int i = 0; i < 256; i++)
            for (int c = 0; c < 3; c++)
                assert(rgb[3*i+c] == bgr[3*i+2-c]);
    }
}

static void test_grain(void)
{
    assert(fl_default_grain(-1) == 0 && fl_default_grain(FL_COUNT) == 0);
    assert(fl_default_grain(FL_ACROS) > fl_default_grain(FL_PORTRA_400));
    assert(fl_default_grain(FL_GOLD_200) > fl_default_grain(FL_VELVIA_50));
    for (int look = 0; look < FL_COUNT; look++)
    {
        int base = fl_default_grain(look);
        assert(base > 0 && base <= 100);
        assert(!fl_build(&table, look, 100, 0, base));
        assert(fl_camera_grain(&table, 0) == base);
        assert(fl_camera_grain(&table, 200) == base);
        int last = base;
        for (unsigned iso = 400; iso <= 3200; iso *= 2)
        {
            int amount = fl_camera_grain(&table, iso);
            assert(amount < last && amount >= 0);
            last = amount;
        }
        assert(!last);
        uint8_t a[3] = {100, 130, 154}, b[3] = {100, 130, 154};
        fl_color_rgb(&table, a, 1);
        assert(!fl_build(&table, look, 100, 0, 0));
        fl_row(&table, b, b, 0, 0, 1, 0);
        assert(!memcmp(a, b, sizeof(a)));
        assert(!fl_build(&table, look, 0, 0, base));
        assert(!fl_camera_grain(&table, 100));
    }

    int sum = 0, changed = 0, repeated = 0;
    for (unsigned y = 0; y < 64; y++)
    {
        for (unsigned x = 0; x < 64; x++)
        {
            assert(fl_grain_luma(x, y, 100, 0) == 0);
            assert(fl_grain_luma(x, y, 100, 255) == 255);
            int v = fl_grain_luma(x, y, 22, 128);
            assert(v == fl_grain_luma(x, y, 22, 128));
            sum += v - 128;
            changed += v != 128;
            repeated += v == fl_grain_luma(x + 16, y, 22, 128);
        }
    }
    assert(sum > -512 && sum < 512);
    assert(changed > 2048 && repeated < 2048);
    for (int y = 0; y < 256; y++)
        for (unsigned x = 0; x < 256; x++)
            assert((unsigned)fl_grain_luma(x, y, 100, y) <= 255);
}

int main(void)
{
    assert(fl_build(NULL, 0, 100, 0, 0));
    assert(fl_build(&table, -1, 100, 0, 0));
    assert(fl_build(&table, FL_COUNT, 100, 0, 0));
    assert(fl_build(&table, 0, -1, 0, 0));
    assert(fl_build(&table, 0, 100, 7, 0));
    assert(fl_build(&table, 0, 100, 0, 101));
    test_exposure();
    test_rows();
    test_cube();
    test_direct();
    test_grain();
    printf("FilmLab tests passed. Table: %u bytes\n", (unsigned)sizeof(table));
    return 0;
}
