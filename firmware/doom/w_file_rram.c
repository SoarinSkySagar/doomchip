// WAD backend that serves the IWAD embedded in the firmware image (RRAM).
// `mapped` is set, so the engine reads lumps straight out of RRAM with no copy.

#include <string.h>
#include "w_file.h"

extern const unsigned char _binary_doom1_wad_start[];
extern const unsigned char _binary_doom1_wad_end[];

extern wad_file_class_t stdc_wad_file;  // name kept: w_file.c refers to it
static wad_file_t the_wad;

static wad_file_t *rram_open(char *path)
{
    (void)path;
    the_wad.file_class = &stdc_wad_file;
    the_wad.mapped = (byte *)_binary_doom1_wad_start;
    the_wad.length = (unsigned int)(_binary_doom1_wad_end - _binary_doom1_wad_start);
    return &the_wad;
}

static void rram_close(wad_file_t *file) { (void)file; }

static size_t rram_read(wad_file_t *file, unsigned int offset, void *buffer, size_t len)
{
    if (offset >= file->length) return 0;
    if (len > file->length - offset) len = file->length - offset;
    memcpy(buffer, file->mapped + offset, len);
    return len;
}

wad_file_class_t stdc_wad_file = { rram_open, rram_close, rram_read };
