#ifndef SCHED_H
#define SCHED_H

#include <stdint.h>
#include "proc.h"
#include "syscalls.h"

typedef struct
{
    const char *name;
    pcb_t *(*pick)(void);
    int preemptive;
    uint64_t quantum;
    int io_hold;
    int aging;
} scheduler_t;

extern const scheduler_t sched_fcfs;
extern const scheduler_t sched_sjf;
extern const scheduler_t sched_srtf;
extern const scheduler_t sched_prio;
extern const scheduler_t sched_prio_p;
extern const scheduler_t sched_prio_aging;
extern const scheduler_t sched_rr;
extern const scheduler_t sched_mlq;
extern const scheduler_t sched_mlfq;
extern const scheduler_t sched_batch;
extern const scheduler_t sched_multiprog;
extern const scheduler_t sched_timeshare;

void sched_init(cpu_t *c, const scheduler_t *s);
void sched_start(cpu_t *c);

void syscall_register(unsigned num, syscall_fn fn);
void sched_block_on(cpu_t *c, const void *chan);
int  sched_wake_one(const void *chan);
int  sched_wake_all(const void *chan);
const void *sched_wait_chan(const pcb_t *p);
int  sched_interrupt_sleep(pcb_t *p);
void sched_terminate(cpu_t *c, pcb_t *p, int code);
int  sched_get_eff_prio(const pcb_t *p);
void sched_set_eff_prio(pcb_t *p, int v);
pcb_t *sched_find_pid(int pid);
void sched_set_monitor(void (*fn)(cpu_t *), uint64_t interval);
void sched_set_resume_hook(void (*fn)(cpu_t *, pcb_t *));
void sched_set_exit_hook(void (*fn)(pcb_t *));
void sched_make_ready(const cpu_t *c, pcb_t *p);

uint64_t sched_busy_cycles(void);
uint64_t sched_switches(void);
uint64_t sched_io_time(const pcb_t *p);
const int *sched_gantt(int *len);

#endif
