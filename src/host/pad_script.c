#include "host/pad_script.h"
#include "host/dc_wire.h"

#include <stdio.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static int number(char **cursor, int base, unsigned *value)
{
    char *p = *cursor, *end;
    while (isspace((unsigned char)*p)) ++p;
    if (*p == '-' || *p == '+' || !*p) return 0;
    errno = 0;
    unsigned long parsed = strtoul(p, &end, base);
    if (p == end || errno || parsed > UINT_MAX || (*end && !isspace((unsigned char)*end))) return 0;
    *cursor = end;
    *value = (unsigned)parsed;
    return 1;
}

void vf3_pad_script_close(vf3_pad_script *script)
{
    free(script->ranges);
    memset(script, 0, sizeof *script);
}

int vf3_pad_script_load(vf3_pad_script *script, const char *path)
{
    FILE *file = fopen(path, "r");
    char line[256];
    unsigned line_no = 0;
    memset(script, 0, sizeof *script);
    if (!file) { fprintf(stderr, "vf3sdl: cannot open pad script %s\n", path); return 0; }
    while (fgets(line, sizeof line, file)) {
        unsigned first, end, pressed;
        char *p = line;
        ++line_no;
        while (isspace((unsigned char)*p)) ++p;
        if (*p == '#' || !*p) continue;
        if (!strchr(line, '\n') && !feof(file)) goto invalid;
        if (!number(&p, 10, &first) || !number(&p, 10, &end) || !number(&p, 16, &pressed)) goto invalid;
        while (isspace((unsigned char)*p)) ++p;
        if (*p ||
            first == 0 || first >= end || pressed > 0xffffu ||
            (script->count && script->ranges[script->count - 1].end > first)) goto invalid;
        vf3_pad_range *ranges = realloc(script->ranges, (script->count + 1) * sizeof *ranges);
        if (!ranges) goto invalid;
        script->ranges = ranges;
        script->ranges[script->count++] = (vf3_pad_range){first, end, (uint16_t)pressed};
    }
    if (ferror(file) || !script->count) goto invalid;
    fclose(file);
    return 1;
invalid:
    fprintf(stderr, "vf3sdl: invalid pad script %s at line %u\n", path, line_no);
    fclose(file);
    vf3_pad_script_close(script);
    return 0;
}

uint16_t vf3_pad_script_buttons(uint16_t buttons, void *context)
{
    vf3_pad_script *script = context;
    (void)buttons;
    ++script->poll;
    while (script->current < script->count && script->poll >= script->ranges[script->current].end)
        ++script->current;
    if (script->current < script->count && script->poll >= script->ranges[script->current].first)
        return vf3_dc_wire_buttons(script->ranges[script->current].pressed);
    return 0xffffu;
}
