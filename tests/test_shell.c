#include <stdio.h>
#include "../kernel/shell.h"
#include "../kernel/proc.h"
#include "../kernel/mm.h"

static int fails;
#define CHECK(cond, msg) do { if (cond) printf("  ok    %s\n", msg); \
    else { printf("  FAIL  %s\n", msg); fails++; } } while (0)

int main(void)
{
    shell_init();

    printf("shell: run, sched, start\n");
    shell_exec("run sum 10");
    shell_exec("run spin 6 prio=2 at=3");
    shell_exec("run forker");
    shell_exec("sched rr");
    shell_exec("start");
    shell_exec("ps");
    CHECK(proc_table[0].state == PROC_TERMINATED && proc_table[0].exit_code == 55, "'run sum 10' finished with exit code 55");
    CHECK(proc_table[1].state == PROC_TERMINATED && proc_table[1].arrival_time == 3, "'run spin 6 at=3' arrived at 3 and finished");
    CHECK(proc_table[2].state == PROC_TERMINATED && proc_table[2].exit_code == 55, "'run forker': fork, exec and wait worked through the shell");
    shell_exec("gantt");
    shell_exec("stats");

    printf("shell: memory commands\n");
    shell_exec("fit best");
    shell_exec("malloc 1 200");
    shell_exec("malloc 2 300");
    shell_exec("malloc 3 150");
    shell_exec("mfree 2");
    shell_exec("mem");
    CHECK(vp_base_of(1) == 0 && vp_base_of(3) == 500 && vp_base_of(2) == -1, "malloc and mfree placed and freed processes");
    shell_exec("malloc 4 400");
    shell_exec("compact");
    shell_exec("malloc 4 400");
    CHECK(vp_base_of(4) >= 0, "after compaction the 400-word request fits");

    printf("shell: unknown input is handled\n");
    shell_exec("frobnicate");
    CHECK(shell_exec("quit") == 1, "quit ends the shell");

    printf(fails ? "\n%d FAILED\n" : "\nall ok\n", fails);
    return fails != 0;
}
