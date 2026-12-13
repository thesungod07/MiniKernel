#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "shell.h"
#include "schedrun.h"
#include "progbuild.h"
#include "procops.h"
#include "ipc.h"
#include "sync.h"
#include "mm.h"

static cpu_t cpu;
static const scheduler_t *alg;
static int started;
static fit_t fit_policy;

static const struct { const char *name; const scheduler_t *s; } algorithms[] = {
    { "fcfs", &sched_fcfs }, { "sjf", &sched_sjf }, { "srtf", &sched_srtf },
    { "prio", &sched_prio }, { "prio_p", &sched_prio_p }, { "aging", &sched_prio_aging },
    { "rr", &sched_rr }, { "mlq", &sched_mlq }, { "mlfq", &sched_mlfq },
};

static void reset_machine(void)
{
    cpu_init(&cpu);
    proc_init();
    started = 0;
}

void shell_init(void)
{
    reset_machine();
    alg = &sched_fcfs;
    fit_policy = FIT_FIRST;
    vp_init(1000);
}

static void sum_program(prog_t *p, int n)
{
    pb_init(p);
    pb_emit(p, LDI(1, 0)); pb_emit(p, LDI(2, n)); pb_emit(p, LDI(3, 1)); pb_emit(p, LDI(4, 0));
    pb_emit(p, ADD(1, 2)); pb_emit(p, SUB(2, 3)); pb_emit(p, CMP(2, 4)); pb_emit(p, JNZ(4));
    pb_exit(p);
}

static void forker_program(prog_t *p)
{
    pb_init(p);
    pb_sys(p, SYS_FORK, PB_NONE, PB_NONE, PB_NONE);
    pb_emit(p, LDI(5, 0)); pb_emit(p, CMP(0, 5));
    int jz = pb_emit(p, JZ(0));
    pb_sys(p, SYS_WAIT, PB_NONE, PB_NONE, PB_NONE);
    pb_exit(p);
    pb_patch(p, jz, JZ(pb_pos(p)));
    pb_sys(p, SYS_EXEC, 1, PB_NONE, PB_NONE);
}

static int build_program(prog_t *p, const char *name, int a, int b, int c)
{
    pb_init(p);
    if (!strcmp(name, "spin"))
    {
        int n = a < 2 ? 2 : a;
        pb_nops(p, n - 2);
        pb_exit(p);
        return 0;
    }
    if (!strcmp(name, "sum")) { sum_program(p, a > 0 ? a : 10); return 0; }
    if (!strcmp(name, "io"))
    {
        pb_nops(p, a);
        pb_sys(p, SYS_SLEEP, b > 0 ? b : 1, PB_NONE, PB_NONE);
        pb_nops(p, c);
        pb_exit(p);
        return 0;
    }
    if (!strcmp(name, "write")) { pb_sys(p, SYS_WRITE, a, PB_NONE, PB_NONE); pb_exit(p); return 0; }
    if (!strcmp(name, "forker")) { forker_program(p); return 0; }
    return -1;
}

static const char *state_name(proc_state_t s)
{
    static const char *n[] = { "unused", "new", "ready", "running", "waiting", "done" };
    return n[s];
}

static void cmd_help(void)
{
    printf("  processes:  run <spin N | sum N | io CPU IO CPU | write N | forker> [prio=P] [at=T]\n");
    printf("              sched <fcfs|sjf|srtf|prio|prio_p|aging|rr|mlq|mlfq>   start [max_cycles]   ps   kill <pid>   reset\n");
    printf("  results:    gantt   stats\n");
    printf("  memory:     fit <first|best|worst>   malloc <pid> <size>   mfree <pid>   mem   compact\n");
    printf("  other:      help   quit\n");
}

static void cmd_ps(void)
{
    printf("  pid ppid  state     prio  base  exit\n");
    for (int i = 0; i < MAX_PROCS; i++)
    {
        const pcb_t *p = &proc_table[i];
        if (p->state == PROC_UNUSED) { continue; }
        printf("  %3d %4d  %-8s  %4d  %4u  %4d\n", p->pid, p->parent_pid, state_name(p->state), p->priority,
               (unsigned)p->base, p->state == PROC_TERMINATED ? p->exit_code : 0);
    }
}

static void cmd_run(char *args[], int n)
{
    if (n < 1) { printf("  usage: run <program> [args] [prio=P] [at=T]\n"); return; }
    if (started) { reset_machine(); printf("  (machine reset for a new run)\n"); }

    int nums[3] = { 0, 0, 0 }, k = 0, prio = 1, at = 0;
    for (int i = 1; i < n; i++)
    {
        if (!strncmp(args[i], "prio=", 5)) { prio = atoi(args[i] + 5); }
        else if (!strncmp(args[i], "at=", 3)) { at = atoi(args[i] + 3); }
        else if (k < 3) { nums[k++] = atoi(args[i]); }
    }

    prog_t p;
    if (build_program(&p, args[0], nums[0], nums[1], nums[2]) < 0) { printf("  unknown program '%s'\n", args[0]); return; }
    int pid = pb_spawn(&cpu, &p, at, prio);
    if (pid < 0) { printf("  no room for another process\n"); return; }

    uint64_t burst = (uint64_t)p.n;
    if (!strcmp(args[0], "sum")) { burst = (uint64_t)(4 * (nums[0] > 0 ? nums[0] : 10) + 6); }
    proc_table[pid - 1].burst_time = burst;
    proc_table[pid - 1].remaining_time = burst;
    printf("  created pid %d (%s, burst %llu, priority %d, arrives at %d)\n", pid, args[0], (unsigned long long)burst, prio, at);
}

static void cmd_start(char *args[], int n)
{
    if (started) { printf("  already ran; use 'reset' or 'run' to start over\n"); return; }

    uint64_t max = n >= 1 ? (uint64_t)atol(args[0]) : 200000;
    prog_t sum10;
    sum_program(&sum10, 10);

    sched_init(&cpu, alg);
    procops_init();
    exec_clear();
    exec_register(1, sum10.w, sum10.n);
    ipc_init();
    sync_init();

    sched_start(&cpu);
    cpu_run(&cpu, max);
    started = 1;
    sched_print_report(alg->name, cpu.cycles);
}

static void cmd_sched(char *args[], int n)
{
    if (n < 1) { printf("  current scheduler: %s\n", alg->name); return; }
    for (size_t i = 0; i < sizeof algorithms / sizeof algorithms[0]; i++)
    {
        if (!strcmp(args[0], algorithms[i].name)) { alg = algorithms[i].s; printf("  scheduler set to %s\n", alg->name); return; }
    }
    printf("  unknown scheduler '%s'\n", args[0]);
}

static void cmd_kill(char *args[], int n)
{
    if (n < 1) { printf("  usage: kill <pid>\n"); return; }
    pcb_t *p = sched_find_pid(atoi(args[0]));
    if (p == NULL || p->state == PROC_TERMINATED) { printf("  no such running process\n"); return; }
    if (started) { sched_terminate(&cpu, p, -1); }
    else { p->state = PROC_TERMINATED; p->exit_code = -1; }
    printf("  killed pid %d\n", p->pid);
}

static void cmd_fit(char *args[], int n)
{
    if (n < 1) { printf("  usage: fit <first|best|worst>\n"); return; }
    if (!strcmp(args[0], "first")) { fit_policy = FIT_FIRST; }
    else if (!strcmp(args[0], "best")) { fit_policy = FIT_BEST; }
    else if (!strcmp(args[0], "worst")) { fit_policy = FIT_WORST; }
    else { printf("  unknown policy\n"); return; }
    printf("  placement policy: %s fit\n", args[0]);
}

int shell_exec(const char *line)
{
    char buf[256];
    char *tok[12];
    int n = 0;

    strncpy(buf, line, sizeof buf - 1);
    buf[sizeof buf - 1] = '\0';
    for (char *t = strtok(buf, " \t\r\n"); t != NULL && n < 12; t = strtok(NULL, " \t\r\n")) { tok[n++] = t; }
    if (n == 0 || tok[0][0] == '#') { return 0; }

    const char *cmd = tok[0];
    char **args = tok + 1;
    int na = n - 1;

    if (!strcmp(cmd, "help")) { cmd_help(); }
    else if (!strcmp(cmd, "quit") || !strcmp(cmd, "exit")) { return 1; }
    else if (!strcmp(cmd, "run")) { cmd_run(args, na); }
    else if (!strcmp(cmd, "start")) { cmd_start(args, na); }
    else if (!strcmp(cmd, "sched")) { cmd_sched(args, na); }
    else if (!strcmp(cmd, "ps")) { cmd_ps(); }
    else if (!strcmp(cmd, "kill")) { cmd_kill(args, na); }
    else if (!strcmp(cmd, "reset")) { reset_machine(); printf("  machine reset\n"); }
    else if (!strcmp(cmd, "gantt")) { sched_print_gantt(); }
    else if (!strcmp(cmd, "stats"))
    {
        sched_stats_t st;
        sched_compute_stats(&st, cpu.cycles);
        printf("  %d processes finished, average waiting %.2f, turnaround %.2f, response %.2f, CPU %.1f%%, %llu cycles\n",
               st.nproc, st.avg_wait, st.avg_turnaround, st.avg_response, st.cpu_util * 100.0, (unsigned long long)cpu.cycles);
    }
    else if (!strcmp(cmd, "fit")) { cmd_fit(args, na); }
    else if (!strcmp(cmd, "malloc"))
    {
        if (na < 2) { printf("  usage: malloc <pid> <size>\n"); }
        else
        {
            int base = vp_alloc(atoi(args[0]), atoi(args[1]), fit_policy);
            if (base < 0) { printf("  cannot allocate %s words for P%s (free %d, largest hole %d)\n", args[1], args[0], vp_total_free(), vp_largest_hole()); }
            else { printf("  P%s got %s words at base %d\n", args[0], args[1], base); }
        }
    }
    else if (!strcmp(cmd, "mfree"))
    {
        if (na < 1) { printf("  usage: mfree <pid>\n"); }
        else { printf(vp_free(atoi(args[0])) == 0 ? "  freed P%s\n" : "  P%s holds no memory\n", args[0]); }
    }
    else if (!strcmp(cmd, "mem")) { vp_print(); }
    else if (!strcmp(cmd, "compact")) { printf("  compaction moved %d words\n", vp_compact()); vp_print(); }
    else { printf("  unknown command '%s' (try 'help')\n", cmd); }

    return 0;
}

void shell_loop(void)
{
    char line[256];
    int tty = isatty(0);

    shell_init();
    if (tty) { printf("MiniKernel shell. Type 'help'.\n"); }
    for (;;)
    {
        if (tty) { printf("mk> "); fflush(stdout); }
        if (fgets(line, sizeof line, stdin) == NULL) { break; }
        if (!tty) { printf("mk> %s", line); }
        if (shell_exec(line)) { break; }
    }
}
