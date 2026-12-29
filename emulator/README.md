# 模擬器

用 C 寫的 RV32IM 模擬器。目前是第 1 階段：載入 binary、執行指令。架構說明見 [docs/emulator.md](../docs/emulator.md)。

主迴圈、記憶體、載入程式和測試已經寫好。48 條指令中，9 條是寫好的示範，其餘 39 條在 [src/cpu.c](src/cpu.c) 裡標成 `TODO`，等著填。

| 檔案 | 內容 |
| --- | --- |
| `src/cpu.c` | 取指、解碼、執行。**只需要改這個檔案** |
| `src/bus.c` | RAM，依位址讀寫 |
| `src/main.c` | 載入程式，執行到 `ecall` 為止，印出暫存器 |
| `tests/test_cpu.c` | 逐條指令的測試 |
| `programs/sum.s` | 1 加到 10 的程式，`sum.bin` 是組譯好的結果 |

## 編譯和執行

在 WSL（Ubuntu）先安裝一次工具：

```sh
sudo apt update
sudo apt install build-essential
```

之後在 `emulator` 目錄下：

```sh
make test                  # 測全部指令
make test I=sub            # 只測 sub
make                       # 編譯模擬器
./emu programs/sum.bin     # 執行程式
./emu -t programs/sum.bin  # 執行時印出每一條指令
```

## 填一條指令的步驟

1. 在 `src/cpu.c` 找到那條指令的 `TODO`，看同一個 `switch` 裡的示範怎麼寫。
2. 把 `TODO` 那一行換成 `case`，記得加 `break`。
3. 執行 `make test I=指令名稱`。

測試結果有三種：

- `PASS`：寫對了。
- `TODO`：還沒填。
- `FAIL`：結果不對，下面會列出輸入，以及預期值（`want`）和實際值（`got`）。

如果測試中途當掉，最後印出的指令名稱就是出問題的那條。

## 建議順序

1. **`blt`、`jal`**：示範的 `beq` 和 `imm_b` 可以參考。完成後，`./emu programs/sum.bin` 應該印出 `a0 = 55`。
2. **`sub`**，其他分支 `bne` `bge` `bltu` `bgeu`，以及 `jalr` `auipc`。
3. **邏輯、位移、比較**：先寫暫存器版，再寫常數版。
4. **`lb` `lbu` `lh` `lhu` `sb` `sh`**
5. **乘除法 8 條**

## 常見的錯誤

- `a`、`b`、`imm` 都是無號數。有號比較和 `sra` 要先轉成 `(int32_t)`。
- 在 C 裡，32 位元的數不能位移 32 位以上，所以位移量只取低 5 位。
- `jal`、`jalr` 存進 `rd` 的是 `c->pc + 4`；跳轉目標要寫進 `next`，不是 `c->pc`。
- 在 C 裡除以 0，或計算 -2³¹ ÷ -1，程式會直接當掉。RISC-V 規定的結果見 [乘除法](../docs/riscv-instructions.md#乘除法m-擴充)。
