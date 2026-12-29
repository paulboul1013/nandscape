#ifndef CPU_H
#define CPU_H

#include <stdint.h>

typedef struct {
    uint32_t pc;
    uint32_t x[32];
} Cpu;

typedef enum {
    STEP_OK,         // 正常執行完一條
    STEP_ECALL,      // 遇到 ecall，第 1 階段用它表示程式結束
    STEP_EBREAK,     // 遇到 ebreak
    STEP_ILLEGAL,    // 不認得的指令，包括還沒填的指令
    STEP_BUS_ERROR,  // 讀寫了沒有裝置的位址
} StepResult;

void cpu_init(Cpu *c);

// 執行一條指令。結果不是 STEP_OK 時，pc 停在這條指令上。
StepResult cpu_step(Cpu *c);

#endif
