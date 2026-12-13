#include <stdio.h>
#include <string.h>
#include "mm.h"

#define FP_MAX 16

static int fp_n;
static int fp_size[FP_MAX], fp_owner[FP_MAX], fp_used[FP_MAX];

void fp_init(int n, const int sizes[])
{
    fp_n = n > FP_MAX ? FP_MAX : n;
    for (int i = 0; i < fp_n; i++) { fp_size[i] = sizes[i]; fp_owner[i] = 0; fp_used[i] = 0; }
}

int fp_alloc(int pid, int size, fit_t fit)
{
    int pick = -1;
    for (int i = 0; i < fp_n; i++)
    {
        if (fp_owner[i] != 0 || fp_size[i] < size) { continue; }
        if (pick < 0) { pick = i; }
        else if (fit == FIT_BEST && fp_size[i] < fp_size[pick]) { pick = i; }
        else if (fit == FIT_WORST && fp_size[i] > fp_size[pick]) { pick = i; }
        if (fit == FIT_FIRST) { break; }
    }
    if (pick < 0) { return -1; }
    fp_owner[pick] = pid;
    fp_used[pick] = size;
    return pick;
}

void fp_free(int pid)
{
    for (int i = 0; i < fp_n; i++) { if (fp_owner[i] == pid) { fp_owner[i] = 0; fp_used[i] = 0; } }
}

int fp_internal_frag(void)
{
    int waste = 0;
    for (int i = 0; i < fp_n; i++) { if (fp_owner[i] != 0) { waste += fp_size[i] - fp_used[i]; } }
    return waste;
}

void fp_print(void)
{
    printf("  fixed partitions:\n");
    for (int i = 0; i < fp_n; i++)
    {
        if (fp_owner[i]) { printf("    [%d] size %4d  P%d uses %d (wastes %d)\n", i, fp_size[i], fp_owner[i], fp_used[i], fp_size[i] - fp_used[i]); }
        else { printf("    [%d] size %4d  free\n", i, fp_size[i]); }
    }
}

#define VP_MAX 64

typedef struct { int base, size, pid; } seg_t;

static seg_t segs[VP_MAX];
static int nsegs, vp_total;

void vp_init(int total)
{
    vp_total = total;
    nsegs = 1;
    segs[0] = (seg_t){ 0, total, 0 };
}

static void remove_seg(int i)
{
    for (int k = i; k + 1 < nsegs; k++) { segs[k] = segs[k + 1]; }
    nsegs--;
}

int vp_alloc(int pid, int size, fit_t fit)
{
    if (pid <= 0 || size <= 0) { return -1; }

    int pick = -1;
    for (int i = 0; i < nsegs; i++)
    {
        if (segs[i].pid != 0 || segs[i].size < size) { continue; }
        if (pick < 0) { pick = i; }
        else if (fit == FIT_BEST && segs[i].size < segs[pick].size) { pick = i; }
        else if (fit == FIT_WORST && segs[i].size > segs[pick].size) { pick = i; }
        if (fit == FIT_FIRST) { break; }
    }
    if (pick < 0) { return -1; }

    if (segs[pick].size > size && nsegs < VP_MAX)
    {
        for (int k = nsegs; k > pick + 1; k--) { segs[k] = segs[k - 1]; }
        segs[pick + 1] = (seg_t){ segs[pick].base + size, segs[pick].size - size, 0 };
        nsegs++;
        segs[pick].size = size;
    }
    segs[pick].pid = pid;
    return segs[pick].base;
}

int vp_free(int pid)
{
    int i = -1;
    for (int k = 0; k < nsegs; k++) { if (segs[k].pid == pid) { i = k; break; } }
    if (i < 0) { return -1; }

    segs[i].pid = 0;
    if (i + 1 < nsegs && segs[i + 1].pid == 0)
    {
        segs[i].size += segs[i + 1].size;
        remove_seg(i + 1);
    }
    if (i > 0 && segs[i - 1].pid == 0)
    {
        segs[i - 1].size += segs[i].size;
        remove_seg(i);
    }
    return 0;
}

int vp_total_free(void)
{
    int f = 0;
    for (int i = 0; i < nsegs; i++) { if (segs[i].pid == 0) { f += segs[i].size; } }
    return f;
}

int vp_largest_hole(void)
{
    int m = 0;
    for (int i = 0; i < nsegs; i++) { if (segs[i].pid == 0 && segs[i].size > m) { m = segs[i].size; } }
    return m;
}

int vp_hole_count(void)
{
    int n = 0;
    for (int i = 0; i < nsegs; i++) { if (segs[i].pid == 0) { n++; } }
    return n;
}

int vp_external_frag(void) { return vp_total_free() - vp_largest_hole(); }

int vp_base_of(int pid)
{
    for (int i = 0; i < nsegs; i++) { if (segs[i].pid == pid) { return segs[i].base; } }
    return -1;
}

int vp_compact(void)
{
    seg_t out[VP_MAX];
    int n = 0, next = 0, moved = 0;

    for (int i = 0; i < nsegs; i++)
    {
        if (segs[i].pid == 0) { continue; }
        if (segs[i].base != next) { moved += segs[i].size; }
        out[n++] = (seg_t){ next, segs[i].size, segs[i].pid };
        next += segs[i].size;
    }
    if (next < vp_total) { out[n++] = (seg_t){ next, vp_total - next, 0 }; }

    memcpy(segs, out, sizeof(seg_t) * (size_t)n);
    nsegs = n;
    return moved;
}

void vp_print(void)
{
    printf("  memory map (%d words): ", vp_total);
    for (int i = 0; i < nsegs; i++)
    {
        if (segs[i].pid) { printf("[P%d %d-%d] ", segs[i].pid, segs[i].base, segs[i].base + segs[i].size); }
        else { printf("[hole %d-%d] ", segs[i].base, segs[i].base + segs[i].size); }
    }
    printf("\n  free %d, holes %d, largest hole %d, external fragmentation %d\n",
           vp_total_free(), vp_hole_count(), vp_largest_hole(), vp_external_frag());
}

#define PG_MAX_FRAMES 64
#define PG_MAX_PAGES 32
#define PG_MAX_SPACES 8
#define PG_MAX_TLB 16

typedef struct { int frame, valid, cow; } pte_t;
typedef struct { int used, npages; pte_t pt[PG_MAX_PAGES]; } space_t;
typedef struct { int valid, space, vpn, frame, cow; } tlb_t;

static int page_size = 4, nframes = 8, tlb_n = 4;
static uint32_t phys_mem[PG_MAX_FRAMES * PG_MAX_PAGE_SIZE];
static int frame_ref[PG_MAX_FRAMES];
static space_t spaces[PG_MAX_SPACES];
static tlb_t tlb[PG_MAX_TLB];
static int tlb_next;
static pg_stats_t stats;

int pg_init(int psize, int frames, int tlb_entries)
{
    if (psize <= 0 || psize > PG_MAX_PAGE_SIZE || frames <= 0 || frames > PG_MAX_FRAMES
        || tlb_entries < 0 || tlb_entries > PG_MAX_TLB) { return -1; }
    page_size = psize;
    nframes = frames;
    tlb_n = tlb_entries;
    memset(phys_mem, 0, sizeof phys_mem);
    memset(frame_ref, 0, sizeof frame_ref);
    memset(spaces, 0, sizeof spaces);
    memset(tlb, 0, sizeof tlb);
    memset(&stats, 0, sizeof stats);
    tlb_next = 0;
    return 0;
}

static int alloc_frame(void)
{
    for (int f = 0; f < nframes; f++)
    {
        if (frame_ref[f] == 0)
        {
            frame_ref[f] = 1;
            memset(&phys_mem[f * page_size], 0, (size_t)page_size * sizeof(uint32_t));
            return f;
        }
    }
    return -1;
}

static void tlb_flush_space(int s)
{
    for (int i = 0; i < tlb_n; i++) { if (tlb[i].valid && tlb[i].space == s) { tlb[i].valid = 0; } }
}

static void tlb_invalidate(int s, int vpn)
{
    for (int i = 0; i < tlb_n; i++) { if (tlb[i].valid && tlb[i].space == s && tlb[i].vpn == vpn) { tlb[i].valid = 0; } }
}

static void tlb_insert(int s, int vpn, int frame, int cow)
{
    if (tlb_n == 0) { return; }
    tlb[tlb_next] = (tlb_t){ 1, s, vpn, frame, cow };
    tlb_next = (tlb_next + 1) % tlb_n;
}

int pg_free_frames(void)
{
    int n = 0;
    for (int f = 0; f < nframes; f++) { if (frame_ref[f] == 0) { n++; } }
    return n;
}

int pg_create_empty_space(int npages)
{
    if (npages <= 0 || npages > PG_MAX_PAGES) { return -1; }
    for (int s = 0; s < PG_MAX_SPACES; s++)
    {
        if (!spaces[s].used) { memset(&spaces[s], 0, sizeof spaces[s]); spaces[s].used = 1; spaces[s].npages = npages; return s; }
    }
    return -1;
}

int pg_create_space(int npages)
{
    if (npages > pg_free_frames()) { return -1; }
    int s = pg_create_empty_space(npages);
    if (s < 0) { return -1; }
    for (int v = 0; v < npages; v++) { spaces[s].pt[v] = (pte_t){ alloc_frame(), 1, 0 }; }
    return s;
}

int pg_map(int s, int vpn, int frame)
{
    if (s < 0 || s >= PG_MAX_SPACES || !spaces[s].used || vpn < 0 || vpn >= spaces[s].npages) { return -1; }
    if (frame < 0 || frame >= nframes || frame_ref[frame] != 0) { return -1; }
    frame_ref[frame] = 1;
    spaces[s].pt[vpn] = (pte_t){ frame, 1, 0 };
    return 0;
}

int pg_fork_space(int parent)
{
    if (parent < 0 || parent >= PG_MAX_SPACES || !spaces[parent].used) { return -1; }
    int child = pg_create_empty_space(spaces[parent].npages);
    if (child < 0) { return -1; }

    for (int v = 0; v < spaces[parent].npages; v++)
    {
        pte_t *p = &spaces[parent].pt[v];
        if (!p->valid) { continue; }
        p->cow = 1;
        spaces[child].pt[v] = *p;
        frame_ref[p->frame]++;
    }
    tlb_flush_space(parent);
    return child;
}

void pg_destroy_space(int s)
{
    if (s < 0 || s >= PG_MAX_SPACES || !spaces[s].used) { return; }
    for (int v = 0; v < spaces[s].npages; v++)
    {
        if (spaces[s].pt[v].valid) { frame_ref[spaces[s].pt[v].frame]--; }
    }
    tlb_flush_space(s);
    memset(&spaces[s], 0, sizeof spaces[s]);
}

int pg_translate(int s, uint32_t logical, int write, uint32_t *phys)
{
    if (s < 0 || s >= PG_MAX_SPACES || !spaces[s].used) { stats.page_faults++; return -1; }

    int vpn = (int)(logical / (uint32_t)page_size);
    int offset = (int)(logical % (uint32_t)page_size);
    if (vpn >= spaces[s].npages || !spaces[s].pt[vpn].valid) { stats.page_faults++; return -1; }

    int frame = -1, cow = 0, hit = 0;
    for (int i = 0; i < tlb_n; i++)
    {
        if (tlb[i].valid && tlb[i].space == s && tlb[i].vpn == vpn) { frame = tlb[i].frame; cow = tlb[i].cow; hit = 1; break; }
    }

    if (hit) { stats.tlb_hits++; }
    else
    {
        stats.tlb_misses++;
        frame = spaces[s].pt[vpn].frame;
        cow = spaces[s].pt[vpn].cow;
        tlb_insert(s, vpn, frame, cow);
    }

    if (write && cow)
    {
        pte_t *p = &spaces[s].pt[vpn];
        if (frame_ref[p->frame] > 1)
        {
            int nf = alloc_frame();
            if (nf < 0) { stats.page_faults++; return -1; }
            memcpy(&phys_mem[nf * page_size], &phys_mem[p->frame * page_size], (size_t)page_size * sizeof(uint32_t));
            frame_ref[p->frame]--;
            p->frame = nf;
            stats.cow_copies++;
        }
        p->cow = 0;
        tlb_invalidate(s, vpn);
        tlb_insert(s, vpn, p->frame, 0);
        frame = p->frame;
    }

    *phys = (uint32_t)(frame * page_size + offset);
    return 0;
}

int pg_read(int s, uint32_t logical, uint32_t *value)
{
    uint32_t phys;
    if (pg_translate(s, logical, 0, &phys) < 0) { return -1; }
    *value = phys_mem[phys];
    return 0;
}

int pg_write(int s, uint32_t logical, uint32_t value)
{
    uint32_t phys;
    if (pg_translate(s, logical, 1, &phys) < 0) { return -1; }
    phys_mem[phys] = value;
    return 0;
}

int pg_frame_of(int s, int vpn)
{
    if (s < 0 || s >= PG_MAX_SPACES || !spaces[s].used || vpn < 0 || vpn >= spaces[s].npages) { return -1; }
    return spaces[s].pt[vpn].valid ? spaces[s].pt[vpn].frame : -1;
}

pg_stats_t pg_stats(void) { return stats; }

int pg_pages_needed(int size) { return (size + page_size - 1) / page_size; }
int pg_internal_frag(int size) { return pg_pages_needed(size) * page_size - size; }

double pg_effective_access_time(double h, double tlb_ns, double mem_ns)
{
    return h * (tlb_ns + mem_ns) + (1.0 - h) * (tlb_ns + 2.0 * mem_ns);
}

long buf_simulate(buf_mode_t mode, int blocks, int io, int cpu, int move)
{
    if (mode == BUF_NONE) { return (long)blocks * (io + cpu); }

    int nbuf = (mode == BUF_SINGLE) ? 1 : 2;
    long dev_free = 0, proc_free = 0;
    long buf_free[2] = { 0, 0 };

    for (int i = 0; i < blocks; i++)
    {
        int b = i % nbuf;
        long start = dev_free > buf_free[b] ? dev_free : buf_free[b];
        long read_end = start + io;
        dev_free = read_end;

        long move_start = read_end > proc_free ? read_end : proc_free;
        long move_end = move_start + move;
        buf_free[b] = move_end;
        proc_free = move_end + cpu;
    }
    return proc_free;
}

void cb_init(cbuf_t *b, int cap)
{
    b->cap = cap > 32 ? 32 : cap;
    b->head = 0;
    b->count = 0;
}

int cb_put(cbuf_t *b, uint32_t v)
{
    if (b->count == b->cap) { return -1; }
    b->data[(b->head + b->count) % b->cap] = v;
    b->count++;
    return 0;
}

int cb_get(cbuf_t *b, uint32_t *v)
{
    if (b->count == 0) { return -1; }
    *v = b->data[b->head];
    b->head = (b->head + 1) % b->cap;
    b->count--;
    return 0;
}
