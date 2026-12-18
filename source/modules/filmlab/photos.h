/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef FILMLAB_PHOTOS_H
#define FILMLAB_PHOTOS_H

#include <string.h>
#include "engine/film.h"
#ifdef MODULE
#include <dryos.h>
#else
#include <ctype.h>
#include <strings.h>
#endif

#define FL_NAME_SIZE 13

/* One trip through the directory, independent of FAT entry order.
 * Keep the nearest photo in the chosen direction and a wrap candidate. */
struct fl_choices
{
    char next[FL_NAME_SIZE];
    char wrap[FL_NAME_SIZE];
};

static inline int fl_supported(const char *name)
{
    for (int i = 0; i < 8; i++)
    {
        char c = name[i];
        if ((c < '0' || c > '9') && (c < 'A' || c > 'Z') &&
            (c < 'a' || c > 'z') && c != '_') return 0;
    }
    return name[8] == '.' &&
           (!strcasecmp(name + 9, "JPG") || !strcasecmp(name + 9, "CR2"));
}

/* Album entries are two letters/digits, six digits, and .JPG. */
static inline int fl_is_copy(const char *name)
{
    if (!fl_supported(name) || strcasecmp(name + 9, "JPG")) return 0;
    for (int i = 2; i < 8; i++)
        if (name[i] < '0' || name[i] > '9') return 0;
    if (name[6] == '0' && name[7] == '0') return 0;
    for (int i = 0; i < FL_COUNT; i++)
        if (toupper((unsigned char)name[0]) == fl_prefix[i][0] &&
            toupper((unsigned char)name[1]) == fl_prefix[i][1]) return 1;
    return 0;
}

/* Compare the whole eight-character stem, including the camera prefix.
 * The empty starting position sorts before all photos. */
static inline int fl_stem_cmp(const char *a, const char *b)
{
    if (!*b) return 1;
    for (int i = 0; i < 8; i++)
    {
        int d = toupper((unsigned char)a[i]) - toupper((unsigned char)b[i]);
        if (d) return d;
    }
    return 0;
}

static inline void fl_prefer(char *best, const char *name, int direction)
{
    int cmp = fl_stem_cmp(name, best);
    if (!*best || direction * cmp < 0 ||
        (!cmp && !strcasecmp(name + 9, "CR2")))
        memcpy(best, name, FL_NAME_SIZE);
}

static inline void fl_consider(struct fl_choices *choices, const char *name,
                               const char *current, int direction)
{
    if (!fl_supported(name)) return;
    fl_prefer(choices->wrap, name, direction);
    if (direction * fl_stem_cmp(name, current) > 0)
        fl_prefer(choices->next, name, direction);
}

static inline const char *fl_selected(const struct fl_choices *choices)
{
    return choices->next[0] ? choices->next : choices->wrap;
}

#endif
