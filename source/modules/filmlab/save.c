/* SPDX-License-Identifier: GPL-2.0-or-later
 * A single FilmLab worker owns both handles. Only create files in the
 * dedicated folder at card root. Do not touch the Canon directory index.
 */
#include <module.h>
#include <dryos.h>
#include <powersave.h>
#include "save.h"
#include "photos.h"

#define OUTPUT_DIR "A:/FILMLAB"
#define MAX_BYTES (32u * 1024 * 1024)

struct transfer
{
    struct fl_job *job;
    FILE *src, *dst;
    char path[32];
    const char *error;
    unsigned written, hash, last_yield;
};

/* Directory order is arbitrary. Include hidden and zero-byte files,
 * directories and any incomplete copies left after loss of power. */
static int reserve_name(struct transfer *t)
{
    static const char *const prefix[] = { "CC", "CN", "VE", "AC" };
    const struct fl_job *job = t->job;
    char stem[7];
    snprintf(stem, sizeof(stem), "%s%s", prefix[job->style], "0000");
    for (int i = 0; i < 4; i++)
    {
        char c = job->name[4+i];
        if (c >= '0' && c <= '9') stem[2+i] = c;
    }
    if (FIO_CreateDirectory(OUTPUT_DIR) != 0 && !is_dir(OUTPUT_DIR))
        return 0;
    struct fio_file *f = alloc_fio_file();
    if (!f) return 0;
    struct fio_dirent *d = FIO_FindFirstEx(OUTPUT_DIR, f);
    if (!d || IS_ERROR(d))
    {
        free(f);
        return 0;
    }
    uint8_t taken[100] = {0};
    unsigned count = 0;
    do
    {
        if (job->stop()) break;
        struct file_info item = convert_fio_file_info(f);
        char *s = item.name;
        if (fl_supported(s) && !strcasecmp(s + 9, "JPG") &&
            s[6] >= '0' && s[6] <= '9' && s[7] >= '0' && s[7] <= '9')
        {
            int id = 10 * (s[6] - '0') + s[7] - '0';
            s[6] = 0;
            if (!strcasecmp(s, stem)) taken[id] = 1;
        }
        if (!(++count % 128)) msleep(10);
    }
    while (FIO_FindNextEx(d, f) == 0);
    FIO_FindClose(d);
    free(f);
    for (int i = 1; i <= 99 && !job->stop(); i++)
    {
        if (taken[i]) continue;
        snprintf(t->path, sizeof(t->path), OUTPUT_DIR "/%s%02d.JPG", stem, i);
        if (!is_file(t->path) && !is_dir(t->path)) return 1;
    }
    return 0;
}

static unsigned checksum(unsigned hash, const uint8_t *data, unsigned n)
{
    for (unsigned i = 0; i < n; i++) hash = (hash ^ data[i]) * 16777619u;
    return hash;
}

static int read_source(void *ctx, uint8_t *buf, unsigned size)
{
    struct transfer *t = ctx;
    return !t->job->stop() && FIO_ReadFile(t->src, buf, size) == (int)size;
}

static int write_copy(void *ctx, const uint8_t *buf, unsigned size)
{
    struct transfer *t = ctx;
    if (t->job->stop()) return 0;
    if (size > MAX_BYTES - t->written)
    {
        t->error = "Not enough room for export";
        return 0;
    }
    if (!t->dst)
    {
        /* ML's FIO_CreateFile replaces existing paths. Recheck here,
         * after encoding the first chunk, before calling it. */
        if (is_file(t->path) || is_dir(t->path) || t->job->stop() ||
            !(t->dst = FIO_CreateFile(t->path)))
        {
            t->error = "Cannot create new JPG";
            return 0;
        }
    }
    if (FIO_WriteFile(t->dst, buf, size) != (int)size)
    {
        t->error = "JPG write failed";
        return 0;
    }
    t->hash = checksum(t->hash, buf, size);
    t->written += size;
    return 1;
}

static int update(void *ctx, unsigned percent)
{
    struct transfer *t = ctx;
    unsigned now = get_ms_clock();
    if (now - t->last_yield >= 120)
    {
        t->job->progress(percent * 95 / 100);
        t->last_yield = now;
        msleep(10);
    }
    return !t->job->stop();
}

static int verify(struct transfer *t, uint8_t *buf)
{
    uint32_t size;
    if (!t->written || FIO_GetFileSize(t->path, &size) ||
        size != t->written || t->job->stop()) return 0;
    FILE *file = FIO_OpenFile(t->path, O_RDONLY | O_SYNC);
    if (!file) return 0;
    unsigned hash = 2166136261u, done = 0;
    while (done < size && !t->job->stop())
    {
        unsigned n = size - done < FL_CHUNK ? size - done : FL_CHUNK;
        if (FIO_ReadFile(file, buf, n) != (int)n) break;
        hash = checksum(hash, buf, n);
        done += n;
        if (!(done % (16 * FL_CHUNK)))
        {
            t->job->progress(95 + 4 * done / size);
            msleep(10);
        }
    }
    FIO_CloseFile(file);
    return done == size && hash == t->hash;
}

const char *fl_save(struct fl_job *job)
{
    struct transfer t = { .job = job, .hash = 2166136261u };
    char source[FIO_MAX_PATH_LENGTH];
    uint32_t size;
    job->saved[0] = 0;
    if ((unsigned)job->style >= FL_COUNT || !fl_supported(job->name) ||
        strncmp(job->dir, "A:/DCIM/", 8) ||
        strlen(job->dir) + 1 + FL_NAME_SIZE > sizeof(source))
        return "Cannot read preview";
    snprintf(source, sizeof(source), "%s/%s", job->dir, job->name);
    if (FIO_GetFileSize(source, &size) || !size || size > 64u*1024*1024)
        return "Cannot read preview";
    if (get_free_space_32k(get_shooting_card()) < 64 * 32)
        return "Not enough room for export";

    powersave_prohibit();
    void *decoder = tmp_malloc(fl_workspace_size());
    void *encoder = tmp_malloc(fl_encoder_size());
    uint8_t *input = fio_malloc(FL_CHUNK);
    uint8_t *output = fio_malloc(FL_CHUNK);
    if (!decoder || !encoder || !input || !output)
        t.error = "Not enough memory";
    else if (job->stop() || !reserve_name(&t))
        t.error = "Cannot create new JPG";
    else if (!(t.src = FIO_OpenFile(source, O_RDONLY | O_SYNC)))
        t.error = "Cannot read preview";
    else
    {
        struct fl_input in = { &t, read_source, size, input };
        struct fl_output out = { &t, write_copy, update, output };
        int ok = fl_export(&in, decoder, encoder, job->table, &out);
        FIO_CloseFile(t.src);
        if (t.dst) FIO_CloseFile(t.dst);
        if (ok && t.dst && verify(&t, input))
        {
            memcpy(job->saved, t.path + sizeof(OUTPUT_DIR), FL_NAME_SIZE);
        }
        else
        {
            if (!t.error) t.error = "JPG export failed";
            /* Only this worker's newly created incomplete copy. Never
             * attempt further directory operations during shutdown. */
            if (t.dst && !ml_shutdown_requested && FIO_RemoveFile(t.path))
                t.error = "Check incomplete JPG in FILMLAB";
        }
    }
    if (output) fio_free(output);
    if (input) fio_free(input);
    if (encoder) tmp_free(encoder);
    if (decoder) tmp_free(decoder);
    powersave_permit();
    if (t.error && job->stop() && strcmp(t.error,
        "Check incomplete JPG in FILMLAB")) return "Export cancelled";
    return t.error;
}
