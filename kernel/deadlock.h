#ifndef DEADLOCK_H
#define DEADLOCK_H

#include <stdbool.h>
#include "sched.h"

#define DL_MAXP 8
#define DL_MAXR 6

typedef struct
{
    int np, nr;
    int available[DL_MAXR];
    int max[DL_MAXP][DL_MAXR];
    int alloc[DL_MAXP][DL_MAXR];
    int request[DL_MAXP][DL_MAXR];
} dl_state_t;

bool dl_is_safe(const dl_state_t *s, int seq[]);

int dl_request(dl_state_t *s, int p, const int req[]);

int dl_detect(const dl_state_t *s, int deadlocked[]);

void dl_build_wfg(const dl_state_t *s, int adj[DL_MAXP][DL_MAXP]);
int  dl_wfg_cycle(int n, const int adj[DL_MAXP][DL_MAXP], int cycle[]);

int dl_rag_cycle(int np, int nr, const int adj[DL_MAXP + DL_MAXR][DL_MAXP + DL_MAXR], int cycle[]);

int dl_recover_terminate(dl_state_t *s, int victims[]);

bool dl_ordered_ok(int highest_held, int requested);
int  dl_request_all_or_none(dl_state_t *s, int p, const int req[]);

enum { RM_NONE, RM_AVOID, RM_ORDERED };

void rm_init(int mode, int nres, const int totals[]);
void rm_set_max(int pid, int rid, int n);
void rm_enable_monitor(uint64_t interval);
int  rm_detect(int pids[]);
int  rm_deadlocks_found(void);

#endif
