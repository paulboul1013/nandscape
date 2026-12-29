# 模擬器

用 C 寫的 RV32IM 模擬器。目前是第 1 階段：載入 binary、執行指令。架構說明見 [docs/emulator.md](../docs/emulator.md)。

已實作專案規劃的 48 條指令，包含 RV32I 的 40 條與 M 擴充的 8 條。

| 檔案 | 內容 |
| --- | --- |
| `src/cpu.c` | 取指、解碼、執行 |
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

## 測試結果

完整測試預期印出 `PASS 48   TODO 0   FAIL 0`。可用 `make test I=mulhsu` 單獨檢查一條指令。

- `PASS`：寫對了。
- `TODO`：該指令的所有測試都回傳 `STEP_ILLEGAL`。
- `FAIL`：結果不對，下面會列出輸入，以及預期值（`want`）和實際值（`got`）。

如果測試中途當掉，最後印出的指令名稱就是出問題的那條。

## 實作進度

1. **`blt`、`jal`（已完成）**。執行 `./emu programs/sum.bin` 應該印出 `a0 = 55`。
2. **減法與控制流程（已完成）**。包含 `sub`、`bne`、`bge`、`bltu`、`bgeu`、`jalr` 和 `auipc`。
3. **邏輯、位移、比較（已完成）**。暫存器版和立即數版各 8 條。
4. **記憶體讀寫（已完成）**。包含 `lb`、`lbu`、`lh`、`lhu`、`sb` 和 `sh`。
5. **乘除法（已完成）**。包含 `mul`、`mulh`、`mulhsu`、`mulhu`、`div`、`divu`、`rem` 和 `remu`。

## 常見的錯誤

- `a`、`b`、`imm` 都是無號數。有號比較和 `sra` 要先轉成 `(int32_t)`。
- 在 C 裡，32 位元的數不能位移 32 位以上，所以位移量只取低 5 位。
- `jal`、`jalr` 存進 `rd` 的是 `c->pc + 4`；跳轉目標要寫進 `next`，不是 `c->pc`。
- 整數除以 0 或用 32 位有號數計算 -2³¹ ÷ -1 在 C 中屬於未定義行為。模擬器先檢查除數，再以 64 位執行有號除法和餘數運算。RISC-V 規定的結果見 [乘除法](../docs/riscv-instructions.md#乘除法m-擴充)。
