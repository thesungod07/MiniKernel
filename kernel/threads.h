#ifndef THREADS_H
#define THREADS_H

typedef void (*ut_fn)(void *arg);
void ut_reset(void);
int  ut_create(ut_fn fn, void *arg);
void ut_yield(void);
int  ut_self(void);
void ut_run(void);

long kt_counter_demo(int nthreads, int iters, int use_mutex);

typedef struct tpool tpool_t;
tpool_t *tpool_create(int nworkers, int queue_cap);
int  tpool_submit(tpool_t *p, void (*fn)(void *), void *arg);
void tpool_wait(tpool_t *p);
void tpool_destroy(tpool_t *p);

#endif
