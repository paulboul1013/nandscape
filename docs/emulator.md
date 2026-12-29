# 自製模擬器架構

最後更新：2026-12-29

> 狀態：語言**已決定**用 C，第 1 階段**已決定**採用「先搭好骨架，指令由使用者填」（2026-12-29）。其餘階段仍是**提議中**。
>
> 第 1 階段的程式在 [emulator/](../emulator/)，正在填指令。

模擬器是一個普通程式：用變數代表暫存器，用陣列代表記憶體，再用迴圈一條一條執行指令。它只模擬指令的**結果**，不模擬電路，所以比 Verilator 快很多，適合日常開發。它和 Verilator、QEMU 的分工見 [cpu-architecture.md](cpu-architecture.md#模擬器)。

## 整體架構

```
程式檔 → Loader → ┌──────────────────────┐
                  │ CPU：pc、x[32]、CSR  │
                  │ 取指 → 解碼 → 執行   │
                  └─────────┬────────────┘
                       Bus（看位址分配）
              ┌─────────┬───┴─────┬──────────┐
             RAM      UART      Timer     virtio
                     （終端機）  （中斷） （磁碟、網路、畫面）
```

## CPU 狀態和主迴圈

以下是簡化的示意，實際程式見 [cpu.c](../emulator/src/cpu.c)。

```c
typedef struct {
    uint32_t pc;
    uint32_t x[32];
} Cpu;

void step(Cpu *c) {
    uint32_t inst = bus_read32(c->pc);      // 取指
    uint32_t op  = inst & 0x7f;             // 解碼
    uint32_t rd  = (inst >> 7)  & 31;
    uint32_t f3  = (inst >> 12) & 7;
    uint32_t rs1 = (inst >> 15) & 31;
    uint32_t next = c->pc + 4;

    switch (op) {                           // 執行
    case 0x13: {                            // addi 這一類
        int32_t imm = (int32_t)inst >> 20;  // 符號擴展
        if (f3 == 0) c->x[rd] = c->x[rs1] + imm;
        break;
    }
    // ... 其他 opcode
    }
    c->x[0] = 0;                            // x0 永遠是 0
    c->pc = next;                           // 分支和跳轉會改 next
}
```

CPU 的核心就是這個 `switch`，RV32IM 的 48 條指令都是往裡面加 case。各指令的編碼見 [riscv-instructions.md](riscv-instructions.md#指令編碼)。

## Bus：用位址決定找誰

以下是簡化的示意。目前 [bus.c](../emulator/src/bus.c) 只有 RAM，而且用一個 `bus_read(addr, size, &value)` 處理 1、2、4 bytes，位址錯誤時回傳 `false`。

```c
uint32_t bus_read32(uint32_t addr) {
    if (addr >= 0x80000000) return ram_read32(addr - 0x80000000);
    if (addr >= 0x10000000 && addr < 0x10000100) return uart_read(addr);
    // ... timer、virtio，都不符合就回報錯誤
}
```

程式往 `0x10000000` 寫一個字元，UART 就把它印到終端機。這種用讀寫位址來操作周邊的做法叫 **MMIO**。實作時，`ram_read32` 還要檢查位址有沒有超出 RAM 大小。

位址比照 QEMU 的 `virt` 機器，同一個 kernel 就能兩邊跑：

| 起始位址 | 裝置 |
| --- | --- |
| `0x02000000` | CLINT（timer） |
| `0x0C000000` | PLIC（周邊中斷控制器） |
| `0x10000000` | UART |
| `0x10001000` | virtio，共 8 個，每個間隔 `0x1000` |
| `0x80000000` | RAM |

## 分階段實現

1. **能跑指令**：RAM、載入 binary、RV32IM，跑出 1 加到 10 等於 55。
2. **能印字**：加上 UART 和 ELF 載入，印出 Hello World。
3. **能驗證**：通過官方 `riscv-tests`，並輸出每條指令的執行紀錄，和 QEMU、Verilator 比對。
4. **能跑 kernel**：CSR、例外、timer 中斷、Sv32 分頁。
5. **能跑瀏覽器**：virtio 磁碟、網路、鍵盤和畫面。

## 待決問題

第 2 階段以後的架構和順序是否照上面進行？
