#include <string.h>
#include "procops.h"

#define MAX_PROGRAMS 8

typedef struct
{
    uint32_t image[PROC_MEM_WORDS];
    int n, used;
} program_t;

static program_t programs[MAX_PROGRAMS];

void exec_register(int id, const uint32_t *image, int nwords)
{
    if (id < 0 || id >= MAX_PROGRAMS || nwords < 0 || nwords > PROC_MEM_WORDS) { return; }
    memcpy(programs[id].image, image, (size_t)nwords * sizeof(uint32_t));
    programs[id].n = nwords;
    programs[id].used = 1;
}

void exec_clear(void) { memset(programs, 0, sizeof programs); }


static void reap_orphans(void)
{
    for (int i = 0; i < MAX_PROCS; i++)
    {
        pcb_t *p = &proc_table[i];
        if (p->state != PROC_TERMINATED || p->parent_pid <= 0) { continue; }
        pcb_t *parent = sched_find_pid(p->parent_pid);
        if (parent == NULL || parent->state == PROC_TERMINATED) { memset(p, 0, sizeof *p); }
    }
}

static int alloc_slot(void)
{
    for (int pass = 0; pass < 2; pass++)
    {
        for (int i = 0; i < MAX_PROCS; i++)
        {
            if (proc_table[i].state == PROC_UNUSED) { return i; }
        }
        reap_orphans();
    }
    return -1;
}

static void sys_fork(cpu_t *c)
{
    pcb_t *parent = current_proc;
    int slot = alloc_slot();

    if (slot < 0) { c->reg[0] = (uint32_t)-1; return; }

    uint32_t base = USER_BASE + (uint32_t)slot * PROC_MEM_WORDS;
    memcpy(&c->ram[base], &c->ram[parent->base], PROC_MEM_WORDS * sizeof(uint32_t));

    pcb_t *child = &proc_table[slot];
    memset(child, 0, sizeof *child);
    child->pid = proc_alloc_pid();
    child->parent_pid = parent->pid;
    child->base = base;
    child->limit = parent->limit;
    child->priority = parent->priority;
    child->arrival_time = c->cycles;
    child->burst_time = parent->burst_time;
    child->remaining_time = parent->remaining_time;
    child->first_run_time = -1;

    for (int r = 0; r < NREGS; r++) { child->reg[r] = c->reg[r]; }
    child->reg[0] = 0;
    child->pc = c->saved_pc;
    child->zf = c->zf;

    sched_make_ready(c, child);
    c->reg[0] = (uint32_t)child->pid;
}

static void sys_exec(cpu_t *c)
{
    uint32_t id = c->reg[1];
    if (id >= MAX_PROGRAMS || !programs[id].used) { c->reg[0] = (uint32_t)-1; return; }

    pcb_t *p = current_proc;
    memset(&c->ram[p->base], 0, PROC_MEM_WORDS * sizeof(uint32_t));
    memcpy(&c->ram[p->base], programs[id].image, (size_t)programs[id].n * sizeof(uint32_t));

    for (int r = 0; r < NREGS; r++) { c->reg[r] = 0; }
    c->zf = false;
    c->saved_pc = 0;
    p->burst_time = (uint64_t)programs[id].n;
    p->remaining_time = (uint64_t)programs[id].n;
}

static void sys_wait(cpu_t *c)
{
    pcb_t *me = current_proc;
    bool has_child = false;

    for (int i = 0; i < MAX_PROCS; i++)
    {
        pcb_t *p = &proc_table[i];
        if (p->state == PROC_UNUSED || p->parent_pid != me->pid) { continue; }
        has_child = true;
        if (p->state == PROC_TERMINATED)
        {
            c->reg[0] = (uint32_t)p->pid;
            c->reg[1] = (uint32_t)p->exit_code;
            memset(p, 0, sizeof *p);
            return;
        }
    }

    if (!has_child) { c->reg[0] = (uint32_t)-1; return; }

    c->saved_pc -= 1;
    sched_block_on(c, me);
}

static void on_exit(pcb_t *p)
{
    pcb_t *parent = sched_find_pid(p->parent_pid);
    if (parent != NULL && parent->state != PROC_TERMINATED) { sched_wake_all(parent); }
}

void procops_init(void)
{
    syscall_register(SYS_FORK, sys_fork);
    syscall_register(SYS_EXEC, sys_exec);
    syscall_register(SYS_WAIT, sys_wait);
    sched_set_exit_hook(on_exit);
}
