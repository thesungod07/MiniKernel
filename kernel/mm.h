#ifndef MM_H
#define MM_H

#include <stdint.h>

typedef enum { FIT_FIRST, FIT_BEST, FIT_WORST } fit_t;

void fp_init(int n, const int sizes[]);
int  fp_alloc(int pid, int size, fit_t fit);
void fp_free(int pid);
int  fp_internal_frag(void);
void fp_print(void);

void vp_init(int total);
int  vp_alloc(int pid, int size, fit_t fit);
int  vp_free(int pid);
int  vp_total_free(void);
int  vp_largest_hole(void);
int  vp_hole_count(void);
int  vp_external_frag(void);
int  vp_compact(void);
int  vp_base_of(int pid);
void vp_print(void);

#define PG_MAX_PAGE_SIZE 64

typedef struct
{
    uint64_t tlb_hits, tlb_misses, page_faults, cow_copies;
} pg_stats_t;

int  pg_init(int page_size, int nframes, int tlb_entries);
int  pg_create_space(int npages);
int  pg_create_empty_space(int npages);
int  pg_map(int space, int vpn, int frame);
int  pg_fork_space(int parent);
void pg_destroy_space(int space);
int  pg_translate(int space, uint32_t logical, int write, uint32_t *phys);
int  pg_read(int space, uint32_t logical, uint32_t *value);
int  pg_write(int space, uint32_t logical, uint32_t value);
int  pg_frame_of(int space, int vpn);
int  pg_free_frames(void);
pg_stats_t pg_stats(void);
int  pg_pages_needed(int size);
int  pg_internal_frag(int size);
double pg_effective_access_time(double hit_ratio, double tlb_ns, double mem_ns);

typedef enum { BUF_NONE, BUF_SINGLE, BUF_DOUBLE } buf_mode_t;

long buf_simulate(buf_mode_t mode, int blocks, int io, int cpu, int move);

typedef struct { uint32_t data[32]; int cap, head, count; } cbuf_t;
void cb_init(cbuf_t *b, int cap);
int  cb_put(cbuf_t *b, uint32_t v);
int  cb_get(cbuf_t *b, uint32_t *v);

#endif
