#include <stdio.h>
#include "../kernel/procops.h"
#include "../kernel/progbuild.h"

static int fails;
#define CHECK(cond, msg) do { if (cond) printf("  ok    %s\n", msg); \
    else { printf("  FAIL  %s\n", msg); fails++; } } while (0)

static cpu_t cpu;
static scheduler_t rr4;

static void sum_prog(prog_t *p, int n)
{
    pb_init(p);
    pb_emit(p, LDI(1, 0)); pb_emit(p, LDI(2, n)); pb_emit(p, LDI(3, 1)); pb_emit(p, LDI(4, 0));
    pb_emit(p, ADD(1, 2)); pb_emit(p, SUB(2, 3)); pb_emit(p, CMP(2, 4)); pb_emit(p, JNZ(4));
    pb_exit(p);
}

static void setup(void)
{
    cpu_init(&cpu);
    proc_init();
    rr4 = sched_rr;
    rr4.quantum = 4;
    sched_init(&cpu, &rr4);
    procops_init();
    exec_clear();
    prog_t s;
    sum_prog(&s, 10);
    exec_register(1, s.w, s.n);
}

static void go(void) { sched_start(&cpu); cpu_run(&cpu, 100000); }

int main(void)
{
    printf("fork + exec + wait: the child becomes 'sum 10', the parent collects its exit code\n");
    {
        setup();
        prog_t p;
        pb_init(&p);
        pb_sys(&p, SYS_FORK, PB_NONE, PB_NONE, PB_NONE);
        pb_emit(&p, LDI(5, 0)); pb_emit(&p, CMP(0, 5));
        int jz = pb_emit(&p, JZ(0));
        pb_sys(&p, SYS_WAIT, PB_NONE, PB_NONE, PB_NONE);
        pb_exit(&p);
        pb_patch(&p, jz, JZ(pb_pos(&p)));
        pb_sys(&p, SYS_EXEC, 1, PB_NONE, PB_NONE);
        pb_spawn(&cpu, &p, 0, 1);
        go();
        CHECK(proc_table[0].state == PROC_TERMINATED && proc_table[0].exit_code == 55, "parent exited with the child's exit code (55)");
        CHECK(sched_find_pid(2) == NULL, "the child was reaped by wait (its slot is free again)");
        CHECK(cpu.halted, "machine stopped when nothing was left");
    }

    printf("fork copies memory: the child's write does not change the parent's copy\n");
    {
        setup();
        prog_t p;
        pb_init(&p);
        pb_emit(&p, LDI(2, 7)); pb_emit(&p, ST(2, 100));
        pb_sys(&p, SYS_FORK, PB_NONE, PB_NONE, PB_NONE);
        pb_emit(&p, LDI(4, 0)); pb_emit(&p, CMP(0, 4));
        int jz = pb_emit(&p, JZ(0));
        pb_sys(&p, SYS_WAIT, PB_NONE, PB_NONE, PB_NONE);
        pb_emit(&p, LD(3, 100)); pb_emit(&p, MOV(1, 3)); pb_emit(&p, LDI(0, SYS_EXIT)); pb_emit(&p, SYSCALL());
        pb_patch(&p, jz, JZ(pb_pos(&p)));
        pb_emit(&p, LDI(2, 99)); pb_emit(&p, ST(2, 100));
        pb_emit(&p, LDI(1, 0)); pb_emit(&p, LDI(0, SYS_EXIT)); pb_emit(&p, SYSCALL());
        pb_spawn(&cpu, &p, 0, 1);
        go();
        CHECK(proc_table[0].exit_code == 7, "the parent still sees 7 after the child wrote 99");
    }

    printf("three children, wait three times\n");
    {
        setup();
        prog_t p;
        pb_init(&p);
        pb_emit(&p, LDI(6, 3)); pb_emit(&p, LDI(4, 0)); pb_emit(&p, LDI(5, 1)); pb_emit(&p, LDI(7, 0));
        int loop = pb_pos(&p);
        pb_sys(&p, SYS_FORK, PB_NONE, PB_NONE, PB_NONE);
        pb_emit(&p, CMP(0, 4));
        int jz = pb_emit(&p, JZ(0));
        pb_emit(&p, SUB(6, 5)); pb_emit(&p, CMP(6, 4)); pb_emit(&p, JNZ(loop));
        pb_emit(&p, LDI(6, 3));
        int wloop = pb_pos(&p);
        pb_sys(&p, SYS_WAIT, PB_NONE, PB_NONE, PB_NONE);
        pb_emit(&p, ADD(7, 1));
        pb_emit(&p, SUB(6, 5)); pb_emit(&p, CMP(6, 4)); pb_emit(&p, JNZ(wloop));
        pb_emit(&p, MOV(1, 7)); pb_emit(&p, LDI(0, SYS_EXIT)); pb_emit(&p, SYSCALL());
        pb_patch(&p, jz, JZ(pb_pos(&p)));
        pb_emit(&p, MOV(1, 6)); pb_emit(&p, LDI(0, SYS_EXIT)); pb_emit(&p, SYSCALL());
        pb_spawn(&cpu, &p, 0, 1);
        go();
        CHECK(proc_table[0].exit_code == 6, "children exited with 3, 2, 1: the parent summed them (6)");
        CHECK(sched_find_pid(2) == NULL && sched_find_pid(3) == NULL && sched_find_pid(4) == NULL, "all three were reaped");
    }

    printf("error cases\n");
    {
        setup();
        prog_t a, b;
        pb_init(&a);
        pb_sys(&a, SYS_WAIT, PB_NONE, PB_NONE, PB_NONE);
        pb_exit_r0(&a);
        pb_init(&b);
        pb_sys(&b, SYS_EXEC, 5, PB_NONE, PB_NONE);
        pb_exit_r0(&b);
        pb_spawn(&cpu, &a, 0, 1);
        pb_spawn(&cpu, &b, 0, 1);
        go();
        CHECK(proc_table[0].exit_code == -1, "wait with no children returns -1");
        CHECK(proc_table[1].exit_code == -1, "exec of an unknown program returns -1");
    }

    printf(fails ? "\n%d FAILED\n" : "\nall ok\n", fails);
    return fails != 0;
}
