#ifndef BUS_H
#define BUS_H

#include <stdbool.h>
#include <stdint.h>

#define RAM_BASE 0x80000000u            // RAM 起始位址，和 QEMU virt 相同
#define RAM_SIZE (16u * 1024u * 1024u)  // 16 MiB，之後不夠再加大

bool bus_init(void);
void bus_free(void);

// 從 addr 讀或寫 size 個 byte（1、2 或 4）。
// 讀到的值放在 *value 的低位，高位補 0；要不要做符號擴展由 CPU 決定。
// 位址沒有對應的裝置時回傳 false。
bool bus_read(uint32_t addr, uint32_t size, uint32_t *value);
bool bus_write(uint32_t addr, uint32_t size, uint32_t value);

// 把整個檔案原封不動放到 RAM 開頭。
bool bus_load_file(const char *path);

#endif
