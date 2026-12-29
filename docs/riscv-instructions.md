# RV32I 基本指令

最後更新：2026-12-29

RV32I 共有 40 條指令，其中 37 條是運算、記憶體和跳轉，建議在執行 C 程式前全部完成。標 ⭐ 的 13 條建議先做，足以執行迴圈、陣列和函式呼叫。

## 暫存器

共 32 個，每個 32 位元。

| 名稱 | 用途 |
| --- | --- |
| `zero` | 永遠是 0 |
| `ra` | 返回位址 |
| `sp` | 堆疊指標 |
| `gp`、`tp` | 全域資料指標、執行緒指標，一般程式不要改動 |
| `a0`–`a7` | 函式參數，回傳值放 `a0` |
| `t0`–`t6` | 暫存，呼叫函式後可能被改掉 |
| `s0`–`s11` | 函式若使用，返回前要還原 |

## 運算

目的暫存器寫在最前面。

```asm
add  t0, t1, t2    # t0 = t1 + t2
addi t0, t1, -5    # t0 = t1 - 5，常數範圍 -2048～2047
slli t0, t1, 2     # t0 = t1 << 2，也就是乘 4
slt  t0, t1, t2    # t1 < t2 則 t0 = 1，否則 0（有號）
```

- 暫存器版：⭐`add` ⭐`sub` ⭐`and` ⭐`or` `xor` `sll` `srl` `sra` `slt` `sltu`
- 常數版：⭐`addi` `andi` `ori` `xori` `slli` `srli` `srai` `slti` `sltiu`
- 沒有 `subi`，加負數即可。

## 記憶體

只有這類指令能讀寫記憶體。

```asm
lw t0, 8(sp)       # t0 = memory[sp + 8]
sw t0, 8(sp)       # memory[sp + 8] = t0
```

- 讀：⭐`lw` `lh` `lhu` `lb` `lbu`
- 寫：⭐`sw` `sh` `sb`

## 條件分支

```asm
beq t0, t1, label  # 相等就跳
blt t0, t1, label  # t0 < t1 就跳（有號）
```

- ⭐`beq` ⭐`bne` ⭐`blt` `bge` `bltu` `bgeu`

## 跳轉與大常數

```asm
jal  ra, func        # 呼叫函式，返回位址存進 ra
jalr zero, 0(ra)     # 從函式返回
lui  t0, 0x12345     # t0 = 0x12345000
addi t0, t0, 0x678   # t0 = 0x12345678
```

- ⭐`jal` ⭐`jalr` ⭐`lui` `auipc`（PC 加上大常數，用來算位址）

## 系統

- `ecall`：呼叫 kernel
- `ebreak`：除錯中斷
- `fence`：記憶體順序，簡單的單核心 CPU 可先當成不做事

## 偽指令

`li`、`la`、`mv`、`j`、`call`、`ret` 由 assembler 翻成真正的指令，CPU 不必支援。例如 `mv a0, t0` 就是 `addi a0, t0, 0`。

## 範例

### 1 加到 10

```asm
    li   a0, 0           # sum = 0
    li   t0, 1           # i = 1
    li   t1, 10
loop:
    blt  t1, t0, done    # 10 < i 就結束
    add  a0, a0, t0      # sum += i
    addi t0, t0, 1       # i++
    j    loop
done:                    # a0 = 55
```

### 陣列加總函式

```asm
# int sum(int *p, int n)，a0 = p，a1 = n
sum:
    li   t0, 0
next:
    beq  a1, zero, end
    lw   t1, 0(a0)       # 讀 *p
    add  t0, t0, t1
    addi a0, a0, 4       # int 佔 4 bytes
    addi a1, a1, -1
    j    next
end:
    mv   a0, t0          # 回傳值放 a0
    ret
```

### 呼叫函式前先保存 `ra`

```asm
.text
main:
    addi sp, sp, -16
    sw   ra, 12(sp)      # call 會覆蓋 ra，先存起來
    la   a0, nums
    li   a1, 3
    call sum             # a0 = 60
    lw   ra, 12(sp)
    addi sp, sp, 16
    ret
.data
nums: .word 10, 20, 30
```

## 之後再加

乘除法（M 擴充，提議中）和 CSR 指令，等這批指令通過測試後再加。
