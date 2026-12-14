/* Host tests. From the repository root, run:
 * gcc -std=c99 -O2 source/tools/image/test_focus_peaking.c -o test_peak
 * ./test_peak
 */
#include <assert.h>
#include <stdio.h>
#include "../../src/focus-peaking.h"

static void test_density(void)
{
    const int ticks[] = {
        1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 20, 25, 30, 35, 40, 45, 50
    };
    const int count = sizeof(ticks) / sizeof(ticks[0]);
    for (int i = 0; i < count; i++)
    {
        int next = ticks[(i + 1) % count];
        assert(peaking_density_click(ticks[i], 1) == next);
        assert(peaking_density_click(next, -1) == ticks[i]);
    }
}

static void test_detail(void)
{
    /* Padded UYVY with deliberately varying chroma. */
    const int pitch = 12;
    uint8_t frame[36];
    uint8_t *center = frame + pitch + 3;
    for (int i = 0; i < 36; i++)
        frame[i] = (i % 2) ? 128 : i * 7;
    assert(!peaking_has_detail(center, pitch, 1));
    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            uint8_t *p = center + y * pitch + 2 * x;
            *p = 255;
            assert(!peaking_has_detail(center, pitch, 1));
            *p = 0;
            assert(!peaking_has_detail(center, pitch, 1));
            *p = 128;
        }
    }
    /* A one-pixel line through the center, in four directions. */
    const int offsets[] = { 2, pitch, pitch - 2, pitch + 2 };
    center[0] = 144;
    for (int i = 0; i < 4; i++)
    {
        int d = offsets[i];
        center[d] = center[-d] = 144;
        assert(peaking_has_detail(center, pitch, 16));
        assert(!peaking_has_detail(center, pitch, 17));
        center[d] = center[-d] = 128;
    }
}

static void test_threshold(void)
{
    struct peaking_state s = { 50, 0 };
    /* 0.5% of 48,000 samples = 240, with a dead band of 30. */
    for (int n = 210; n <= 270; n++)
        assert(peaking_update(&s, 48000, n, n, 5) == 0);
    assert(peaking_update(&s, 48000, 280, 200, 5) == 0);
    assert(s.threshold == 50);
    /* Identical edges would all disappear at 51, then return at 50. */
    for (int i = 0; i < 60; i++)
        assert(peaking_update(&s, 54560, 363, 3, 5) == 0);
    assert(peaking_update(&s, 48000, 271, 230, 5) == 1);
    assert(peaking_update(&s, 48000, 300, 280, 5) == 2);
    assert(peaking_update(&s, 48000, 209, 200, 5) == -1);
    assert(peaking_update(&s, 48000, 240, 240, 5) == 0);
    assert(s.threshold == 52);
    for (int i = 0; i < 100; i++)
        assert(peaking_update(&s, 48000, 0, 0, 1) >= -5);
    assert(s.threshold == 15);
    for (int i = 0; i < 100; i++)
        assert(peaking_update(&s, 48000, 5000, 5000, 50) <= 5);
    assert(s.threshold == 255);
    assert(peaking_update(&s, 0, 0, 0, 5) == 0);
    assert(s.threshold == 255);
}

int main(void)
{
    test_density();
    test_detail();
    test_threshold();
    puts("Focus peaking tests passed.");
    return 0;
}
