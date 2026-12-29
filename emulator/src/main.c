#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "bus.h"
#include "cpu.h"

static void print_registers(const Cpu *c) {
    static const char *names[32] = {
        "zero", "ra", "sp", "gp", "tp",  "t0",  "t1", "t2", "s0", "s1", "a0",
        "a1",   "a2", "a3", "a4", "a5",  "a6",  "a7", "s2", "s3", "s4", "s5",
        "s6",   "s7", "s8", "s9", "s10", "s11", "t3", "t4", "t5", "t6",
    };
    printf("pc   = 0x%08" PRIx32 "\n", c->pc);
    for (int i = 0; i < 32; i++) {
        printf("%-4s = 0x%08" PRIx32 "%s", names[i], c->x[i], i % 4 == 3 ? "\n" : "   ");
    }
}

int main(int argc, char **argv) {
    bool trace = argc == 3 && strcmp(argv[1], "-t") == 0;
    if (argc != 2 && !trace) {
        fprintf(stderr, "usage: emu [-t] program.bin\n  -t  print every instruction\n");
        return 2;
    }

    if (!bus_init()) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }
    if (!bus_load_file(argv[argc - 1])) {
        bus_free();
        return 1;
    }

    Cpu cpu;
    cpu_init(&cpu);

    StepResult result;
    do {
        uint32_t inst = 0;
        if (trace && bus_read(cpu.pc, 4, &inst)) {
            printf("pc=%08" PRIx32 "  inst=%08" PRIx32 "\n", cpu.pc, inst);
        }
        result = cpu_step(&cpu);
    } while (result == STEP_OK);

    uint32_t inst = 0;
    bus_read(cpu.pc, 4, &inst);
    print_registers(&cpu);
    switch (result) {
    case STEP_ECALL:
        printf("\nstopped by ecall, a0 = %" PRId32 "\n", (int32_t)cpu.x[10]);
        break;
    case STEP_EBREAK:
        printf("\nstopped by ebreak\n");
        break;
    case STEP_ILLEGAL:
        printf("\nillegal or unimplemented instruction 0x%08" PRIx32 "\n", inst);
        break;
    default:
        printf("\nbad memory address, instruction 0x%08" PRIx32 "\n", inst);
        break;
    }

    bus_free();
    return result == STEP_ECALL ? 0 : 1;
}
