// 逐條指令的測試。用法：./test_cpu [指令名稱]
//
// 每個測試的做法：設好暫存器和記憶體，執行一條指令，再檢查整個 CPU 的狀態。
// 測試一律用 x5 當目的，x6、x7 當來源。指令的機器碼由 LLVM 組譯器產生。

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "bus.h"
#include "cpu.h"

#define PC 0x80000400u      // 被測指令的位址
#define DATA 0x80001000u    // 讀寫記憶體測試用的位址
#define X5 0x80000100u      // x5 的初始值，指令沒寫 x5 時應該維持不變
#define MEMORY 0x81ff7f80u  // DATA 的初始值，由低到高的 byte 是 80 7f ff 81

typedef struct {
    const char *name, *text;
    uint32_t inst, x6, x7;            // 輸入
    StepResult result;                // 以下是預期結果
    uint32_t x5, pc, memory;
} Case;

// 運算：看 x5
#define ALU(name, text, inst, x6, x7, want) \
    {name, text, inst, x6, x7, STEP_OK, want, PC + 4, MEMORY}
// 讀記憶體：看 x5
#define LOAD ALU
// 寫記憶體：看記憶體
#define STORE(name, text, inst, x6, x7, want) \
    {name, text, inst, x6, x7, STEP_OK, X5, PC + 4, want}
// 分支和跳轉：看 x5（返回位址）和 pc
#define JUMP(name, text, inst, x6, x7, want_x5, want_pc) \
    {name, text, inst, x6, x7, STEP_OK, want_x5, want_pc, MEMORY}
// 會停下來的指令：狀態都不變
#define STOP(name, text, inst, x6, x7, want) \
    {name, text, inst, x6, x7, want, X5, PC, MEMORY}

// 欄位依序是：指令名稱、組合語言、機器碼、x6、x7、預期結果
static const Case cases[] = {
    // 示範，已經寫好
    ALU("add", "add x5, x6, x7", 0x007302b3, 0x00000005, 0x00000007, 0x0000000c),
    ALU("add", "add x5, x6, x7", 0x007302b3, 0xffffffff, 0x00000001, 0x00000000),
    ALU("add", "add x0, x6, x7", 0x00730033, 0x00000005, 0x00000007, 0x80000100),
    ALU("addi", "addi x5, x6, -3", 0xffd30293, 0x00000005, 0x00000000, 0x00000002),
    ALU("addi", "addi x5, x6, -2048", 0x80030293, 0x00000000, 0x00000000, 0xfffff800),
    ALU("addi", "addi x5, x6, 1", 0x00130293, 0xffffffff, 0x00000000, 0x00000000),
    LOAD("lw", "lw x5, 0(x6)", 0x00032283, 0x80001000, 0x00000000, 0x81ff7f80),
    LOAD("lw", "lw x5, -4(x6)", 0xffc32283, 0x80001004, 0x00000000, 0x81ff7f80),
    STOP("lw", "lw x5, 0(x6)", 0x00032283, 0x00001000, 0x00000000, STEP_BUS_ERROR),
    STORE("sw", "sw x7, 0(x6)", 0x00732023, 0x80001000, 0x12345678, 0x12345678),
    STORE("sw", "sw x7, -4(x6)", 0xfe732e23, 0x80001004, 0x12345678, 0x12345678),
    JUMP("beq", "beq x6, x7, .+16", 0x00730863, 0x00000005, 0x00000005, 0x80000100, 0x80000410),
    JUMP("beq", "beq x6, x7, .+16", 0x00730863, 0x00000005, 0x00000006, 0x80000100, 0x80000404),
    JUMP("beq", "beq x6, x7, .-16", 0xfe7308e3, 0x00000005, 0x00000005, 0x80000100, 0x800003f0),
    ALU("lui", "lui x5, 0x12345", 0x123452b7, 0x00000000, 0x00000000, 0x12345000),
    ALU("lui", "lui x5, 0xfffff", 0xfffff2b7, 0x00000000, 0x00000000, 0xfffff000),
    JUMP("fence", "fence", 0x0ff0000f, 0x00000000, 0x00000000, 0x80000100, 0x80000404),
    STOP("ecall", "ecall", 0x00000073, 0x00000000, 0x00000000, STEP_ECALL),
    STOP("ebreak", "ebreak", 0x00100073, 0x00000000, 0x00000000, STEP_EBREAK),

    // 由你填。順序和 README 建議的一樣
    JUMP("blt", "blt x6, x7, .+16", 0x00734863, 0xffffffff, 0x00000001, 0x80000100, 0x80000410),
    JUMP("blt", "blt x6, x7, .+16", 0x00734863, 0x00000001, 0xffffffff, 0x80000100, 0x80000404),
    JUMP("blt", "blt x6, x7, .+16", 0x00734863, 0x00000005, 0x00000005, 0x80000100, 0x80000404),
    JUMP("blt", "blt x6, x7, .-16", 0xfe7348e3, 0x00000001, 0x00000002, 0x80000100, 0x800003f0),
    JUMP("jal", "jal x5, .+16", 0x010002ef, 0x00000000, 0x00000000, 0x80000404, 0x80000410),
    JUMP("jal", "jal x5, .-16", 0xff1ff2ef, 0x00000000, 0x00000000, 0x80000404, 0x800003f0),
    JUMP("jal", "jal x5, .+0x12800", 0x001122ef, 0x00000000, 0x00000000, 0x80000404, 0x80012c00),
    JUMP("jal", "jal x0, .+16", 0x0100006f, 0x00000000, 0x00000000, 0x80000100, 0x80000410),
    ALU("sub", "sub x5, x6, x7", 0x407302b3, 0x00000007, 0x00000005, 0x00000002),
    ALU("sub", "sub x5, x6, x7", 0x407302b3, 0x00000005, 0x00000007, 0xfffffffe),
    ALU("sub", "sub x5, x6, x7", 0x407302b3, 0x00000000, 0x80000000, 0x80000000),
    JUMP("bne", "bne x6, x7, .+16", 0x00731863, 0x00000005, 0x00000006, 0x80000100, 0x80000410),
    JUMP("bne", "bne x6, x7, .+16", 0x00731863, 0x00000005, 0x00000005, 0x80000100, 0x80000404),
    JUMP("bge", "bge x6, x7, .+16", 0x00735863, 0x00000001, 0xffffffff, 0x80000100, 0x80000410),
    JUMP("bge", "bge x6, x7, .+16", 0x00735863, 0xffffffff, 0x00000001, 0x80000100, 0x80000404),
    JUMP("bge", "bge x6, x7, .+16", 0x00735863, 0x00000005, 0x00000005, 0x80000100, 0x80000410),
    JUMP("bltu", "bltu x6, x7, .+16", 0x00736863, 0x00000001, 0xffffffff, 0x80000100, 0x80000410),
    JUMP("bltu", "bltu x6, x7, .+16", 0x00736863, 0xffffffff, 0x00000001, 0x80000100, 0x80000404),
    JUMP("bltu", "bltu x6, x7, .+16", 0x00736863, 0x00000005, 0x00000005, 0x80000100, 0x80000404),
    JUMP("bgeu", "bgeu x6, x7, .+16", 0x00737863, 0xffffffff, 0x00000001, 0x80000100, 0x80000410),
    JUMP("bgeu", "bgeu x6, x7, .+16", 0x00737863, 0x00000001, 0xffffffff, 0x80000100, 0x80000404),
    JUMP("bgeu", "bgeu x6, x7, .+16", 0x00737863, 0x00000005, 0x00000005, 0x80000100, 0x80000410),
    JUMP("jalr", "jalr x5, 8(x6)", 0x008302e7, 0x80000200, 0x00000000, 0x80000404, 0x80000208),
    JUMP("jalr", "jalr x5, -8(x6)", 0xff8302e7, 0x80000200, 0x00000000, 0x80000404, 0x800001f8),
    JUMP("jalr", "jalr x5, 1(x6)", 0x001302e7, 0x80000200, 0x00000000, 0x80000404, 0x80000200),
    JUMP("jalr", "jalr x5, 0(x5)", 0x000282e7, 0x00000000, 0x00000000, 0x80000404, 0x80000100),
    JUMP("jalr", "jalr x0, 0(x6)", 0x00030067, 0x80000200, 0x00000000, 0x80000100, 0x80000200),
    ALU("auipc", "auipc x5, 0x0", 0x00000297, 0x00000000, 0x00000000, 0x80000400),
    ALU("auipc", "auipc x5, 0x12345", 0x12345297, 0x00000000, 0x00000000, 0x92345400),
    ALU("auipc", "auipc x5, 0xfffff", 0xfffff297, 0x00000000, 0x00000000, 0x7ffff400),
    ALU("and", "and x5, x6, x7", 0x007372b3, 0xff00ff00, 0x0ff00ff0, 0x0f000f00),
    ALU("or", "or x5, x6, x7", 0x007362b3, 0xff00ff00, 0x0ff00ff0, 0xfff0fff0),
    ALU("xor", "xor x5, x6, x7", 0x007342b3, 0xff00ff00, 0x0ff00ff0, 0xf0f0f0f0),
    ALU("andi", "andi x5, x6, 240", 0x0f037293, 0xff00ff00, 0x00000000, 0x00000000),
    ALU("andi", "andi x5, x6, -16", 0xff037293, 0xff00ff00, 0x00000000, 0xff00ff00),
    ALU("andi", "andi x5, x6, 240", 0x0f037293, 0x00001234, 0x00000000, 0x00000030),
    ALU("ori", "ori x5, x6, 52", 0x03436293, 0x00001200, 0x00000000, 0x00001234),
    ALU("ori", "ori x5, x6, -16", 0xff036293, 0x00001234, 0x00000000, 0xfffffff4),
    ALU("xori", "xori x5, x6, 15", 0x00f34293, 0x000000ff, 0x00000000, 0x000000f0),
    ALU("xori", "xori x5, x6, -1", 0xfff34293, 0x00001234, 0x00000000, 0xffffedcb),
    ALU("sll", "sll x5, x6, x7", 0x007312b3, 0x00000001, 0x00000004, 0x00000010),
    ALU("sll", "sll x5, x6, x7", 0x007312b3, 0x00000001, 0x0000001f, 0x80000000),
    ALU("sll", "sll x5, x6, x7", 0x007312b3, 0x00000001, 0x00000021, 0x00000002),
    ALU("srl", "srl x5, x6, x7", 0x007352b3, 0x80000000, 0x00000004, 0x08000000),
    ALU("srl", "srl x5, x6, x7", 0x007352b3, 0x80000000, 0x0000001f, 0x00000001),
    ALU("srl", "srl x5, x6, x7", 0x007352b3, 0x00000004, 0x00000021, 0x00000002),
    ALU("sra", "sra x5, x6, x7", 0x407352b3, 0x80000000, 0x00000004, 0xf8000000),
    ALU("sra", "sra x5, x6, x7", 0x407352b3, 0x40000000, 0x00000004, 0x04000000),
    ALU("sra", "sra x5, x6, x7", 0x407352b3, 0xfffffffc, 0x00000021, 0xfffffffe),
    ALU("slli", "slli x5, x6, 4", 0x00431293, 0x00000001, 0x00000000, 0x00000010),
    ALU("slli", "slli x5, x6, 31", 0x01f31293, 0x00000001, 0x00000000, 0x80000000),
    ALU("srli", "srli x5, x6, 4", 0x00435293, 0x80000000, 0x00000000, 0x08000000),
    ALU("srli", "srli x5, x6, 31", 0x01f35293, 0x80000000, 0x00000000, 0x00000001),
    ALU("srai", "srai x5, x6, 4", 0x40435293, 0x80000000, 0x00000000, 0xf8000000),
    ALU("srai", "srai x5, x6, 4", 0x40435293, 0x40000000, 0x00000000, 0x04000000),
    ALU("srai", "srai x5, x6, 31", 0x41f35293, 0x80000000, 0x00000000, 0xffffffff),
    ALU("slt", "slt x5, x6, x7", 0x007322b3, 0xffffffff, 0x00000001, 0x00000001),
    ALU("slt", "slt x5, x6, x7", 0x007322b3, 0x00000001, 0xffffffff, 0x00000000),
    ALU("slt", "slt x5, x6, x7", 0x007322b3, 0x00000005, 0x00000005, 0x00000000),
    ALU("sltu", "sltu x5, x6, x7", 0x007332b3, 0x00000001, 0xffffffff, 0x00000001),
    ALU("sltu", "sltu x5, x6, x7", 0x007332b3, 0xffffffff, 0x00000001, 0x00000000),
    ALU("sltu", "sltu x5, x6, x7", 0x007332b3, 0x00000005, 0x00000005, 0x00000000),
    ALU("slti", "slti x5, x6, 3", 0x00332293, 0xfffffffb, 0x00000000, 0x00000001),
    ALU("slti", "slti x5, x6, -5", 0xffb32293, 0x00000003, 0x00000000, 0x00000000),
    ALU("slti", "slti x5, x6, 5", 0x00532293, 0x00000005, 0x00000000, 0x00000000),
    ALU("sltiu", "sltiu x5, x6, -1", 0xfff33293, 0x00000003, 0x00000000, 0x00000001),
    ALU("sltiu", "sltiu x5, x6, 3", 0x00333293, 0xffffffff, 0x00000000, 0x00000000),
    ALU("sltiu", "sltiu x5, x6, 5", 0x00533293, 0x00000005, 0x00000000, 0x00000000),
    LOAD("lb", "lb x5, 0(x6)", 0x00030283, 0x80001000, 0x00000000, 0xffffff80),
    LOAD("lb", "lb x5, 1(x6)", 0x00130283, 0x80001000, 0x00000000, 0x0000007f),
    LOAD("lb", "lb x5, -1(x6)", 0xfff30283, 0x80001001, 0x00000000, 0xffffff80),
    LOAD("lbu", "lbu x5, 0(x6)", 0x00034283, 0x80001000, 0x00000000, 0x00000080),
    LOAD("lbu", "lbu x5, 1(x6)", 0x00134283, 0x80001000, 0x00000000, 0x0000007f),
    LOAD("lbu", "lbu x5, 3(x6)", 0x00334283, 0x80001000, 0x00000000, 0x00000081),
    LOAD("lh", "lh x5, 0(x6)", 0x00031283, 0x80001000, 0x00000000, 0x00007f80),
    LOAD("lh", "lh x5, 2(x6)", 0x00231283, 0x80001000, 0x00000000, 0xffff81ff),
    LOAD("lhu", "lhu x5, 0(x6)", 0x00035283, 0x80001000, 0x00000000, 0x00007f80),
    LOAD("lhu", "lhu x5, 2(x6)", 0x00235283, 0x80001000, 0x00000000, 0x000081ff),
    STORE("sb", "sb x7, 0(x6)", 0x00730023, 0x80001000, 0x12345678, 0x81ff7f78),
    STORE("sb", "sb x7, 1(x6)", 0x007300a3, 0x80001000, 0x12345678, 0x81ff7880),
    STORE("sb", "sb x7, 3(x6)", 0x007301a3, 0x80001000, 0x12345678, 0x78ff7f80),
    STORE("sh", "sh x7, 0(x6)", 0x00731023, 0x80001000, 0x12345678, 0x81ff5678),
    STORE("sh", "sh x7, 2(x6)", 0x00731123, 0x80001000, 0x12345678, 0x56787f80),
    ALU("mul", "mul x5, x6, x7", 0x027302b3, 0xffffffff, 0xffffffff, 0x00000001),
    ALU("mul", "mul x5, x6, x7", 0x027302b3, 0x00000006, 0x00000007, 0x0000002a),
    ALU("mul", "mul x5, x6, x7", 0x027302b3, 0xfffffffd, 0x00000005, 0xfffffff1),
    ALU("mul", "mul x5, x6, x7", 0x027302b3, 0x00010000, 0x00010000, 0x00000000),
    ALU("mulh", "mulh x5, x6, x7", 0x027312b3, 0x00010000, 0x00010000, 0x00000001),
    ALU("mulh", "mulh x5, x6, x7", 0x027312b3, 0xffffffff, 0xffffffff, 0x00000000),
    ALU("mulh", "mulh x5, x6, x7", 0x027312b3, 0xffffffff, 0x00000001, 0xffffffff),
    ALU("mulh", "mulh x5, x6, x7", 0x027312b3, 0x80000000, 0x80000000, 0x40000000),
    ALU("mulhsu", "mulhsu x5, x6, x7", 0x027322b3, 0x00010000, 0x00010000, 0x00000001),
    ALU("mulhsu", "mulhsu x5, x6, x7", 0x027322b3, 0xffffffff, 0xffffffff, 0xffffffff),
    ALU("mulhsu", "mulhsu x5, x6, x7", 0x027322b3, 0x00000001, 0xffffffff, 0x00000000),
    ALU("mulhsu", "mulhsu x5, x6, x7", 0x027322b3, 0x80000000, 0xffffffff, 0x80000000),
    ALU("mulhu", "mulhu x5, x6, x7", 0x027332b3, 0x00010000, 0x00010000, 0x00000001),
    ALU("mulhu", "mulhu x5, x6, x7", 0x027332b3, 0xffffffff, 0xffffffff, 0xfffffffe),
    ALU("mulhu", "mulhu x5, x6, x7", 0x027332b3, 0xffffffff, 0x00000001, 0x00000000),
    ALU("div", "div x5, x6, x7", 0x027342b3, 0xffffffef, 0xfffffffb, 0x00000003),
    ALU("div", "div x5, x6, x7", 0x027342b3, 0x00000014, 0x00000003, 0x00000006),
    ALU("div", "div x5, x6, x7", 0x027342b3, 0xffffffec, 0x00000003, 0xfffffffa),
    ALU("div", "div x5, x6, x7", 0x027342b3, 0x00000014, 0xfffffffd, 0xfffffffa),
    ALU("div", "div x5, x6, x7", 0x027342b3, 0x00000014, 0x00000000, 0xffffffff),
    ALU("div", "div x5, x6, x7", 0x027342b3, 0x80000000, 0xffffffff, 0x80000000),
    ALU("divu", "divu x5, x6, x7", 0x027352b3, 0x00000014, 0x00000003, 0x00000006),
    ALU("divu", "divu x5, x6, x7", 0x027352b3, 0xffffffff, 0x00000002, 0x7fffffff),
    ALU("divu", "divu x5, x6, x7", 0x027352b3, 0x00000014, 0x00000000, 0xffffffff),
    ALU("divu", "divu x5, x6, x7", 0x027352b3, 0x80000000, 0xffffffff, 0x00000000),
    ALU("rem", "rem x5, x6, x7", 0x027362b3, 0xffffffef, 0xfffffffb, 0xfffffffe),
    ALU("rem", "rem x5, x6, x7", 0x027362b3, 0x00000014, 0x00000003, 0x00000002),
    ALU("rem", "rem x5, x6, x7", 0x027362b3, 0xffffffec, 0x00000003, 0xfffffffe),
    ALU("rem", "rem x5, x6, x7", 0x027362b3, 0x00000014, 0xfffffffd, 0x00000002),
    ALU("rem", "rem x5, x6, x7", 0x027362b3, 0xffffffec, 0x00000000, 0xffffffec),
    ALU("rem", "rem x5, x6, x7", 0x027362b3, 0x80000000, 0xffffffff, 0x00000000),
    ALU("remu", "remu x5, x6, x7", 0x027372b3, 0x00000014, 0x00000003, 0x00000002),
    ALU("remu", "remu x5, x6, x7", 0x027372b3, 0xffffffff, 0x00000010, 0x0000000f),
    ALU("remu", "remu x5, x6, x7", 0x027372b3, 0x00000014, 0x00000000, 0x00000014),
    ALU("remu", "remu x5, x6, x7", 0x027372b3, 0x80000000, 0xffffffff, 0x80000000),
};
#define CASE_COUNT (sizeof cases / sizeof cases[0])

typedef enum { PASS, TODO, FAIL } Outcome;

static const char *result_name(StepResult r) {
    switch (r) {
    case STEP_OK: return "OK";
    case STEP_ECALL: return "ecall";
    case STEP_EBREAK: return "ebreak";
    case STEP_ILLEGAL: return "illegal/unimplemented";
    case STEP_BUS_ERROR: return "bus error";
    }
    return "?";
}

static void check(const char *what, uint32_t want, uint32_t got) {
    if (want != got) {
        printf("            %-6s want 0x%08" PRIx32 "   got 0x%08" PRIx32 "\n", what, want, got);
    }
}

// verbose 為 true 時印出哪裡不對
static Outcome run_case(const Case *t, bool verbose) {
    Cpu before;
    for (uint32_t i = 0; i < 32; i++) before.x[i] = i * 0x01010101u;
    before.pc = PC;
    before.x[5] = X5;
    before.x[6] = t->x6;
    before.x[7] = t->x7;
    bus_write(PC, 4, t->inst);
    bus_write(DATA - 4, 4, 0);
    bus_write(DATA, 4, MEMORY);
    bus_write(DATA + 4, 4, 0);

    Cpu want = before;
    want.x[5] = t->x5;
    want.pc = t->pc;

    Cpu got = before;
    StepResult result = cpu_step(&got);
    uint32_t memory = 0, below = 0, above = 0;
    bus_read(DATA - 4, 4, &below);
    bus_read(DATA, 4, &memory);
    bus_read(DATA + 4, 4, &above);

    if (result == STEP_ILLEGAL) return TODO;
    bool ok = result == t->result && memcmp(&want, &got, sizeof got) == 0 &&
              memory == t->memory && below == 0 && above == 0;
    if (!ok && verbose) {
        printf("        %s   (x6=0x%08" PRIx32 ", x7=0x%08" PRIx32 ")\n", t->text, t->x6, t->x7);
        if (result != t->result) {
            printf("            result want %s, got %s\n", result_name(t->result), result_name(result));
        }
        for (int i = 0; i < 32; i++) {
            char reg[4];
            snprintf(reg, sizeof reg, "x%d", i);
            check(reg, want.x[i], got.x[i]);
        }
        check("pc", want.pc, got.pc);
        check("memory", t->memory, memory);
        check("mem-4", 0, below);
        check("mem+4", 0, above);
    }
    return ok ? PASS : FAIL;
}

int main(int argc, char **argv) {
    static const char *labels[] = {"PASS", "TODO", "FAIL"};
    const char *only = argc > 1 ? argv[1] : NULL;
    int count[3] = {0};

    if (!bus_init()) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }

    // 同一條指令的測試排在一起，合成一行結果
    for (size_t i = 0, end; i < CASE_COUNT; i = end) {
        const char *name = cases[i].name;
        size_t passed = 0, todo = 0;
        for (end = i; end < CASE_COUNT && strcmp(cases[end].name, name) == 0;) end++;
        if (only && strcmp(only, name) != 0) continue;

        // 先印名稱再執行。模擬器如果當掉，最後印出的名稱就是出問題的指令
        printf("%-7s", name);
        fflush(stdout);
        for (size_t k = i; k < end; k++) {
            Outcome o = run_case(&cases[k], false);
            passed += o == PASS;
            todo += o == TODO;
        }

        size_t total = end - i;
        Outcome outcome = passed == total ? PASS : todo == total ? TODO : FAIL;
        count[outcome]++;
        printf(" %s\n", labels[outcome]);
        if (outcome == FAIL) {
            for (size_t k = i; k < end; k++) {
                if (run_case(&cases[k], true) == TODO) {
                    printf("        %s   returned STEP_ILLEGAL\n", cases[k].text);
                }
            }
        }
    }
    bus_free();

    int total = count[PASS] + count[TODO] + count[FAIL];
    if (total == 0) {
        fprintf(stderr, "no test for \"%s\"\n", only);
        return 2;
    }
    printf("\nPASS %d   TODO %d   FAIL %d   (total %d)\n", count[PASS], count[TODO], count[FAIL], total);
    return count[FAIL] ? 1 : 0;
}
