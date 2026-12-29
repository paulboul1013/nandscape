#include "bus.h"

#include <stdio.h>
#include <stdlib.h>

static uint8_t *ram;

bool bus_init(void) {
    ram = calloc(RAM_SIZE, 1);
    return ram != NULL;
}

void bus_free(void) {
    free(ram);
    ram = NULL;
}

// 整段 [addr, addr + size) 都要在 RAM 裡。
// 先減再比，避免 addr + size 超過 32 位元而繞回 0。
static bool in_ram(uint32_t addr, uint32_t size) {
    return addr >= RAM_BASE && addr - RAM_BASE <= RAM_SIZE - size;
}

// RISC-V 是 little-endian：最低的 byte 放在最小的位址。
bool bus_read(uint32_t addr, uint32_t size, uint32_t *value) {
    if (!in_ram(addr, size)) return false;

    const uint8_t *p = ram + (addr - RAM_BASE);
    uint32_t v = 0;
    for (uint32_t i = 0; i < size; i++) v |= (uint32_t)p[i] << (8 * i);
    *value = v;
    return true;
}

bool bus_write(uint32_t addr, uint32_t size, uint32_t value) {
    if (!in_ram(addr, size)) return false;

    uint8_t *p = ram + (addr - RAM_BASE);
    for (uint32_t i = 0; i < size; i++) p[i] = (uint8_t)(value >> (8 * i));
    return true;
}

bool bus_load_file(const char *path) {
    FILE *f = fopen(path, "rb");  // b：當成二進位檔讀
    if (!f) {
        fprintf(stderr, "cannot open %s\n", path);
        return false;
    }
    size_t n = fread(ram, 1, RAM_SIZE, f);
    bool too_big = n == RAM_SIZE && fgetc(f) != EOF;
    bool failed = ferror(f) != 0;
    fclose(f);

    if (failed) fprintf(stderr, "cannot read %s\n", path);
    else if (n == 0) fprintf(stderr, "%s is empty\n", path);
    else if (too_big) fprintf(stderr, "%s does not fit in RAM\n", path);
    return !failed && n > 0 && !too_big;
}
