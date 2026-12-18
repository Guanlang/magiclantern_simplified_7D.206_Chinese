/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <stdio.h>
#include "photos.h"

static const char *files[] =
{
    "IMG_5291.JPG", "img_5291.CR2", "IMG_5292.jpg",
    "IMG_5293.cr2", "IMG_5293.JPG", "ABC_5291.JPG"
};

static unsigned orders;

static void check(const char *from, int direction, const char *expected)
{
    struct fl_choices choices = {0};
    for (unsigned i = 0; i < sizeof(files) / sizeof(*files); i++)
        fl_consider(&choices, files[i], from, direction);

    assert(!strcmp(fl_selected(&choices), expected));
}

static void permute(unsigned start)
{
    unsigned n = sizeof(files) / sizeof(*files);
    if (start == n)
    {
        orders++;
        check("", -1, "IMG_5293.cr2");
        check("", 1, "ABC_5291.JPG");
        check("ABC_5291.JPG", 1, "img_5291.CR2");
        check("IMG_5291.JPG", 1, "IMG_5292.jpg");
        check("img_5291.CR2", -1, "ABC_5291.JPG");
        check("IMG_5292.jpg", -1, "img_5291.CR2");
        check("IMG_5292.jpg", 1, "IMG_5293.cr2");
        check("IMG_5293.cr2", 1, "ABC_5291.JPG");
        check("ABC_5291.JPG", -1, "IMG_5293.cr2");
        return;
    }
    for (unsigned i = start; i < n; i++)
    {
        const char *saved = files[start];
        files[start] = files[i];
        files[i] = saved;
        permute(start + 1);
        files[i] = files[start];
        files[start] = saved;
    }
}

int main(void)
{
    for (int i = 0; i < FL_COUNT; i++)
    {
        char name[FL_NAME_SIZE];
        assert(strlen(fl_prefix[i]) == 2);
        snprintf(name, sizeof(name), "%s529101.JPG", fl_prefix[i]);
        assert(fl_is_copy(name));
        for (int j = 0; j < i; j++)
            assert(strcasecmp(fl_prefix[i], fl_prefix[j]));
    }
    assert(fl_is_copy("v5529101.jpg"));
    assert(!fl_is_copy("CC529100.JPG"));
    assert(!fl_is_copy("CC529101.CR2"));
    assert(!fl_is_copy("CC5291ab.JPG"));
    assert(!fl_is_copy("IMG_5291.JPG"));
    assert(!fl_is_copy("ZZ529101.JPG"));
    permute(0);
    assert(orders == 720);
    for (int dir = -1; dir <= 1; dir += 2)
    {
        struct fl_choices c = {0};
        const char *cur = "IMG_5291.CR2";
        fl_consider(&c, "", cur, dir);
        fl_consider(&c, "IMG_5291.JPG.bak", cur, dir);
        fl_consider(&c, "IMG_5291.XMP", cur, dir);
        fl_consider(&c, "IMG_5291", cur, dir);
        fl_consider(&c, "IMG_52/1.CR2", cur, dir);
        assert(!fl_selected(&c)[0]);
        fl_consider(&c, "IMG_5291.JPG", cur, dir);
        assert(!strcmp(fl_selected(&c), "IMG_5291.JPG"));
        fl_consider(&c, cur, cur, dir);
        assert(!strcmp(fl_selected(&c), cur));
    }
    puts("PASS: 720 directory orders, pair navigation and file filters");
    return 0;
}
