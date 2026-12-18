/* SPDX-License-Identifier: GPL-2.0-or-later
 * EOS 7D playback preview. Only the ML menu task touches the LCD.
 * The reader owns all dynamic buffers and publishes a completed picture
 * under a short lock. No filesystem calls in menu or key callbacks.
 */
#include <module.h>
#include <dryos.h>
#include <bmp.h>
#include <menu.h>
#include <propvalues.h>
#include "preview.h"
#include "photos.h"
#include "save.h"

#define TITLE "FilmLab"
#define LIMIT_MS 30000u

static const char *const looks[] =
{
    "Classic Chrome",
    "Classic Negative",
    "Velvia",
    "Acros",
    "Velvia 50",
    "Kodak Gold 200",
    "Japanese Air",
    "REALA ACE",
    "ASTIA",
    "Portra 400"
};

static const char *const notes[] =
{
    "Muted, cool shadows",
    "Cool shadows, warm light",
    "Vivid landscapes",
    "Deep monochrome",
    "Rich greens, deep blues",
    "Golden sunlight",
    "Light, airy pastels",
    "Neutral daylight",
    "Soft skin, vivid blues",
    "Warm, gentle portraits"
};

static volatile int active, running, backend, closing;
static volatile unsigned last_draw;
static volatile int step, look, original;
static volatile int cursor, selected, album, switch_album;
static struct semaphore *lock;
static struct fl_screen *published;
static const char *message;
static char current[FL_NAME_SIZE];
static int shown_look, shown_original;
static unsigned started;

enum { BROWSE, PICK_FILM, CONFIRM_COPY, REQUEST_COPY, WRITING_COPY,
       COPY_RESULT };
static volatile int copy_state, can_save, abort_copy;
static volatile unsigned percent, copy_start;
static unsigned copy_seconds;
static const char *copy_error;
static char saved[FL_NAME_SIZE];

static int unavailable(void)
{
    /* The private RCA state is not exported in 7D_206.sym. */
    return ml_shutdown_requested || lv || RECORDING ||
           strcmp(get_display_device_name(), "LCD") != 0;
}

static int stopped(void)
{
    return !active || unavailable() || !gui_menu_shown() ||
           (unsigned)get_ms_clock() - last_draw > 4000u;
}

static int cancelled(void)
{
    return stopped() || step != 0 || switch_album;
}

static int stop_copy(void)
{
    return abort_copy || stopped() || !is_play_mode();
}

static void copy_progress(unsigned value)
{
    percent = value;
    menu_redraw();
}

static void save_copy(const char *dir, const char *name, int style,
                      const struct fl_table *table)
{
    struct fl_job job = { dir, name, style, table, stop_copy, copy_progress,
                          {0} };
    copy_state = WRITING_COPY;
    menu_redraw();
    const char *error = fl_save(&job);
    take_semaphore(lock, 0);
    copy_seconds = ((unsigned)get_ms_clock() - copy_start) / 1000;
    memcpy(saved, job.saved, sizeof(saved));
    copy_error = error;
    copy_state = COPY_RESULT;
    give_semaphore(lock);
    if (active) menu_redraw();
}

static void publish(struct fl_screen *picture, const char *name,
                    const char *status, int style, int before)
{
    take_semaphore(lock, 0);
    can_save = 0;
    published = picture;
    message = status;
    snprintf(current, sizeof(current), "%s", name);
    shown_look = style;
    shown_original = before;
    give_semaphore(lock);
    if (active) menu_redraw();
}

/* Resolve pairs before opening anything. Never open the companion JPG. */
static int choose(const char *dir, char *name, int direction,
                  const char *prefer)
{
    struct fio_file *file = alloc_fio_file();
    if (!file) return 0;
    struct fio_dirent *it = FIO_FindFirstEx(dir, file);
    if (!it || IS_ERROR(it))
    {
        free(file);
        return 0;
    }
    struct fl_choices choices = {0};
    char match[FL_NAME_SIZE] = "";
    unsigned n = 0;
    do
    {
        if (stopped() || (unsigned)get_ms_clock() - started > LIMIT_MS)
        {
            choices.next[0] = choices.wrap[0] = 0;
            break;
        }
        struct file_info item = convert_fio_file_info(file);
        if (!(item.mode & (ATTR_DIRECTORY | ATTR_HIDDEN | ATTR_SYSTEM)) &&
            (!album || fl_is_copy(item.name)))
        {
            /* Returning from the album must still prefer a paired CR2,
             * even if the old selection was a standalone JPG. */
            if (prefer && *prefer && fl_supported(item.name) &&
                !fl_stem_cmp(item.name, prefer))
                fl_prefer(match, item.name, direction);
            fl_consider(&choices, item.name, name, direction);
        }
        if (!(++n % 128)) msleep(10);
    }
    while (FIO_FindNextEx(it, file) == 0);
    FIO_FindClose(it);
    free(file);
    const char *best = fl_selected(&choices);
    memcpy(name, *best && *match ? match : best, FL_NAME_SIZE);
    return name[0] != 0;
}

static int read_chunk(void *file, uint8_t *buffer, unsigned size)
{
    /* A wheel event queues another photo. Finish this decode and close
     * the file first. Exit, shutdown and the read deadline still abort. */
    if (stopped() || (unsigned)get_ms_clock() - started > LIMIT_MS)
        return 0;
    return FIO_ReadFile(file, buffer, size) == (int)size;
}

static int load(const char *dir, const char *name, struct fl_frame *frame)
{
    char path[FIO_MAX_PATH_LENGTH];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    uint32_t size;
    if (FIO_GetFileSize(path, &size) || !size || size > 64u * 1024 * 1024)
        return 0;
    void *workspace = tmp_malloc(fl_workspace_size());
    uint8_t *buffer = fio_malloc(FL_CHUNK);
    int ok = 0;
    if (workspace && buffer && !cancelled())
    {
        FILE *file = FIO_OpenFile(path, O_RDONLY | O_SYNC);
        /* FIO_OpenFile translates failure to NULL. A DryOS handle is
         * opaque, so an odd handle must also reach FIO_CloseFile. */
        if (file)
        {
            struct fl_input input = { file, read_chunk, size, buffer };
            ok = fl_decode(&input, workspace, frame);
            FIO_CloseFile(file);
        }
    }
    if (buffer) fio_free(buffer);
    if (workspace) tmp_free(workspace);
    return ok;
}

/* menu_request_image_backend borrows Canon PLAY behind the ML menu.
 * Closing just our entry leaves that dialog active. Ask ML to close its
 * menu only after all reads, drawing and memory releases have finished.
 * Never send a synthetic PLAY or ERASE event to Canon. */
static void finish_preview(void)
{
    backend = 0;
    if (closing && !unavailable() && gui_menu_shown() &&
        is_menu_entry_selected("Shoot", TITLE))
    {
        gui_stop_menu();
    }
    unsigned start = get_ms_clock();
    while (closing && !unavailable() &&
           (gui_menu_shown() || is_play_mode()) &&
           (unsigned)get_ms_clock() - start < 1500u)
    {
        msleep(20);
    }
    closing = 0;
    running = 0;
    if (gui_menu_shown() && !ml_shutdown_requested) menu_redraw();
}

static void preview_task(void *unused)
{
    struct fl_frame *frame = NULL;
    struct fl_screen *out = NULL;
    struct fl_table *table = NULL;
    char dir[FIO_MAX_PATH_LENGTH], name[FL_NAME_SIZE] = "";
    char loaded[FL_NAME_SIZE] = "";
    char resume[FL_NAME_SIZE] = "";
    int ready = 0, last_style = -1, last_before = -1;
    unsigned wait_start = get_ms_clock();

    while (!backend && !stopped())
    {
        if ((unsigned)get_ms_clock() - wait_start > 5000u)
        {
            publish(NULL, "", "Playback unavailable", 0, 0);
            goto wait_exit;
        }
        msleep(50);
    }
    if (stopped()) goto done;
    snprintf(dir, sizeof(dir), "%s", get_dcim_dir());
    frame = tmp_malloc(sizeof(*frame));
    if (frame) out = tmp_malloc(sizeof(*out));
    if (out) table = tmp_malloc(sizeof(*table));
    if (!frame || !out || !table)
    {
        publish(NULL, "", "Not enough memory", 0, 0);
        goto wait_exit;
    }
    while (!stopped())
    {
        if (copy_state == REQUEST_COPY)
        {
            if (ready && !album && !switch_album && selected &&
                !original && !step && last_style == look &&
                last_before == 0 && !strcmp(loaded, name))
                save_copy(dir, loaded, last_style, table);
            else copy_state = BROWSE;
            continue;
        }
        const char *prefer = NULL;
        if (switch_album)
        {
            /* A switch runs only in the reader task, between file opens.
             * Never reuse a DCIM buffer as an exported photo or vice versa. */
            if (!album) memcpy(resume, name, sizeof(resume));
            album = !album;
            prefer = album ? saved : resume;
            loaded[0] = name[0] = 0;
            ready = 0;
            step = -1;
            switch_album = 0;
        }
        const char *folder = album ? FL_OUTPUT_DIR : dir;
        int direction = step;
        if (direction)
        {
            step = 0;
            started = get_ms_clock();
            publish(NULL, "", "Reading photo...", 0, 0);
            if (!choose(folder, name, direction, prefer))
            {
                ready = 0;
                const char *msg = album ? "No saved JPGs" :
                                  "No JPG or CR2 in current folder";
                publish(NULL, "", msg, 0, 0);
                continue;
            }
            if (cancelled()) continue;
            /* Wrapping a single pair should reuse the decoded CR2. */
            if (strcasecmp(name, loaded))
            {
                loaded[0] = 0;
                ready = 0;
                publish(NULL, name, "Reading photo...", 0, 0);
                if (!load(folder, name, frame))
                {
                    if (!cancelled())
                        publish(NULL, name, "Cannot read preview", 0, 0);
                    continue;
                }
                memcpy(loaded, name, sizeof(loaded));
            }
            ready = 1;
            last_style = -1;
            if (cancelled()) continue;
        }
        int style = look, before = album || original;
        if (ready && (last_style != style || last_before != before))
        {
            /* Withdraw before reusing memory, also on cancellation. */
            publish(NULL, name, before ? "Reading photo..." :
                    "Applying film...", 0, 0);
            if (!fl_preview(frame, out, table, style, before ? 0 : 100,
                            cancelled))
            {
                ready = 0;
                if (!cancelled())
                    publish(NULL, name, "Cannot read preview", 0, 0);
                continue;
            }
            if (!cancelled() && style == look && before == (album || original))
            {
                publish(out, name, NULL, style, before);
                last_style = style;
                last_before = before;
            }
            else last_style = -1;
        }
        msleep(40);
    }
    goto done;

wait_exit:
    while (!stopped()) msleep(100);
done:
    active = 0;
    publish(NULL, "", NULL, 0, 0);
    if (frame) tmp_free(frame);
    if (out) tmp_free(out);
    if (table) tmp_free(table);
    finish_preview();
}

static MENU_SELECT_FUNC(start_preview)
{
    if (running || unavailable() || !gui_menu_shown() ||
        !is_menu_entry_selected("Shoot", TITLE)) return;
    closing = backend = selected = album = switch_album = 0;
    original = 1;
    copy_state = BROWSE;
    can_save = abort_copy = 0;
    step = -1;
    last_draw = get_ms_clock();
    running = active = 1;
    uint32_t id = task_create("filmlab", 0x1d, 0x4000, preview_task, NULL);
    if (!id || (id & 1))
    {
        running = active = 0;
        NotifyBox(2000, "%s", menu_translate("Not enough memory"));
    }
}

static unsigned int keys(unsigned int key)
{
    /* During teardown a second press must not reach the underlying photo.
     * Do not block the shutter, shutdown or unrelated system events. */
    if (running && !active)
    {
        if (key == MODULE_KEY_PLAY || key == MODULE_KEY_TRASH ||
            key == MODULE_KEY_PRESS_SET || key == MODULE_KEY_UNPRESS_SET ||
            key == MODULE_KEY_MENU) return 0;
        return 1;
    }
    if (!active) return 1;
    if (!gui_menu_shown() || unavailable() ||
        !is_menu_entry_selected("Shoot", TITLE))
    {
        active = 0;
        return 1;
    }
    /* Browsing moves only the cursor. The worker sees a new recipe only
     * after SET, and MENU leaves both the recipe and INFO view intact. */
    if (copy_state == PICK_FILM)
    {
        switch (key)
        {
            case MODULE_KEY_PRESS_UP:
            case MODULE_KEY_WHEEL_UP:
            case MODULE_KEY_PRESS_LEFT:
            case MODULE_KEY_WHEEL_LEFT:
                cursor = cursor ? cursor - 1 : FL_COUNT - 1;
                break;
            case MODULE_KEY_PRESS_DOWN:
            case MODULE_KEY_WHEEL_DOWN:
            case MODULE_KEY_PRESS_RIGHT:
            case MODULE_KEY_WHEEL_RIGHT:
                cursor = (cursor + 1) % FL_COUNT;
                break;
            case MODULE_KEY_PRESS_SET:
                look = cursor;
                selected = 1;
                original = 0;
                copy_state = BROWSE;
                break;
            case MODULE_KEY_MENU:
            case MODULE_KEY_PLAY:
            case MODULE_KEY_TRASH:
                copy_state = BROWSE;
                break;
            case MODULE_KEY_INFO:
            case MODULE_KEY_Q:
            case MODULE_KEY_JOY_CENTER:
            case MODULE_KEY_UNPRESS_SET:
            case MODULE_KEY_UNPRESS_UDLR:
                return 0;
            case MODULE_KEY_PRESS_HALFSHUTTER:
            case MODULE_KEY_PRESS_FULLSHUTTER:
            case MODULE_KEY_LV:
                active = 0;
                return 1;
            default:
                return 1;
        }
        menu_redraw();
        return 0;
    }
    if (copy_state != BROWSE)
    {
        switch (key)
        {
            case MODULE_KEY_MENU:
            case MODULE_KEY_PLAY:
            case MODULE_KEY_TRASH:
                if (copy_state == WRITING_COPY ||
                    copy_state == REQUEST_COPY) abort_copy = 1;
                else copy_state = BROWSE;
                break;
            case MODULE_KEY_PRESS_SET:
                if (copy_state == CONFIRM_COPY)
                {
                    percent = 0;
                    copy_start = get_ms_clock();
                    abort_copy = can_save = 0;
                    copy_state = REQUEST_COPY;
                }
                else if (copy_state == COPY_RESULT) copy_state = BROWSE;
                break;
            case MODULE_KEY_PRESS_HALFSHUTTER:
            case MODULE_KEY_PRESS_FULLSHUTTER:
            case MODULE_KEY_LV:
                active = 0;
                return 1;
            case MODULE_KEY_JOY_CENTER:
                if (copy_state == COPY_RESULT && !copy_error)
                {
                    switch_album = 1;
                    copy_state = BROWSE;
                }
                break;
            case MODULE_KEY_UNPRESS_SET:
            case MODULE_KEY_Q:
            case MODULE_KEY_INFO:
            case MODULE_KEY_WHEEL_LEFT:
            case MODULE_KEY_WHEEL_RIGHT:
            case MODULE_KEY_WHEEL_UP:
            case MODULE_KEY_WHEEL_DOWN:
            case MODULE_KEY_PRESS_LEFT:
            case MODULE_KEY_PRESS_RIGHT:
            case MODULE_KEY_PRESS_UP:
            case MODULE_KEY_PRESS_DOWN:
            case MODULE_KEY_UNPRESS_UDLR:
                return 0;
            default:
                return 1;
        }
        menu_redraw();
        return 0;
    }
    switch (key)
    {
        case MODULE_KEY_WHEEL_UP:
        case MODULE_KEY_PRESS_UP:
            step = 1;
            break;
        case MODULE_KEY_WHEEL_DOWN:
        case MODULE_KEY_PRESS_DOWN:
            step = -1;
            break;
        case MODULE_KEY_WHEEL_RIGHT:
        case MODULE_KEY_PRESS_RIGHT:
        case MODULE_KEY_WHEEL_LEFT:
        case MODULE_KEY_PRESS_LEFT:
            if (!album && !switch_album && !step && published)
            {
                cursor = look;
                copy_state = PICK_FILM;
            }
            break;
        case MODULE_KEY_INFO:
            if (!album && selected && !switch_album) original = !original;
            break;
        case MODULE_KEY_JOY_CENTER:
            switch_album = 1;
            break;
        case MODULE_KEY_MENU:
        case MODULE_KEY_PRESS_SET:
        case MODULE_KEY_PLAY:
        case MODULE_KEY_TRASH:
            closing = 1;
            active = 0;
            break;
        case MODULE_KEY_Q:
            if (can_save && !album && !switch_album && !original &&
                selected && !step && shown_look == look)
                copy_state = CONFIRM_COPY;
            break;
        case MODULE_KEY_UNPRESS_SET:
        case MODULE_KEY_UNPRESS_UDLR:
            return 0;
        case MODULE_KEY_PRESS_HALFSHUTTER:
        case MODULE_KEY_PRESS_FULLSHUTTER:
        case MODULE_KEY_LV:
            active = 0;
            return 1;
        default:
            return 1;
    }
    can_save = 0;
    menu_redraw();
    return 0;
}

/* On the 7D, handle_longpress_events runs before module callbacks.
 * A short joystick click in the menu becomes a synthetic SET. Recover
 * it before the portable callback loses the event's FAKE_BTN flag.
 * Keep physical SET and grouped wheel events on the normal path. */
static unsigned int joystick_key(unsigned int raw)
{
    const struct event *event = (const struct event *)raw;
    if (!active || !IS_FAKE(event)) return 1;
    if (event->param == MLEV_JOYSTICK_LONG ||
        module_translate_key(event->param, MODULE_KEY_PORTABLE) ==
        MODULE_KEY_PRESS_SET)
        return keys(MODULE_KEY_JOY_CENTER);
    return 1;
}

static int paint(struct fl_screen *pic)
{
    /* Only paint in the 7D LCD menu image backend, never live view. */
    if (!active || unavailable() || !gui_menu_shown() ||
        !is_play_mode()) return 0;
    struct vram_info v = *get_yuv422_vram();
    if (!v.vram || v.width != 720 || v.height != 480 ||
        v.pitch != 1440 || !pic->width || !pic->height ||
        pic->width > FL_WIDTH || pic->height > FL_HEIGHT) return 0;
    int x = ((720 - pic->width) / 2) & ~1;
    int y = (480 - pic->height) / 2;
    for (unsigned i = 0; i < pic->height; i++)
    {
        if (!(i % 16) && (!active || unavailable() || !is_play_mode() ||
            !gui_menu_shown() || get_yuv422_vram()->vram != v.vram)) return 0;
        memcpy(v.vram + (y + i) * v.pitch + x * 2,
               pic->pairs + i * pic->width / 2, pic->width * 2);
    }
    bmp_fill(COLOR_EMPTY, x, y, pic->width, pic->height);
    return 1;
}

static void draw_picker(void)
{
    int pick = cursor;
    int gold = FONT(FONT_MED, COLOR_YELLOW, COLOR_BLACK);
    bmp_printf(gold, 20, 8, "%s   %02d / %02d", menu_translate("Film list"),
               pick + 1, FL_COUNT);
    for (int i = 0; i < FL_COUNT; i++)
    {
        int y = 48 + i * 39;
        int bg = pick == i ? COLOR_YELLOW : COLOR_BLACK;
        int fg = pick == i ? COLOR_BLACK : COLOR_WHITE;
        int font = FONT(FONT_MED, fg, bg);
        if (i == pick) bmp_fill(bg, 14, y - 5, 692, 35);
        bmp_printf(font, 24, y, "%02d", i + 1);
        bmp_printf(font, 78, y, "%s", menu_translate(looks[i]));
        bmp_printf(font, 354, y, "%s", menu_translate(notes[i]));
        if (selected && look == i) bmp_printf(font, 670, y, "*");
    }
    bmp_printf(FONT_MED, 14, 450, "%s",
               menu_translate("Up/down: browse  SET: apply  MENU: back"));
}

static MENU_UPDATE_FUNC(show_preview)
{
    MENU_SET_ICON(IT_ACTION, 0);
    if (!entry->selected) return;
    if (!info->can_custom_draw || unavailable())
    {
        active = 0;
        MENU_SET_WARNING(MENU_WARN_NOT_WORKING,
                         "Use Shoot on rear LCD outside LiveView.");
        return;
    }
    if (closing)
    {
        info->custom_drawing = CUSTOM_DRAW_THIS_MENU;
        bmp_fill(COLOR_BLACK, 0, 0, 720, 480);
        bmp_printf(FONT_MED, 80, 220, "%s",
                   menu_translate("Closing FilmLab..."));
        return;
    }
    if (!active) return;
    last_draw = get_ms_clock();
    info->custom_drawing = CUSTOM_DRAW_THIS_MENU;
    int ok = (!backend || is_play_mode()) &&
             menu_request_image_backend() && is_play_mode();
    if (backend && !ok)
    {
        active = 0;
        return;
    }
    if (ok) backend = 1;
    bmp_fill(COLOR_BLACK, 0, 0, 720, 480);
    if (take_semaphore_now(lock))
    {
        info->custom_drawing = CUSTOM_DRAW_DO_NOT_DRAW;
        return;
    }
    int state = copy_state;
    if (state == PICK_FILM)
    {
        give_semaphore(lock);
        draw_picker();
        return;
    }
    const char *status = message;
    if (step && current[0] && !published) status = "Switching photo...";
    if (!status && (!published || !ok)) status = "Waiting for playback...";
    if (!status && state != WRITING_COPY && state != REQUEST_COPY &&
        !paint(published)) status = "Playback unavailable";
    can_save = state == BROWSE && selected && !album && !switch_album &&
               !status && !step && !original && !shown_original &&
               shown_look == look;
    if (status)
        bmp_printf(FONT_MED, 80, 220, "%s", menu_translate(status));
    /* The remaining ML tabs are painted after this callback, from x~370. */
    bmp_printf(FONT_MED, 12, 0, "%s", current);
    if (album)
        bmp_printf(FONT_MED, 194, 0, "%s", menu_translate("Saved JPGs"));
    else if (published)
    {
        const char *style = shown_original ? "Original" : looks[shown_look];
        bmp_printf(FONT_MED, 194, 0, "%s", menu_translate(style));
    }
    const char *hint = "L/R: films  Center: copies  SET: exit";
    if (album) hint = "Up/down: copies  Center: sources  SET: exit";
    else if (selected) hint = "L/R: films  INFO: A/B  Center: copies";
    if (can_save)
        hint = "L/R: films  INFO: A/B  Q: save  Center: copies";
    if (state == CONFIRM_COPY)
        hint = "Save new JPG?  SET: save  MENU: back";
    if (state == WRITING_COPY || state == REQUEST_COPY)
    {
        const char *text = abort_copy ? "Cancelling..." : "Saving JPG...";
        unsigned sec = ((unsigned)get_ms_clock() - copy_start) / 1000;
        bmp_printf(FONT_MED, 110, 206, "%s  %d%%   %02d:%02d",
                   menu_translate(text), (int)percent, sec / 60, sec % 60);
        bmp_fill(COLOR_WHITE, 110, 250, 500, 4);
        if (percent) bmp_fill(COLOR_GREEN1, 110, 248, percent * 5, 8);
        hint = "MENU: cancel. Keep card and battery in place.";
    }
    if (state == COPY_RESULT)
    {
        bmp_fill(COLOR_BLACK, 0, 205, 720, 60);
        if (copy_error)
            bmp_printf(FONT_MED, 45, 220, "%s", menu_translate(copy_error));
        else
            bmp_printf(FONT_MED, 45, 220, "%s  FILMLAB/%s   %02d:%02d",
                       menu_translate("Saved"), saved,
                       copy_seconds / 60, copy_seconds % 60);
        hint = copy_error ? "SET: back to preview" :
               "SET: preview  Center: view saved JPG";
    }
    give_semaphore(lock);
    bmp_printf(FONT_MED, 12, 457, "%s", menu_translate(hint));
}

static struct menu_entry film_menu[] =
{
    {
        .name = TITLE,
        .select = start_preview,
        .update = show_preview,
        .help = "Left/right: films. Center: copies. Q then SET: save.",
    }
};

static unsigned int film_init(void)
{
    if (!is_camera("7D", "2.0.6")) return 1;
    lock = create_named_semaphore("filmlab", SEM_CREATE_UNLOCKED);
    if (!lock || IS_ERROR(lock)) return 1;
    menu_add("Shoot", film_menu, COUNT(film_menu));
    return 0;
}

static unsigned int film_deinit(void)
{
    active = 0;
    if (running) return 1;
    menu_remove("Shoot", film_menu, COUNT(film_menu));
    return 0;
}

MODULE_INFO_START()
    MODULE_INIT(film_init)
    MODULE_DEINIT(film_deinit)
MODULE_INFO_END()

MODULE_CBRS_START()
    MODULE_CBR(CBR_KEYPRESS_RAW, joystick_key, 0)
    MODULE_CBR(CBR_KEYPRESS, keys, 0)
MODULE_CBRS_END()
