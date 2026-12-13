#ifndef SMP_H
#define SMP_H

#include <stdint.h>

#define SMP_MAX_TASKS 16
#define SMP_MAX_CPUS 4

typedef struct
{
    int arrival, burst, nice, home_cpu;
    unsigned affinity;

    int remaining, state;
    int cpu;
    int last_cpu;
    unsigned weight;
    uint64_t vruntime;
    uint64_t enq;
    int first_run, finish, migrations;
    int ticks_on[SMP_MAX_CPUS];
} smp_task_t;

typedef struct
{
    int ncpus;
    int percpu;
    int cfs;
    int quantum;
    int push_interval;
    int pull;
    int soft_affinity;
    int max_ticks;
} smp_config_t;

typedef struct
{
    int ntasks;
    uint64_t makespan;
    uint64_t busy[SMP_MAX_CPUS];
    int migrations;
    double avg_turnaround;
} smp_result_t;

void smp_reset(void);
int  smp_add_task(int arrival, int burst, int nice, int home_cpu, unsigned affinity);
void smp_run(const smp_config_t *cfg, smp_result_t *out);
const smp_task_t *smp_task(int i);
unsigned smp_weight_of_nice(int nice);
void smp_print(const smp_config_t *cfg, const smp_result_t *r, const char *title);

#endif
