#include <stdio.h>
#include "../hw/isa.h"
#include "../hw/cpu.h"

static int fails;
#define CHECK(cond, msg) do { if (cond) printf("  ok    %s\n", msg); \
    else { printf("  FAIL  %s\n", msg); fails++; } } while (0)

int main(void)
{
    cpu_t cpu;
    cpu_init(&cpu);
    cpu.mode = MODE_KERNEL;

    cpu.ram[0] = LDI(1, 0);
    cpu.ram[1] = LDI(2, 100);
    cpu.ram[2] = LDI(3, 1);
    cpu.ram[3] = LDI(4, 0);
    cpu.ram[4] = ADD(1, 2);
    cpu.ram[5] = SUB(2, 3);
    cpu.ram[6] = CMP(2, 4);
    cpu.ram[7] = JNZ(4);
    cpu.ram[8] = HLT();

    cpu_run(&cpu, 1000);
    CHECK(cpu.reg[1] == 5050, "sum program computes 1..100 = 5050");
    CHECK(cpu.halted, "HLT stops the simulated CPU");
    CHECK(cpu.cycles == 405, "fetch/decode/execute advances one cycle per instruction");
    CHECK(cpu.pc == 9, "program counter advances to the instruction after HLT");

    printf(fails ? "\n%d FAILED\n" : "\nall ok\n", fails);
    return fails != 0;
}
