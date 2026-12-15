/* Host test: gcc -std=c99 -O2 source/tools/image/test_dual_iso.c -o test_iso
 * Run ./test_iso from the repository root. No camera I/O is performed. */
#include <assert.h>
#include <stdio.h>
#include "../../modules/dual_iso/dual_iso_photo.h"

static void test_photo_quality(void)
{
    /* Canon quality codes from src/property.h, including optional JPEG. */
    const int raw = 0x4060000;
    assert(dual_iso_full_raw(raw, raw));
    assert(!dual_iso_has_jpeg(raw));
    assert(!dual_iso_full_raw(raw + 1, raw));
    assert(!dual_iso_full_raw(raw + 2, raw));
    for (int size = 0; size <= 0x200; size += 0x100)
    {
        for (int jpeg = 2; jpeg <= 3; jpeg++)
        {
            int jpg = (jpeg << 24) + 0x10000 + size;
            int both = jpg + 0x60000;
            assert(dual_iso_has_jpeg(both));
            assert(dual_iso_full_raw(both, raw));
            assert(!dual_iso_full_raw(both + 1, raw));
            assert(!dual_iso_full_raw(both + 2, raw));
            assert(!dual_iso_full_raw(jpg, raw));
        }
    }
}

static void test_recovery(void)
{
    for (int base = 0; base < 6; base++)
    {
        int primary = 72 + 8 * base;
        for (int setting = 0; setting < 6; setting++)
            assert(dual_iso_requested_index(setting, primary) == setting);
        for (int ev = 1; ev <= 6; ev++)
        {
            /* Check the unclipped request so the UI can report clipping. */
            assert(dual_iso_requested_index(-6 - ev, primary) == base - ev);
            assert(dual_iso_requested_index(ev - 7, primary) == base + ev);
        }
    }
}

static void test_plan(void)
{
    assert(dual_iso_plan_7d(0, 1, 1, 72, 2, 0, 1) == PHOTO_DISABLED);
    assert(dual_iso_plan_7d(1, 0, 1, 72, 2, 0, 1) == PHOTO_NEEDS_RAW);
    assert(dual_iso_plan_7d(1, 1, 0, 0, 2, 0, 1) == PHOTO_DUAL);
    for (int s = -12; s < 0; s++)
    {
        assert(dual_iso_plan_7d(1, 1, 0, 0, s, 0, 1) == PHOTO_NEEDS_ISO);
        assert(dual_iso_plan_7d(1, 1, 0, 72, s, 0, 1) == PHOTO_DUAL);
        assert(dual_iso_plan_7d(1, 1, 1, 0, s, 0, 1) == PHOTO_JPEG_PROTECTED);
    }
    for (int n = 0; n < 10000; n++)
    {
        enum dual_iso_photo_plan expected = n % 2 ? PHOTO_DUAL : PHOTO_NORMAL;
        assert(dual_iso_plan_7d(1, 1, 0, 72, 2, 1, n) == expected);
        assert(dual_iso_plan_7d(1, 1, 0, 72, 2, 0, n) == PHOTO_DUAL);
        assert(dual_iso_plan_7d(1, 1, 1, 72, 2, 1, n) == PHOTO_JPEG_PROTECTED);
    }
}

static void test_photo_status(void)
{
    /* A change of quality can precede restoration of the ISO table. */
    enum dual_iso_photo_plan jpg = PHOTO_JPEG_PROTECTED;
    assert(dual_iso_state_7d(jpg, 0, 0, 2, 2, 72) == DISO_PENDING);
    assert(dual_iso_state_7d(jpg, 0, 1, -1, 2, 72) == DISO_PENDING);
    assert(dual_iso_state_7d(jpg, 1, 0, -1, 2, 72) == DISO_FAILED);
    assert(dual_iso_state_7d(jpg, 0, 0, -1, 2, 72) == DISO_JPEG);
    assert(dual_iso_state_7d(PHOTO_DUAL, 0, 0, -1, 2, 72) == DISO_PENDING);
    assert(dual_iso_state_7d(PHOTO_DUAL, 0, 0, 2, 3, 72) == DISO_PENDING);
    assert(dual_iso_state_7d(PHOTO_DUAL, 0, 0, 2, 2, 72) == DISO_ACTIVE);
    assert(dual_iso_state_7d(PHOTO_DUAL, 0, 0, 2, 2, 0) == DISO_AUTO);
    assert(dual_iso_state_7d(PHOTO_DUAL, 0, 0, 2, 2, 88) == DISO_SAME);
    assert(dual_iso_state_7d(PHOTO_DISABLED, 0, 0, -1, 2, 72) == DISO_OFF);
    assert(dual_iso_state_7d(PHOTO_NORMAL, 0, 0, -1, 2, 72) == DISO_NORMAL);
}

int main(void)
{
    test_photo_quality();
    test_recovery();
    test_plan();
    test_photo_status();
    puts("Dual ISO photo tests passed.");
    return 0;
}
