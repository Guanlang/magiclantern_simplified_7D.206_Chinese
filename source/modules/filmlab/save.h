/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef FILMLAB_SAVE_H
#define FILMLAB_SAVE_H

#include "preview.h"

struct fl_job
{
    const char *dir;
    const char *name;
    int style;
    const struct fl_table *table;
    int (*stop)(void);
    void (*progress)(unsigned percent);
    char saved[13];
};

/* Called in the reader task only. Returns a translation key on failure. */
const char *fl_save(struct fl_job *job);

#endif
