#include <stdio.h>
#include <math.h>
#include "../kernel/mm.h"

static int fails;
#define CHECK(cond, msg) do { if (cond) printf("  ok    %s\n", msg); \
    else { printf("  FAIL  %s\n", msg); fails++; } } while (0)

int main(void)
{
    printf("fixed partitions: textbook example (100, 500, 200, 300, 600; processes 212, 417, 112, 426)\n");
    {
        int sizes[5] = { 100, 500, 200, 300, 600 };
        int req[4] = { 212, 417, 112, 426 };
        int first[4], best[4], worst[4];

        fp_init(5, sizes);
        for (int i = 0; i < 4; i++) first[i] = fp_alloc(i + 1, req[i], FIT_FIRST);
        CHECK(first[0] == 1 && first[1] == 4 && first[2] == 2 && first[3] == -1,
              "first fit: 212 -> 500, 417 -> 600, 112 -> 200, 426 must wait");

        fp_init(5, sizes);
        for (int i = 0; i < 4; i++) best[i] = fp_alloc(i + 1, req[i], FIT_BEST);
        CHECK(best[0] == 3 && best[1] == 1 && best[2] == 2 && best[3] == 4,
              "best fit: 212 -> 300, 417 -> 500, 112 -> 200, 426 -> 600");
        CHECK(fp_internal_frag() == (300 - 212) + (500 - 417) + (200 - 112) + (600 - 426), "internal fragmentation adds up");

        fp_init(5, sizes);
        for (int i = 0; i < 4; i++) worst[i] = fp_alloc(i + 1, req[i], FIT_WORST);
        CHECK(worst[0] == 4 && worst[1] == 1 && worst[2] == 3 && worst[3] == -1,
              "worst fit: 212 -> 600, 417 -> 500, 112 -> 300, 426 must wait");
    }

    printf("variable partitions: placement, coalescing, external fragmentation, compaction\n");
    {
        vp_init(1000);
        CHECK(vp_alloc(1, 200, FIT_FIRST) == 0 && vp_alloc(2, 300, FIT_FIRST) == 200
              && vp_alloc(3, 150, FIT_FIRST) == 500 && vp_alloc(4, 100, FIT_FIRST) == 650, "A200 B300 C150 D100 are placed one after another");
        vp_free(2);
        vp_free(4);
        CHECK(vp_hole_count() == 2 && vp_total_free() == 650 && vp_largest_hole() == 350, "freeing B and D leaves holes of 300 and 350 (D merged with the tail)");
        CHECK(vp_external_frag() == 300, "external fragmentation: 650 free but the largest block is 350");
        CHECK(vp_alloc(5, 400, FIT_FIRST) == -1, "a request for 400 fails although 650 words are free");

        int moved = vp_compact();
        CHECK(moved == 150 && vp_hole_count() == 1 && vp_largest_hole() == 650, "compaction moves C (150 words) and joins everything into one 650 hole");
        CHECK(vp_alloc(5, 400, FIT_FIRST) == 350, "now the request for 400 succeeds");

        vp_init(1000);
        vp_alloc(1, 200, FIT_FIRST); vp_alloc(2, 300, FIT_FIRST); vp_alloc(3, 150, FIT_FIRST); vp_alloc(4, 100, FIT_FIRST);
        vp_free(2); vp_free(4);
        CHECK(vp_alloc(5, 100, FIT_BEST) == 200, "best fit puts 100 in the 300 hole (the smaller one)");
        vp_init(1000);
        vp_alloc(1, 200, FIT_FIRST); vp_alloc(2, 300, FIT_FIRST); vp_alloc(3, 150, FIT_FIRST); vp_alloc(4, 100, FIT_FIRST);
        vp_free(2); vp_free(4);
        CHECK(vp_alloc(5, 100, FIT_WORST) == 650, "worst fit puts 100 in the 350 hole (the larger one)");
    }

    printf("paging: the textbook page table (page size 4, pages 0..3 -> frames 5, 6, 1, 2)\n");
    {
        pg_init(4, 8, 4);
        int s = pg_create_empty_space(4);
        pg_map(s, 0, 5); pg_map(s, 1, 6); pg_map(s, 2, 1); pg_map(s, 3, 2);
        uint32_t phys;
        CHECK(pg_translate(s, 0, 0, &phys) == 0 && phys == 20, "logical 0  -> page 0, offset 0 -> physical 20");
        CHECK(pg_translate(s, 3, 0, &phys) == 0 && phys == 23, "logical 3  -> physical 23");
        CHECK(pg_translate(s, 4, 0, &phys) == 0 && phys == 24, "logical 4  -> page 1 -> physical 24");
        CHECK(pg_translate(s, 13, 0, &phys) == 0 && phys == 9, "logical 13 -> page 3, offset 1 -> physical 9");
        CHECK(pg_translate(s, 16, 0, &phys) == -1, "logical 16 is outside the address space: fault");
        CHECK(pg_pages_needed(10) == 3 && pg_internal_frag(10) == 2, "a 10-word process needs 3 pages and wastes 2 words in the last one");
    }

    printf("TLB: hits, misses, effective access time\n");
    {
        pg_init(4, 8, 2);
        int s = pg_create_space(4);
        uint32_t phys;
        pg_translate(s, 0, 0, &phys);
        pg_translate(s, 1, 0, &phys);
        pg_translate(s, 2, 0, &phys);
        pg_translate(s, 3, 0, &phys);
        pg_stats_t st = pg_stats();
        CHECK(st.tlb_misses == 1 && st.tlb_hits == 3, "four accesses to the same page: 1 miss, then 3 hits");
        pg_translate(s, 4, 0, &phys);
        pg_translate(s, 8, 0, &phys);
        pg_translate(s, 12, 0, &phys);
        pg_translate(s, 0, 0, &phys);
        st = pg_stats();
        CHECK(st.tlb_misses == 5, "a 2-entry TLB cannot hold 4 pages: the loop over them misses every time (FIFO)");
        double eat = pg_effective_access_time(0.8, 20.0, 100.0);
        CHECK(fabs(eat - 140.0) < 1e-9, "80% hit ratio, TLB 20 ns, memory 100 ns: effective access time 140 ns");
    }

    printf("copy-on-write fork\n");
    {
        pg_init(4, 8, 4);
        int parent = pg_create_space(3);
        pg_write(parent, 0, 111);
        pg_write(parent, 5, 222);
        int free_before = pg_free_frames();
        int child = pg_fork_space(parent);
        CHECK(pg_free_frames() == free_before, "fork copies no memory: both spaces share the same frames");
        CHECK(pg_frame_of(parent, 0) == pg_frame_of(child, 0), "same physical frame for page 0");

        uint32_t v;
        pg_read(child, 0, &v);
        CHECK(v == 111, "the child sees the parent's data");

        pg_write(child, 0, 999);
        pg_read(child, 0, &v);
        uint32_t pv;
        pg_read(parent, 0, &pv);
        CHECK(v == 999 && pv == 111, "after the child writes, the child has its own copy and the parent is unchanged");
        CHECK(pg_frame_of(parent, 0) != pg_frame_of(child, 0), "the written page now has two different frames");
        CHECK(pg_frame_of(parent, 1) == pg_frame_of(child, 1), "untouched pages are still shared");
        CHECK(pg_stats().cow_copies == 1 && pg_free_frames() == free_before - 1, "exactly one page was copied");
        pg_destroy_space(child);
        CHECK(pg_free_frames() == free_before, "destroying the child gives its private frame back");
    }

    printf("buffering: none, single, double (I/O 10, processing 6, copy 2 per block)\n");
    {
        long n0 = buf_simulate(BUF_NONE, 20, 10, 6, 2), n1 = buf_simulate(BUF_NONE, 21, 10, 6, 2);
        long s0 = buf_simulate(BUF_SINGLE, 20, 10, 6, 2), s1 = buf_simulate(BUF_SINGLE, 21, 10, 6, 2);
        long d0 = buf_simulate(BUF_DOUBLE, 20, 10, 6, 2), d1 = buf_simulate(BUF_DOUBLE, 21, 10, 6, 2);
        printf("        cost per extra block: none %ld, single %ld, double %ld\n", n1 - n0, s1 - s0, d1 - d0);
        CHECK(n1 - n0 == 16, "no buffering: I/O + processing = 16 per block");
        CHECK(s1 - s0 == 12, "single buffer: max(processing, I/O) + copy = 12 per block");
        CHECK(d1 - d0 == 10, "double buffer: max(processing + copy, I/O) = 10 per block");
        CHECK(buf_simulate(BUF_DOUBLE, 100, 10, 6, 2) < buf_simulate(BUF_SINGLE, 100, 10, 6, 2)
              && buf_simulate(BUF_SINGLE, 100, 10, 6, 2) < buf_simulate(BUF_NONE, 100, 10, 6, 2), "total time: double < single < none");
    }

    printf("circular buffer\n");
    {
        cbuf_t b;
        cb_init(&b, 3);
        uint32_t v;
        CHECK(cb_put(&b, 1) == 0 && cb_put(&b, 2) == 0 && cb_put(&b, 3) == 0 && cb_put(&b, 4) == -1, "holds 3 items, the fourth is refused");
        CHECK(cb_get(&b, &v) == 0 && v == 1, "FIFO: first out is 1");
        CHECK(cb_put(&b, 4) == 0, "space freed, so 4 fits (the head wrapped around)");
        cb_get(&b, &v); cb_get(&b, &v);
        CHECK(cb_get(&b, &v) == 0 && v == 4 && cb_get(&b, &v) == -1, "order 2, 3, 4 preserved; then empty");
    }

    printf(fails ? "\n%d FAILED\n" : "\nall ok\n", fails);
    return fails != 0;
}
