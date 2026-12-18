/* Windows adapter. The portable engine itself uses no OS APIs. */
#include <stddef.h>
#include "film.h"

__declspec(dllexport)
int render(const uint8_t *src, int src_step, uint8_t *dst, int dst_step,
           int width, int height, int look, int strength, int ev, int grain)
{
    struct fl_table table;
    if (!src || !dst || width <= 0 || height <= 0 ||
        fl_build(&table, look, strength, ev, grain))
    {
        return -1;
    }
    for (int y = 0; y < height; y++)
    {
        fl_row(&table, src + (ptrdiff_t)y * src_step,
               dst + (ptrdiff_t)y * dst_step, 0, y, width, 1);
    }
    return 0;
}
