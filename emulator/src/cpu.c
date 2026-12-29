#include "cpu.h"

#include "bus.h"

void cpu_init(Cpu *c) {
    *c = (Cpu){.pc = RAM_BASE};
}

// ---------------------------------------------------------------------------
// 取出指令裡的常數
//
// 正負號永遠在 inst 的第 31 位。(int32_t)inst >> n 會用正負號填滿左邊，
// 也就是符號擴展；inst >> n（無號）則是補 0。
// 回傳 uint32_t 是因為負數以補數存放，直接相加就會得到正確結果。
// ---------------------------------------------------------------------------

static uint32_t imm_i(uint32_t inst) {
    return (uint32_t)((int32_t)inst >> 20);
}

static uint32_t imm_s(uint32_t inst) {
    return ((uint32_t)((int32_t)inst >> 25) << 5)  // imm[11:5]，含正負號
         | ((inst >> 7) & 0x1f);                   // imm[4:0]
}

static uint32_t imm_b(uint32_t inst) {
    return ((uint32_t)((int32_t)inst >> 31) << 12)  // imm[12]，含正負號
         | (((inst >> 7) & 0x1) << 11)              // imm[11]
         | (((inst >> 25) & 0x3f) << 5)             // imm[10:5]
         | (((inst >> 8) & 0xf) << 1);              // imm[4:1]，imm[0] 是 0
}

static uint32_t imm_u(uint32_t inst) {
    return inst & 0xfffff000;
}

static uint32_t imm_j(uint32_t inst) {
    return ((uint32_t)((int32_t)inst >> 31) << 20)  // imm[20]，含符號擴展
         | (inst & 0x000ff000)                       // imm[19:12]
         | (((inst >> 20) & 0x1) << 11)              // imm[11]
         | (((inst >> 21) & 0x3ff) << 1);            // imm[10:1]，imm[0] 是 0
}

// ---------------------------------------------------------------------------
// 執行一條指令
// ---------------------------------------------------------------------------

StepResult cpu_step(Cpu *c) {
    // 取指
    uint32_t inst;
    if (c->pc % 4 != 0 || !bus_read(c->pc, 4, &inst)) return STEP_BUS_ERROR;

    // 解碼：這些欄位的位置在每種格式都一樣
    uint32_t op = inst & 0x7f;
    uint32_t rd = (inst >> 7) & 31;
    uint32_t f3 = (inst >> 12) & 7;
    uint32_t rs1 = (inst >> 15) & 31;
    uint32_t rs2 = (inst >> 20) & 31;
    uint32_t f7 = inst >> 25;

    // 先把來源暫存器讀出來。a、b 是無號數，要當有號數時寫 (int32_t)a
    uint32_t a = c->x[rs1];
    uint32_t b = c->x[rs2];
    uint32_t next = c->pc + 4;  // 分支和跳轉改這個變數，不要直接改 c->pc

    // 執行
    switch (op) {
    case 0x33:  // 暫存器版運算：rd = a 和 b 的運算結果
        switch (f7) {
        case 0x00:
            switch (f3) {
            case 0: c->x[rd] = a + b; break;  // add（示範）
            case 1: c->x[rd] = a << (b & 31); break;  // sll
            case 2: c->x[rd] = (int32_t)a < (int32_t)b; break;  // slt
            case 3: c->x[rd] = a < b; break;  // sltu
            case 4: c->x[rd] = a ^ b; break;  // xor
            case 5: c->x[rd] = a >> (b & 31); break;  // srl
            case 6: c->x[rd] = a | b; break;  // or
            case 7: c->x[rd] = a & b; break;  // and
            default: return STEP_ILLEGAL;
            }
            break;
        case 0x20:
            switch (f3) {
            case 0: c->x[rd] = a - b; break;  // sub
            case 5: c->x[rd] = (int32_t)a >> (b & 31); break;  // sra
            default: return STEP_ILLEGAL;
            }
            break;
        case 0x01:  // M 擴充
            switch (f3) {
            case 0: c->x[rd] = a * b; break;  // mul
            case 1: {  // mulh
                int64_t product = (int64_t)(int32_t)a * (int32_t)b;
                c->x[rd] = (uint64_t)product >> 32;
                break;
            }
            case 2: {  // mulhsu，只有 rs1 視為有號數
                int64_t product = (int64_t)(int32_t)a * b;
                c->x[rd] = (uint64_t)product >> 32;
                break;
            }
            case 3: c->x[rd] = ((uint64_t)a * b) >> 32; break;  // mulhu

            // 有號除法和餘數先擴展到 64 位，讓 INT32_MIN / -1 可表示。
            // 除數為 0 時，商全為 1，餘數等於被除數。
            case 4:  // div
                c->x[rd] = b ? (uint32_t)((int64_t)(int32_t)a / (int32_t)b) : UINT32_MAX;
                break;
            case 5: c->x[rd] = b ? a / b : UINT32_MAX; break;  // divu
            case 6:  // rem
                c->x[rd] = b ? (uint32_t)((int64_t)(int32_t)a % (int32_t)b) : a;
                break;
            case 7: c->x[rd] = b ? a % b : a; break;  // remu
            default: return STEP_ILLEGAL;
            }
            break;
        default: return STEP_ILLEGAL;
        }
        break;

    case 0x13: {  // 常數版運算：rd = a 和 imm 的運算結果
        uint32_t imm = imm_i(inst);
        switch (f3) {
        case 0: c->x[rd] = a + imm; break;  // addi（示範）
        case 1:  // slli，位移量取自指令的 rs2 欄位
            if (f7 != 0) return STEP_ILLEGAL;
            c->x[rd] = a << rs2;
            break;
        case 2: c->x[rd] = (int32_t)a < (int32_t)imm; break;  // slti
        case 3: c->x[rd] = a < imm; break;  // sltiu，imm 已符號擴展
        case 4: c->x[rd] = a ^ imm; break;  // xori
        case 5:
            switch (f7) {
            case 0x00: c->x[rd] = a >> rs2; break;  // srli
            case 0x20: c->x[rd] = (int32_t)a >> rs2; break;  // srai
            default: return STEP_ILLEGAL;
            }
            break;
        case 6: c->x[rd] = a | imm; break;  // ori
        case 7: c->x[rd] = a & imm; break;  // andi
        default: return STEP_ILLEGAL;
        }
        break;
    }

    case 0x03: {  // 讀記憶體：rd = memory[a + imm]
        uint32_t addr = a + imm_i(inst);
        uint32_t value;
        switch (f3) {
        case 0:  // lb
        case 4:  // lbu
            if (!bus_read(addr, 1, &value)) return STEP_BUS_ERROR;
            if (f3 == 0) value = (uint32_t)(int8_t)value;
            break;
        case 1:  // lh
        case 5:  // lhu
            if (!bus_read(addr, 2, &value)) return STEP_BUS_ERROR;
            if (f3 == 1) value = (uint32_t)(int16_t)value;
            break;
        case 2:  // lw
            if (!bus_read(addr, 4, &value)) return STEP_BUS_ERROR;
            break;
        default: return STEP_ILLEGAL;
        }
        c->x[rd] = value;
        break;
    }

    case 0x23: {  // 寫記憶體：memory[a + imm] = b
        uint32_t addr = a + imm_s(inst);
        uint32_t size;
        switch (f3) {
        case 0: size = 1; break;  // sb
        case 1: size = 2; break;  // sh
        case 2: size = 4; break;  // sw
        default: return STEP_ILLEGAL;
        }
        if (!bus_write(addr, size, b)) return STEP_BUS_ERROR;
        break;
    }

    case 0x63: {  // 條件分支：條件成立就跳到 pc + imm
        uint32_t target = c->pc + imm_b(inst);
        switch (f3) {
        case 0: if (a == b) next = target; break;  // beq（示範）
        case 1: if (a != b) next = target; break;  // bne
        case 4: if ((int32_t)a < (int32_t)b) next = target; break;  // blt
        case 5: if ((int32_t)a >= (int32_t)b) next = target; break;  // bge
        case 6: if (a < b) next = target; break;  // bltu
        case 7: if (a >= b) next = target; break;  // bgeu
        default: return STEP_ILLEGAL;
        }
        break;
    }

    case 0x37:  // lui（示範）
        c->x[rd] = imm_u(inst);
        break;

    case 0x17:  // auipc
        c->x[rd] = c->pc + imm_u(inst);
        break;

    case 0x6f:  // jal
        c->x[rd] = c->pc + 4;
        next = c->pc + imm_j(inst);
        break;

    case 0x67:  // jalr
        if (f3 != 0) return STEP_ILLEGAL;
        next = (a + imm_i(inst)) & ~1u;
        c->x[rd] = c->pc + 4;
        break;

    case 0x0f:  // fence：單核心而且照順序執行，不用做事
        if (f3 != 0) return STEP_ILLEGAL;
        break;

    case 0x73:  // 系統指令，整條比對
        if (inst == 0x00000073) return STEP_ECALL;
        if (inst == 0x00100073) return STEP_EBREAK;
        return STEP_ILLEGAL;

    default:
        return STEP_ILLEGAL;
    }

    c->x[0] = 0;  // x0 永遠是 0，就算剛才有指令寫它
    c->pc = next;
    return STEP_OK;
}
