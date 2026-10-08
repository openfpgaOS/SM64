#ifndef SM64_PERF_POCKET_H
#define SM64_PERF_POCKET_H

#include <stdint.h>

#ifndef SM64_PERF_DIAG
#define SM64_PERF_DIAG 0
#endif

/* FPS/frame timing is the default diagnostic mode. Opt in to the detailed
 * P3 renderer buckets when investigating a specific subsystem; those scopes
 * add branches/register pressure even on frames that are not sampled. */
#ifndef SM64_PERF_DETAILS
#define SM64_PERF_DETAILS 0
#endif

/* Exclusive CPU wall-time buckets. SEND includes backend conversion,
 * command packing, MMIO uploads and any ring stalls; it is not GPU busy time.
 * TEX includes SDRAM publication; SYNC isolates its reuse fence. */
enum Sm64PerfBucket {
    SM64_PERF_DL, SM64_PERF_VTX, SM64_PERF_TRI, SM64_PERF_MAT,
    SM64_PERF_TEX, SM64_PERF_SEND, SM64_PERF_SYNC, SM64_PERF_MISC,
    SM64_PERF_WAIT,
    /* Subdivide only time previously charged to VTX. Keep the first nine
     * categories and the first 30 snapshot words compatible with P2. */
    SM64_PERF_VTX_MATRIX, SM64_PERF_VTX_PREP,
    SM64_PERF_VTX_ATTR, SM64_PERF_VTX_CPU, SM64_PERF_BUCKETS
};

enum { SM64_PERF_LEGACY_BUCKETS=SM64_PERF_WAIT+1, SM64_PERF_VERTEX_PARTS=5 };
enum Sm64PerfVertexCount {
    SM64_PERF_RAW, SM64_PERF_CPU, SM64_PERF_OUT, SM64_PERF_RECOVER,
    SM64_PERF_VERTEX_COUNTS
};

/* F7/F8 sample only these outer renderer entry points. These are host wall
 * times with measured ring/DMA/SDK-fence waits removed, not pure CPU work.
 * They include command publication (F8 COPY); their sparse-frame averages
 * must not be subtracted from all-frame COPY, HOST or REST averages. */
enum Sm64PerfTopBucket { SM64_PERF_TOP_VERTEX, SM64_PERF_TOP_TRIANGLE, SM64_PERF_TOP_BUCKETS };

#if SM64_PERF_DIAG
#ifdef OF_PC
#include "of_timer.h"
static inline uint32_t sm64_perf_clock(void) { return of_time_us(); }
#else
static inline uint32_t sm64_perf_clock(void) {
    return *(volatile uint32_t *)0x40000004;
}
#endif
extern unsigned sm64_perf_detail_active;
struct Sm64PerfDetail {
    unsigned bucket,depth,parents[32];
    uint32_t stamp,ticks[SM64_PERF_BUCKETS];
    uint32_t vertices[SM64_PERF_VERTEX_COUNTS];
};
extern struct Sm64PerfDetail sm64_perf_detail;
#if SM64_PERF_DETAILS
static inline __attribute__((always_inline)) void sm64_perf_enter(unsigned bucket) {
    /* No tokens stay live in the renderer's hot functions. This avoids
     * register spills even on the seven frames that are not sampled. */
    if(sm64_perf_detail.depth==32) {sm64_perf_detail_active=0;return;}
    unsigned previous=sm64_perf_detail.bucket;
    sm64_perf_detail.parents[sm64_perf_detail.depth++]=previous;
    if(previous==bucket)return;
    uint32_t now=sm64_perf_clock();
    sm64_perf_detail.ticks[previous]+=now-sm64_perf_detail.stamp;
    sm64_perf_detail.stamp=now;sm64_perf_detail.bucket=bucket;
}

static inline __attribute__((always_inline)) void sm64_perf_leave(void) {
    if(!sm64_perf_detail.depth) {sm64_perf_detail_active=0;return;}
    unsigned previous=sm64_perf_detail.parents[--sm64_perf_detail.depth];
    if(previous==sm64_perf_detail.bucket)return;
    uint32_t now=sm64_perf_clock();
    sm64_perf_detail.ticks[sm64_perf_detail.bucket]+=now-sm64_perf_detail.stamp;
    sm64_perf_detail.stamp=now;sm64_perf_detail.bucket=previous;
}


/* Route counts use the same sampled frames as the detailed timings. Avoid
 * per-vertex timer reads: counts are added once per load or reconstruction. */
static inline void sm64_perf_count(unsigned route,unsigned count) {
    if(__builtin_expect(sm64_perf_detail_active,0))sm64_perf_detail.vertices[route]+=count;
}
#define SM64_PERF_COUNT(route,count) sm64_perf_count(route,count)


static inline unsigned sm64_perf_scope_begin(unsigned bucket) {
    if(__builtin_expect(sm64_perf_detail_active,0))sm64_perf_enter(bucket);
    return 0;
}
static inline void sm64_perf_scope_end(unsigned *unused) {
    (void)unused;
    if(__builtin_expect(sm64_perf_detail_active,0))sm64_perf_leave();
}
/* GCC cleanup restores the parent on every return/break/goto leaving scope.
 * Same-bucket recursion is free of timer reads. Inactive frames only test a
 * flag; PERF_DIAG=0 removes even that test. Use once per lexical scope. */
#define SM64_PERF_SCOPE(bucket) \
    unsigned sm64_perf_unused __attribute__((cleanup(sm64_perf_scope_end))) = \
        sm64_perf_scope_begin(bucket)
#else
#define SM64_PERF_SCOPE(bucket) ((void)0)
#define SM64_PERF_COUNT(route,count) ((void)0)
#endif

/* Keep helper state out of hot renderer stack frames. The cleanup wrapper
 * has no live token and restores nesting on every early return. P3 remains
 * a separate opt-in mode; enabling it does not stack both profilers. */
#if !SM64_PERF_DETAILS
extern unsigned sm64_perf_top_active;
void sm64_perf_top_enter(unsigned bucket) __attribute__((noinline,cold));
void sm64_perf_top_leave(void) __attribute__((noinline,cold));
static inline unsigned sm64_perf_top_begin(unsigned bucket) {
    if(__builtin_expect(sm64_perf_top_active,0))sm64_perf_top_enter(bucket);
    return 0;
}
static inline void sm64_perf_top_end(unsigned *unused) {
    (void)unused;
    if(__builtin_expect(sm64_perf_top_active,0))sm64_perf_top_leave();
}
#define SM64_PERF_TOP_SCOPE(bucket) \
    unsigned sm64_perf_top_unused __attribute__((cleanup(sm64_perf_top_end))) = \
        sm64_perf_top_begin(bucket)
#else
#define SM64_PERF_TOP_SCOPE(bucket) ((void)0)
#endif

void sm64_perf_render_begin(uint32_t begin);
uint32_t sm64_perf_step_begin(void);
void sm64_perf_step_end(uint32_t begin, uint32_t game_end,
                        uint32_t audio_end, uint32_t end);
void sm64_perf_render_end(uint32_t begin, uint32_t end);
uint32_t sm64_perf_input(uint32_t buttons);
void sm64_perf_draw(void);
#else
#define SM64_PERF_SCOPE(bucket) ((void)0)
#define SM64_PERF_COUNT(route,count) ((void)0)
#define SM64_PERF_TOP_SCOPE(bucket) ((void)0)
static inline void sm64_perf_render_begin(uint32_t begin) { (void)begin; }
static inline uint32_t sm64_perf_clock(void) { return 0; }
static inline uint32_t sm64_perf_step_begin(void) { return 0; }
static inline void sm64_perf_step_end(uint32_t a,uint32_t b,uint32_t c,uint32_t d) {
    (void)a;(void)b;(void)c;(void)d;
}
static inline void sm64_perf_render_end(uint32_t a,uint32_t b) {(void)a;(void)b;}
static inline uint32_t sm64_perf_input(uint32_t buttons) { return buttons; }
static inline void sm64_perf_draw(void) { }
#endif
#endif
