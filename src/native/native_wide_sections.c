/*
 * native_wide_sections.c - the Hor+ sections after a save state's machine
 * (native/native_wide_sections.h). Each section is 8 bytes of magic, a 32-bit
 * size and that many bytes; its owner writes and checks its own. Owns no
 * setting.
 */
#include "native/native_wide_sections.h"

#include "native/native_wide_objects.h"
#include "native/native_wide_residents.h"
#include "native/native_wide_watch.h"

#include <string.h>

#define HEAD 12

typedef struct {
    const uint8_t *watch, *residents, *objects;
    size_t watch_size, residents_size, objects_size;
} Parts;

/* The section at in, when it has this magic: its whole size, else 0. */
static size_t section(const uint8_t *in, size_t size, const char *magic)
{
    if (size < HEAD || memcmp(in, magic, 8)) {
        return 0;
    }
    uint32_t body;
    memcpy(&body, in + 8, sizeof body);
    return body <= size - HEAD ? HEAD + body : 0;
}

static bool split(const uint8_t *in, size_t size, Parts *p)
{
    memset(p, 0, sizeof *p);
    size_t n = section(in, size, NW_WATCH_MAGIC);
    if (n) {
        p->watch = in;
        p->watch_size = n;
        in += n;
        size -= n;
    }
    n = section(in, size, NW_RESIDENTS_MAGIC);
    if (n) {
        p->residents = in;
        p->residents_size = n;
        in += n;
        size -= n;
    }
    n = section(in, size, NW_OBJECTS_MAGIC);
    if (n) {
        p->objects = in;
        p->objects_size = n;
        size -= n;
    }
    return size == 0;
}

size_t nw_sections_save(uint8_t *out, size_t cap)
{
    size_t watch = nw_watch_save_section(NULL, 0), residents = nw_residents_save_section(NULL, 0),
           objects = nw_objects_save_section(NULL, 0);
    if (out && cap >= watch + residents + objects) {
        nw_watch_save_section(out, watch);
        nw_residents_save_section(out + watch, residents);
        nw_objects_save_section(out + watch + residents, objects);
    }
    return watch + residents + objects;
}

bool nw_sections_fit(const uint8_t *in, size_t size)
{
    Parts p;
    return split(in, size, &p) && (!p.watch || nw_watch_section_fits(p.watch, p.watch_size)) &&
           (!p.residents || nw_residents_section_fits(p.residents, p.residents_size)) &&
           (!p.objects || nw_objects_section_fits(p.objects, p.objects_size));
}

void nw_sections_load(const uint8_t *in, size_t size)
{
    Parts p;
    if (!split(in, size, &p)) {
        memset(&p, 0, sizeof p);
    }
    nw_watch_load_section(p.watch, p.watch_size);
    nw_residents_load_section(p.residents, p.residents_size);
    nw_objects_load_section(p.objects, p.objects_size);
}
