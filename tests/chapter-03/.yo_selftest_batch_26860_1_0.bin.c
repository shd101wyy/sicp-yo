#define _DEFAULT_SOURCE
#define _GNU_SOURCE  // Needed for sched_getcpu() on Linux

#include <math.h>
#include <stdatomic.h>
#include <string.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <fcntl.h>
#include <stdbool.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/random.h>

_Noreturn static inline void __yo_abort(void) {
  fflush(stdout);
  abort();
}

// Using system allocator
#define __yo_malloc malloc
#define __yo_calloc calloc
#define __yo_realloc realloc
#define __yo_free free
#define __yo_aligned_alloc aligned_alloc
#define __YO_ALIGNED_FREE_1(p) free(p)
#define __YO_ALIGNED_FREE_2(p, a) free(p)
#define __YO_ALIGNED_FREE_PICK(_1, _2, NAME, ...) NAME
#define __yo_aligned_free(...) __YO_ALIGNED_FREE_PICK(__VA_ARGS__, __YO_ALIGNED_FREE_2, __YO_ALIGNED_FREE_1, 0)(__VA_ARGS__)
void __yo_alloc_fail(size_t size);

static inline size_t __yo_idx_chk(size_t i, size_t n, const char* f, int r, int c) {
  if (i >= n) {
    fflush(stdout); fprintf(stderr, "index out of bounds: %zu not in [0, %zu) (at %s:%d:%d)\n", i, n, f, r, c);
    __yo_abort();
  }
  return i;
}

static inline void __yo_div_guard(long long a, long long b, long long tmin, const char* f, int r, int c) {
  if (b == 0 || (a == tmin && b == -1)) {
    fflush(stdout); fprintf(stderr, "integer division or remainder by zero%s (at %s:%d:%d)\n", (b == 0) ? "" : " (MIN / -1)", f, r, c);
    __yo_abort();
  }
}

static inline void __yo_div_guard_u(unsigned long long b, const char* f, int r, int c) {
  if (b == 0) {
    fflush(stdout); fprintf(stderr, "integer division or remainder by zero (at %s:%d:%d)\n", f, r, c);
    __yo_abort();
  }
}

#if defined(__GNUC__) || defined(__clang__)
__attribute__((noinline, cold))
#endif
_Noreturn static inline void __yo_ovf_trap(const char* what, const char* f, int r, int c) {
  fflush(stdout); fprintf(stderr, "integer %s overflow (at %s:%d:%d)\n", what, f, r, c);
  __yo_abort();
}

static inline long long __yo_add_chk_s(long long a, long long b, long long lo, long long hi, const char* f, int r, int c) {
  long long rr = a + b;
  if (rr < lo || rr > hi) {
    __yo_ovf_trap("addition", f, r, c);
  }
  return rr;
}

static inline long long __yo_sub_chk_s(long long a, long long b, long long lo, long long hi, const char* f, int r, int c) {
  long long rr = a - b;
  if (rr < lo || rr > hi) {
    __yo_ovf_trap("subtraction", f, r, c);
  }
  return rr;
}

static inline long long __yo_mul_chk_s(long long a, long long b, long long lo, long long hi, const char* f, int r, int c) {
  long long rr = a * b;
  if (rr < lo || rr > hi) {
    __yo_ovf_trap("multiplication", f, r, c);
  }
  return rr;
}

static inline unsigned long long __yo_add_chk_u(unsigned long long a, unsigned long long b, unsigned long long hi, const char* f, int r, int c) {
  unsigned long long rr = a + b;
  if (rr > hi) {
    __yo_ovf_trap("addition", f, r, c);
  }
  return rr;
}

static inline unsigned long long __yo_sub_chk_u(unsigned long long a, unsigned long long b, unsigned long long hi, const char* f, int r, int c) {
  unsigned long long rr = a - b;
  (void)hi;
  if (a < b) {
    __yo_ovf_trap("subtraction", f, r, c);
  }
  return rr;
}

static inline unsigned long long __yo_mul_chk_u(unsigned long long a, unsigned long long b, unsigned long long hi, const char* f, int r, int c) {
  unsigned long long rr = a * b;
  (void)hi;
  if (b != 0 && rr / b != a) {
    __yo_ovf_trap("multiplication", f, r, c);
  }
  return rr;
}

static inline int64_t __yo_add_chk_s64(int64_t a, int64_t b, const char* f, int r, int c) {
  int64_t rr = (int64_t)((uint64_t)a + (uint64_t)b);
  if (((a ^ rr) & (b ^ rr)) < 0) {
    __yo_ovf_trap("addition", f, r, c);
  }
  return rr;
}

static inline int64_t __yo_sub_chk_s64(int64_t a, int64_t b, const char* f, int r, int c) {
  int64_t rr = (int64_t)((uint64_t)a - (uint64_t)b);
  if (((a ^ b) & (a ^ rr)) < 0) {
    __yo_ovf_trap("subtraction", f, r, c);
  }
  return rr;
}

static inline int64_t __yo_mul_chk_s64(int64_t a, int64_t b, const char* f, int r, int c) {
  int64_t rr = (int64_t)((uint64_t)a * (uint64_t)b);
  int ovf = 0;
  if (a > 0) {
    ovf = (b > 0) ? (a > (INT64_MAX / b)) : (b < (INT64_MIN / a));
  } else if (a < 0) {
    ovf = (b > 0) ? (a < (INT64_MIN / b)) : (b < (INT64_MAX / a));
  }
  if (ovf) {
    __yo_ovf_trap("multiplication", f, r, c);
  }
  return rr;
}

static inline uint64_t __yo_add_chk_u64(uint64_t a, uint64_t b, const char* f, int r, int c) {
  uint64_t rr = a + b;
  if (rr < a) {
    __yo_ovf_trap("addition", f, r, c);
  }
  return rr;
}

static inline uint64_t __yo_sub_chk_u64(uint64_t a, uint64_t b, const char* f, int r, int c) {
  if (a < b) {
    __yo_ovf_trap("subtraction", f, r, c);
  }
  return a - b;
}

static inline uint64_t __yo_mul_chk_u64(uint64_t a, uint64_t b, const char* f, int r, int c) {
  uint64_t rr = a * b;
  if (b != 0 && rr / b != a) {
    __yo_ovf_trap("multiplication", f, r, c);
  }
  return rr;
}

static inline long long __yo_neg_chk_s(long long a, long long lo, const char* f, int r, int c) {
  if (a == lo) {
    __yo_ovf_trap("negation", f, r, c);
  }
  return -a;
}

static inline int64_t __yo_neg_chk_s64(int64_t a, const char* f, int r, int c) {
  if (a == INT64_MIN) {
    __yo_ovf_trap("negation", f, r, c);
  }
  return (int64_t)(0 - (uint64_t)a);
}

static inline long long __yo_sh_chk(long long sh, long long bits, const char* f, int r, int c) {
  if (sh < 0 || sh >= bits) {
    fflush(stdout); fprintf(stderr, "shift count out of range: %lld not in [0, %lld) (at %s:%d:%d)\n", sh, bits, f, r, c);
    __yo_abort();
  }
  return sh;
}

static inline int64_t __yo_sat_i64(double v, int64_t lo, int64_t hi) {
  if (v != v) return 0;
  if (v <= (double)lo) return lo;
  if (v >= (double)hi) return hi;
  return (int64_t)v;
}

static inline uint64_t __yo_sat_u64(double v, uint64_t hi) {
  if (v != v) return 0;
  if (v <= 0.0) return 0;
  if (v >= (double)hi) return hi;
  return (uint64_t)v;
}

static inline void* __yo_rc_alloc(size_t size) {
  void* p = __yo_malloc(size);
  if (p == NULL) __yo_alloc_fail(size);
#if (defined(__GNUC__) || defined(__clang__)) && !defined(__wasm__)
  // Callers zero the object right after (every constructor memsets it), and
  // clang fuses malloc + memset into calloc — which glibc serves off its slow
  // path, bypassing the tcache: a cold await cost 852 instructions instead of
  // 495 (plans/archive/ASYNC_STATE_MACHINE_GENERATION.md §3.4). An empty asm that
  // "uses" the pointer keeps the two calls apart; it emits no instruction.
  __asm__ volatile("" : "+r"(p));
#endif
  return p;
}


// Module (self-hosted codegen)

// Future state enum - shared by all Future types
typedef enum {
  __YO_FUTURE_RUNNING = 0,
  __YO_FUTURE_COMPLETED = 1,
  __YO_FUTURE_ERROR = 2
} __yo_future_state_t;

// Debug flag for parallelism operations - use --debug-parallelism flag to enable
// #define __YO_DEBUG_PARALLELISM 1

#ifdef __YO_DEBUG_PARALLELISM
  #define PARALLELISM_DEBUG(...) fprintf(stderr, __VA_ARGS__)
#else
  #define PARALLELISM_DEBUG(...)
#endif

// Debug flag for async/await operations - use --debug-async-await flag to enable
// #define __YO_DEBUG_ASYNC_AWAIT 1

#ifdef __YO_DEBUG_ASYNC_AWAIT
  #define ASYNC_DEBUG(...) fprintf(stderr, "ASYNC: " __VA_ARGS__)
#else
  #define ASYNC_DEBUG(...)
#endif

// Thread synchronization (POSIX)
#include <pthread.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <errno.h>
#include <time.h>
#include <sys/types.h>
#include <sys/sysctl.h>
typedef pthread_mutex_t __YO_THREAD_SYNC_TYPE;
typedef pthread_cond_t __YO_COND_TYPE;
typedef pthread_t __YO_THREAD_TYPE;
#define __YO_THREAD_SYNC_INIT PTHREAD_MUTEX_INITIALIZER
#define __YO_THREAD_SYNC_LOCK(m) pthread_mutex_lock(m)
#define __YO_THREAD_SYNC_UNLOCK(m) pthread_mutex_unlock(m)
#define __YO_COND_INIT PTHREAD_COND_INITIALIZER
#define __yo_mutex_init(m) pthread_mutex_init(m, NULL)
#define __yo_mutex_destroy(m) pthread_mutex_destroy(m)
#define __yo_mutex_lock(m) pthread_mutex_lock(m)
#define __yo_mutex_unlock(m) pthread_mutex_unlock(m)
// EBUSY (not 0) is the "someone else holds it" answer, and every other
// non-zero return is also a failure to acquire, so success is exactly == 0.
#define __yo_mutex_trylock(m) (pthread_mutex_trylock(m) == 0)
#define __yo_cond_destroy(c) pthread_cond_destroy(c)
#define __yo_cond_wait(c, m) pthread_cond_wait(c, m)
#define __yo_cond_signal(c) pthread_cond_signal(c)
#define __yo_cond_broadcast(c) pthread_cond_broadcast(c)
// A timed condvar wait must not be lengthened or cut short by a wall-clock
// step, so it runs off a MONOTONIC clock wherever the platform allows it. The
// clock is a property of the CONDVAR, not of the wait: pthread_cond_timedwait
// interprets its absolute deadline with the clock the condvar was created
// with, so __yo_cond_init below and the deadline read in __yo_cond_timedwait
// MUST agree - hence one macro naming the clock for both.
#if defined(__APPLE__)
  // macOS has no pthread_condattr_setclock. It does have the RELATIVE wait,
  // which needs no deadline arithmetic and no clock agreement at all.
  #define __YO_COND_RELATIVE_WAIT 1
  #define __YO_COND_CLOCKID CLOCK_REALTIME
#elif defined(__linux__) && defined(CLOCK_MONOTONIC)
  #define __YO_COND_RELATIVE_WAIT 0
  #define __YO_COND_MONOTONIC 1
  #define __YO_COND_CLOCKID CLOCK_MONOTONIC
#else
  // wasm and anything else without condattr clock selection: the wall clock
  // for BOTH halves, which is still correct absent a clock step.
  #define __YO_COND_RELATIVE_WAIT 0
  #define __YO_COND_CLOCKID CLOCK_REALTIME
#endif
static inline void __yo_cond_init(__YO_COND_TYPE* c) {
#if defined(__YO_COND_MONOTONIC)
  pthread_condattr_t attr;
  if (pthread_condattr_init(&attr) == 0) {
    if (pthread_condattr_setclock(&attr, __YO_COND_CLOCKID) == 0) {
      int rc = pthread_cond_init(c, &attr);
      pthread_condattr_destroy(&attr);
      if (rc == 0) return;
    } else {
      pthread_condattr_destroy(&attr);
    }
  }
  // Fall through to the default clock: a condvar that exists on the wall clock
  // beats one that failed to initialize.
#endif
  pthread_cond_init(c, NULL);
}
// Wait until signalled or until timeout_ns elapse. True means the wait ended
// in a wake (possibly SPURIOUS - the caller re-checks its predicate either
// way, which is the condvar contract); false means it genuinely timed out.
static inline bool __yo_cond_timedwait(__YO_COND_TYPE* c, __YO_THREAD_SYNC_TYPE* m, int64_t timeout_ns) {
  int rc;
  if (timeout_ns < 0) timeout_ns = 0;
#if __YO_COND_RELATIVE_WAIT
  {
    struct timespec rel;
    rel.tv_sec = (time_t)(timeout_ns / 1000000000LL);
    rel.tv_nsec = (long)(timeout_ns % 1000000000LL);
    rc = pthread_cond_timedwait_relative_np(c, m, &rel);
  }
#else
  {
    struct timespec deadline;
    int64_t nsec;
    clock_gettime(__YO_COND_CLOCKID, &deadline);
    // Carry the nanosecond sum into seconds. tv_nsec must stay in [0, 1e9) or
    // pthread_cond_timedwait returns EINVAL and the wait never happens at all
    // - which looks exactly like an instant timeout.
    nsec = (int64_t)deadline.tv_nsec + (timeout_ns % 1000000000LL);
    deadline.tv_sec += (time_t)((timeout_ns / 1000000000LL) + (nsec / 1000000000LL));
    deadline.tv_nsec = (long)(nsec % 1000000000LL);
    rc = pthread_cond_timedwait(c, m, &deadline);
  }
#endif
  return rc != ETIMEDOUT;
}
#define __yo_raw_thread_create(t, func, arg) pthread_create(t, NULL, func, arg)
#define __yo_raw_thread_join(t) pthread_join(t, NULL)
#define __yo_raw_thread_detach(t) pthread_detach(t)
// See the Windows branch: the zero handle __yo_thread_spawn hands back when
// thread creation failed must not reach pthread_join. pthread_t is opaque in
// POSIX, but this runtime already zero-initializes it on that path, so a scalar
// compare is the convention here.
#define __YO_THREAD_HANDLE_IS_NULL(t) ((t) == (pthread_t)0)
#define __yo_thread_self() ((uintptr_t)pthread_self())

// Thread handle type for parallelism - value type, stack allocated
typedef struct __yo_thread_t {
  __YO_THREAD_TYPE handle;
} __yo_thread_t;

// Thread callback type for spawn
typedef void (*__yo_thread_fn)(void* closure);

// Worker pool handle (std/thread's ThreadPool): the pool's state is defined
// with the parallelism runtime.
typedef struct __yo_worker_pool_s* __yo_worker_pool_t;

static __YO_THREAD_SYNC_TYPE __yo_mutex_create(void);
static __YO_COND_TYPE __yo_cond_create(void);

#include <stdatomic.h>
// How many OS threads this process has EVER spawned.
//
// The async loop reads it to decide whether a live waker could be fired from
// outside its own world. The wake-deadlock report's premise is "in a
// single-threaded loop nothing can fire it" — true, and the moment a second
// thread exists it stops being true, so the loop must wait rather than report.
// Defined here, beside the threading primitives, because the async core and
// the parallelism runtime are emitted independently and either can be present
// without the other.
static _Atomic size_t __yo_threads_ever_spawned = 0;
// YO_REPORT_SPAWNS=1 prints, at exit, how many threads and pool tasks the
// process spawned. The ThreadSanitizer gate uses it to reject a HOLLOW run —
// TSan reports nothing on a program that never spawned a second thread
// (plans/archive/PARALLELISM_SOUNDNESS.md Phase 7).
static void __yo_report_spawns_at_exit(void) {
  fprintf(stderr, "yo: spawns=%zu\n", (size_t)atomic_load(&__yo_threads_ever_spawned));
}
static inline void __yo_note_spawn(void) {
  if (atomic_fetch_add(&__yo_threads_ever_spawned, 1) == 0) {
    const char* v = getenv("YO_REPORT_SPAWNS");
    if (v && v[0] && v[0] != '0') {
      atexit(__yo_report_spawns_at_exit);
    }
  }
}
// A program built with -DYO_ASYNC_STATS (`yo compile -D YO_ASYNC_STATS`, or
// `add_c_flags("-DYO_ASYNC_STATS")` on a build.yo artifact) prints, at exit,
// what the async lowering allocated and started when it runs with
// YO_ASYNC_STATS=1 (plans/backlog/ALLOCATION_FREE_ASYNC.md, AFA-0). The hooks
// are `__YO_ASYNC_STAT(<counter>)` at each allocation and start site; the
// variable is read once, by `__yo_async_stats_init` at the top of `main`.
// Counters are atomic because every thread runs its own loop. Without the
// define every hook is `((void)0)` and the program is the one it was before.
//   sm_cells / sync_cells   state-machine and no-await futures built (one heap cell each)
//   io_cells                I/O, park, yield, join-wait and completed futures built
//   cell_starts             cold futures started in their own cell: an await
//                           site, a spawn, or a sync-context await
//   embedded_starts         frames started inside their parent's block
//   ops_in_place            operations started in the frame that awaits them
//                           (AFA-8: an in-place IoVTable entry or a join wait)
//   fused_awaits            await sites that ran a wrapper's body in the caller
//   spawns / roots          tasks started by `io.spawn`, and by a sync-context await
#ifdef YO_ASYNC_STATS
enum {
  __YO_AS_SM_CELLS,
  __YO_AS_SYNC_CELLS,
  __YO_AS_IO_CELLS,
  __YO_AS_CELL_STARTS,
  __YO_AS_EMBEDDED_STARTS,
  __YO_AS_FUSED_AWAITS,
  __YO_AS_SPAWNS,
  __YO_AS_ROOTS,
  __YO_AS_OPS_IN_PLACE,
  __YO_AS_COUNT
};
static int __yo_async_stats_on = 0;
static _Atomic size_t __yo_async_stats_counts[__YO_AS_COUNT];
#define __YO_ASYNC_STAT(k) \
  do { \
    if (__yo_async_stats_on) atomic_fetch_add_explicit(&__yo_async_stats_counts[k], 1, memory_order_relaxed); \
  } while (0)
static void __yo_async_stats_report(void) {
  size_t c[__YO_AS_COUNT];
  for (int i = 0; i < __YO_AS_COUNT; i++) c[i] = atomic_load_explicit(&__yo_async_stats_counts[i], memory_order_relaxed);
  size_t cells = c[__YO_AS_SM_CELLS] + c[__YO_AS_SYNC_CELLS] + c[__YO_AS_IO_CELLS];
  size_t tasks = c[__YO_AS_SPAWNS] + c[__YO_AS_ROOTS];
  fprintf(stderr, "yo: async-stats sm_cells=%zu sync_cells=%zu io_cells=%zu cell_starts=%zu embedded_starts=%zu fused_awaits=%zu spawns=%zu roots=%zu ops_in_place=%zu", c[__YO_AS_SM_CELLS], c[__YO_AS_SYNC_CELLS], c[__YO_AS_IO_CELLS], c[__YO_AS_CELL_STARTS], c[__YO_AS_EMBEDDED_STARTS], c[__YO_AS_FUSED_AWAITS], c[__YO_AS_SPAWNS], c[__YO_AS_ROOTS], c[__YO_AS_OPS_IN_PLACE]);
  if (tasks == 0) fprintf(stderr, " cells_per_task=n/a\n");
  else fprintf(stderr, " cells_per_task=%.2f\n", (double)cells / (double)tasks);
}
static inline void __yo_async_stats_init(void) {
  const char* v = getenv("YO_ASYNC_STATS");
  if (v && v[0] && v[0] != '0') {
    __yo_async_stats_on = 1;
    atexit(__yo_async_stats_report);
  }
}
#else
#define __YO_ASYNC_STAT(k) ((void)0)
static inline void __yo_async_stats_init(void) {}
#endif
static inline int __yo_atomic_load_int(_Atomic int* obj, memory_order order) {
  return atomic_load_explicit(obj, order);
}
static inline void __yo_atomic_store_int(_Atomic int* obj, int desired, memory_order order) {
  atomic_store_explicit(obj, desired, order);
}
static inline int __yo_atomic_exchange_int(_Atomic int* obj, int desired, memory_order order) {
  return atomic_exchange_explicit(obj, desired, order);
}
static inline bool __yo_atomic_compare_exchange_int(
  _Atomic int* obj, int* expected, int desired,
  memory_order success, memory_order failure
) {
  return atomic_compare_exchange_strong_explicit(obj, expected, desired, success, failure);
}

static inline size_t __yo_atomic_load_size_t(_Atomic size_t* obj, memory_order order) {
  return atomic_load_explicit(obj, order);
}
static inline void __yo_atomic_store_size_t(_Atomic size_t* obj, size_t desired, memory_order order) {
  atomic_store_explicit(obj, desired, order);
}
static inline size_t __yo_atomic_exchange_size_t(_Atomic size_t* obj, size_t desired, memory_order order) {
  return atomic_exchange_explicit(obj, desired, order);
}
static inline bool __yo_atomic_compare_exchange_size_t(
  _Atomic size_t* obj, size_t* expected, size_t desired,
  memory_order success, memory_order failure
) {
  return atomic_compare_exchange_strong_explicit(obj, expected, desired, success, failure);
}
static inline size_t __yo_atomic_fetch_add_size_t(_Atomic size_t* obj, size_t operand, memory_order order) {
  return atomic_fetch_add_explicit(obj, operand, order);
}
static inline size_t __yo_atomic_fetch_sub_size_t(_Atomic size_t* obj, size_t operand, memory_order order) {
  return atomic_fetch_sub_explicit(obj, operand, order);
}

static inline long long __yo_atomic_load_llong(_Atomic long long* obj, memory_order order) {
  return atomic_load_explicit(obj, order);
}
static inline void __yo_atomic_store_llong(_Atomic long long* obj, long long desired, memory_order order) {
  atomic_store_explicit(obj, desired, order);
}
static inline long long __yo_atomic_exchange_llong(_Atomic long long* obj, long long desired, memory_order order) {
  return atomic_exchange_explicit(obj, desired, order);
}
static inline bool __yo_atomic_compare_exchange_llong(
  _Atomic long long* obj, int64_t* expected, int64_t desired,
  memory_order success, memory_order failure
) {
  /* expected is the caller's int64_t (Yo *i64). On Linux/glibc int64_t is
     long, a DIFFERENT type from long long even at the same width, so the
     pointer cannot be handed to the generic straight: go through a local of
     the atomic's own type and write the observed value back. */
  long long observed = (long long)*expected;
  bool ok = atomic_compare_exchange_strong_explicit(obj, &observed, (long long)desired, success, failure);
  *expected = (int64_t)observed;
  return ok;
}

static inline int8_t __yo_atomic_load_schar(_Atomic signed char* obj, memory_order order) {
  return atomic_load_explicit(obj, order);
}
static inline void __yo_atomic_store_schar(_Atomic signed char* obj, int8_t desired, memory_order order) {
  atomic_store_explicit(obj, desired, order);
}
static inline int8_t __yo_atomic_exchange_schar(_Atomic signed char* obj, int8_t desired, memory_order order) {
  return atomic_exchange_explicit(obj, desired, order);
}
static inline bool __yo_atomic_compare_exchange_schar(
  _Atomic signed char* obj, int8_t* expected, int8_t desired,
  memory_order success, memory_order failure
) { return atomic_compare_exchange_strong_explicit(obj, expected, desired, success, failure); }

static inline int16_t __yo_atomic_load_short(_Atomic short* obj, memory_order order) {
  return atomic_load_explicit(obj, order);
}
static inline void __yo_atomic_store_short(_Atomic short* obj, int16_t desired, memory_order order) {
  atomic_store_explicit(obj, desired, order);
}
static inline int16_t __yo_atomic_exchange_short(_Atomic short* obj, int16_t desired, memory_order order) {
  return atomic_exchange_explicit(obj, desired, order);
}
static inline bool __yo_atomic_compare_exchange_short(
  _Atomic short* obj, int16_t* expected, int16_t desired,
  memory_order success, memory_order failure
) { return atomic_compare_exchange_strong_explicit(obj, expected, desired, success, failure); }

static inline uint8_t __yo_atomic_load_uchar(_Atomic unsigned char* obj, memory_order order) {
  return atomic_load_explicit(obj, order);
}
static inline void __yo_atomic_store_uchar(_Atomic unsigned char* obj, uint8_t desired, memory_order order) {
  atomic_store_explicit(obj, desired, order);
}
static inline uint8_t __yo_atomic_exchange_uchar(_Atomic unsigned char* obj, uint8_t desired, memory_order order) {
  return atomic_exchange_explicit(obj, desired, order);
}
static inline bool __yo_atomic_compare_exchange_uchar(
  _Atomic unsigned char* obj, uint8_t* expected, uint8_t desired,
  memory_order success, memory_order failure
) { return atomic_compare_exchange_strong_explicit(obj, expected, desired, success, failure); }

static inline uint16_t __yo_atomic_load_ushort(_Atomic unsigned short* obj, memory_order order) {
  return atomic_load_explicit(obj, order);
}
static inline void __yo_atomic_store_ushort(_Atomic unsigned short* obj, uint16_t desired, memory_order order) {
  atomic_store_explicit(obj, desired, order);
}
static inline uint16_t __yo_atomic_exchange_ushort(_Atomic unsigned short* obj, uint16_t desired, memory_order order) {
  return atomic_exchange_explicit(obj, desired, order);
}
static inline bool __yo_atomic_compare_exchange_ushort(
  _Atomic unsigned short* obj, uint16_t* expected, uint16_t desired,
  memory_order success, memory_order failure
) { return atomic_compare_exchange_strong_explicit(obj, expected, desired, success, failure); }

static inline uint32_t __yo_atomic_load_uint(_Atomic unsigned int* obj, memory_order order) {
  return atomic_load_explicit(obj, order);
}
static inline void __yo_atomic_store_uint(_Atomic unsigned int* obj, uint32_t desired, memory_order order) {
  atomic_store_explicit(obj, desired, order);
}
static inline uint32_t __yo_atomic_exchange_uint(_Atomic unsigned int* obj, uint32_t desired, memory_order order) {
  return atomic_exchange_explicit(obj, desired, order);
}
static inline bool __yo_atomic_compare_exchange_uint(
  _Atomic unsigned int* obj, uint32_t* expected, uint32_t desired,
  memory_order success, memory_order failure
) { return atomic_compare_exchange_strong_explicit(obj, expected, desired, success, failure); }

static inline uint64_t __yo_atomic_load_ullong(_Atomic unsigned long long* obj, memory_order order) {
  return atomic_load_explicit(obj, order);
}
static inline void __yo_atomic_store_ullong(_Atomic unsigned long long* obj, uint64_t desired, memory_order order) {
  atomic_store_explicit(obj, desired, order);
}
static inline uint64_t __yo_atomic_exchange_ullong(_Atomic unsigned long long* obj, uint64_t desired, memory_order order) {
  return atomic_exchange_explicit(obj, desired, order);
}
static inline bool __yo_atomic_compare_exchange_ullong(
  _Atomic unsigned long long* obj, uint64_t* expected, uint64_t desired,
  memory_order success, memory_order failure
) {
  /* Same as the llong helper: uint64_t is unsigned long on Linux/glibc, not
     unsigned long long, so the generic must see a pointer of the atomic's own
     type; this was the error at the top of EVERY Linux program's shared header
     once -Wincompatible-pointer-types became an error (#822). */
  unsigned long long observed = (unsigned long long)*expected;
  bool ok = atomic_compare_exchange_strong_explicit(obj, &observed, (unsigned long long)desired, success, failure);
  *expected = (uint64_t)observed;
  return ok;
}

static inline ptrdiff_t __yo_atomic_load_ptrdiff(_Atomic ptrdiff_t* obj, memory_order order) {
  return atomic_load_explicit(obj, order);
}
static inline void __yo_atomic_store_ptrdiff(_Atomic ptrdiff_t* obj, ptrdiff_t desired, memory_order order) {
  atomic_store_explicit(obj, desired, order);
}
static inline ptrdiff_t __yo_atomic_exchange_ptrdiff(_Atomic ptrdiff_t* obj, ptrdiff_t desired, memory_order order) {
  return atomic_exchange_explicit(obj, desired, order);
}
static inline bool __yo_atomic_compare_exchange_ptrdiff(
  _Atomic ptrdiff_t* obj, ptrdiff_t* expected, ptrdiff_t desired,
  memory_order success, memory_order failure
) { return atomic_compare_exchange_strong_explicit(obj, expected, desired, success, failure); }

static __YO_THREAD_SYNC_TYPE __yo_mutex_create(void) {
  __YO_THREAD_SYNC_TYPE mutex;
  __yo_mutex_init(&mutex);
  return mutex;
}

static __YO_COND_TYPE __yo_cond_create(void) {
  __YO_COND_TYPE cond;
  __yo_cond_init(&cond);
  return cond;
}


// Reference counting header
// Uses type_id dispatch instead of function pointer for dispose (faster in WASM: br_table vs call_indirect)
typedef struct __yo_ref_header_t {
  uint32_t ref_count;     // u32 (matches the atomic-RC casts; 4B refs >> addressable memory)
  uint16_t type_id;
  uint16_t borrow_count;
} __yo_ref_header_t;
// One layout, so the layout-agnostic view is the header itself.
typedef __yo_ref_header_t __yo_rc_prefix_t;

#define __YO_RC_TAG 0x80000000u
#define __YO_RC_COUNT 0x7fffffffu
#define __YO_ALLOC_PREFIX_SIZE 16
#define __YO_RC_CELL_PREFIX_SIZE 32
#define __YO_ALLOC_MIN_ALIGN 16
typedef struct { void* ctx; const void* vtable; } __yo_alloc_prefix_t;
typedef struct { size_t size; size_t align; } __yo_alloc_extent_t;
typedef struct {
  void* (*alloc)(void* ctx, size_t size, size_t align);
  void* (*realloc)(void* ctx, void* ptr, size_t old_size, size_t new_size, size_t align);
  void (*free)(void* ctx, void* ptr, size_t size, size_t align);
} __yo_alloc_vtable_t;
_Static_assert(sizeof(__yo_alloc_prefix_t) <= __YO_ALLOC_PREFIX_SIZE, "the owner prefix fits its 16 bytes");
_Static_assert(sizeof(__yo_alloc_extent_t) <= __YO_RC_CELL_PREFIX_SIZE - __YO_ALLOC_PREFIX_SIZE, "the extent fits the 16 bytes before the owner");
// The bytes in front of an allocator-placed RC object of alignment `align`:
// the raw block starts this far before the object.
static inline size_t __yo_rc_cell_prefix_span(size_t align) {
  return align > __YO_RC_CELL_PREFIX_SIZE ? align : __YO_RC_CELL_PREFIX_SIZE;
}
// `__yo_rc_cell_prefix_span` as a constant expression: a scoped child's
// task block embedded in its parent's frame is this many bytes after the
// start of its field (plans/backlog/ALLOCATION_FREE_ASYNC.md, AFA-6).
#define __YO_SCOPED_SLOT_SPAN(align) ((align) > __YO_RC_CELL_PREFIX_SIZE ? (align) : __YO_RC_CELL_PREFIX_SIZE)
// The alignment such a raw block is requested with.
static inline size_t __yo_rc_cell_block_align(size_t align) {
  return align > __YO_ALLOC_MIN_ALIGN ? align : __YO_ALLOC_MIN_ALIGN;
}
// Release an RC block to whoever allocated it: the global allocator, or the
// explicit allocator recorded in its owner prefix, told the size and the
// alignment its `alloc` was asked for.
static inline void __yo_rc_free(void* ptr) {
  if (((__yo_rc_prefix_t*)ptr)->ref_count & __YO_RC_TAG) {
    const __yo_alloc_prefix_t* pre = (const __yo_alloc_prefix_t*)((char*)ptr - __YO_ALLOC_PREFIX_SIZE);
    const __yo_alloc_extent_t* ext = (const __yo_alloc_extent_t*)((char*)ptr - __YO_RC_CELL_PREFIX_SIZE);
    size_t span = __yo_rc_cell_prefix_span(ext->align);
    size_t block_size = span + ext->size;
    size_t block_align = __yo_rc_cell_block_align(ext->align);
    ((const __yo_alloc_vtable_t*)pre->vtable)->free(pre->ctx, (char*)ptr - span, block_size, block_align);
  } else {
    __yo_free(ptr);
  }
}
typedef __yo_alloc_prefix_t __yo_alloc_scope_t;
// 0, or the tag bit for a block `__yo_rc_alloc_in` placed in `s`.
static inline uint32_t __yo_rc_tag_of(__yo_alloc_scope_t s) { return s.vtable ? __YO_RC_TAG : 0u; }
// The allocator an RC object was placed by: its owner prefix, or the global one.
static inline __yo_alloc_scope_t __yo_scope_of_object(void* p) {
  if (((__yo_rc_prefix_t*)p)->ref_count & __YO_RC_TAG) {
    return *(const __yo_alloc_prefix_t*)((char*)p - __YO_ALLOC_PREFIX_SIZE);
  }
  __yo_alloc_scope_t none = { 0, 0 };
  return none;
}
// std/prelude.yo's hooks (extern "Yo") for the allocator an RC cell was
// placed with: its owner prefix's ctx and vtable, the place
// __yo_scope_of_object reads, or NULL for a global cell (NULL vtable: the
// global allocator). make_mut places its fresh cell there. Unlike __yo_scope_of_object, which only release paths reach,
// these run on an Arc cell while other threads hold handles and update the
// count through _Atomic casts, so the tag bit is read with a relaxed atomic
// load; the bit and the prefix never change after construction.
static inline void* __yo_rc_owner_ctx(void* p) {
  if (atomic_load_explicit((_Atomic uint32_t*)&((__yo_rc_prefix_t*)p)->ref_count, memory_order_relaxed) & __YO_RC_TAG) {
    return ((const __yo_alloc_prefix_t*)((char*)p - __YO_ALLOC_PREFIX_SIZE))->ctx;
  }
  return NULL;
}
static inline void* __yo_rc_owner_vtable(void* p) {
  if (atomic_load_explicit((_Atomic uint32_t*)&((__yo_rc_prefix_t*)p)->ref_count, memory_order_relaxed) & __YO_RC_TAG) {
    return (void*)((const __yo_alloc_prefix_t*)((char*)p - __YO_ALLOC_PREFIX_SIZE))->vtable;
  }
  return NULL;
}
// A cell of alignment `align` placed by an explicit allocator: from `s`
// (with the extent and the owner in front, `max(32, align)` bytes), or from
// __yo_rc_alloc for a NULL vtable (an `alloc : .None`, the global allocator).
// Allocate-or-abort either way.
static inline void* __yo_rc_alloc_in(__yo_alloc_scope_t s, size_t size, size_t align) {
  if (s.vtable == NULL) return __yo_rc_alloc(size);
  size_t span = __yo_rc_cell_prefix_span(align);
  if (size > SIZE_MAX - span) __yo_alloc_fail(size);
  char* raw = (char*)((const __yo_alloc_vtable_t*)s.vtable)->alloc(s.ctx, span + size, __yo_rc_cell_block_align(align));
  if (raw == NULL) __yo_alloc_fail(size);
  char* obj = raw + span;
  __yo_alloc_extent_t* ext = (__yo_alloc_extent_t*)(obj - __YO_RC_CELL_PREFIX_SIZE);
  ext->size = size;
  ext->align = align;
  __yo_alloc_prefix_t* pre = (__yo_alloc_prefix_t*)(obj - __YO_ALLOC_PREFIX_SIZE);
  pre->ctx = s.ctx;
  pre->vtable = s.vtable;
  void* p = obj;
#if (defined(__GNUC__) || defined(__clang__)) && !defined(__wasm__)
  __asm__ volatile("" : "+r"(p));  // same tcache barrier as __yo_rc_alloc
#endif
  return p;
}

static inline bool __yo_debug_alloc_on(void) { return false; }

// ============================================================================
// THE ABI BETWEEN GENERATED STATE MACHINES AND AN EXECUTOR
// (plans/reference/IO_INTERFACE_AND_STD_RUNTIME.md §3)
// ============================================================================
// The stable contract between the state machines this compiler emits and
// any executor, native or Yo-written. A change to anything below is a codegen
// PR that updates §3 and the async suite in the same PR; std never reads
// these offsets.
//   * Future prefix: __YO_FUTURE_PREFIX = { header, state, vt,
//     continuation_fn, continuation_sm }; the _Static_asserts below pin the
//     four offsets every future kind shares.
//   * Per-type future vtable: __yo_future_vtable_t = { resume,
//     cancel_pending, io_offset }, one static table per type.
//   * Continuation protocol: an awaiter reads state, cold-starts a 0 and
//     writes itself into the single continuation slot. Completion sets -1,
//     schedules the continuation on its thread's queue and releases one
//     reference. -2 is aborted, with cancel_pending(pre_state); -4 is
//     aborting, while an operation the abort could not take back is in
//     flight (cancel_pending answered false), and becomes -2 when it retires.
//   * Io injection: __yo_future_set_io, at io.await(f) and io.spawn(f): the
//     task runs under the Io that starts it.
//   * Waker token: __yo_waker_token_t and its ownership counter (the
//     cross-thread inbox of __yo_loop_t).
//   * IoFuture: __yo_io_future_t = the prefix plus int32_t result, cancel_fn
//     and backend_link.
//   * Executor entries: IoVTable.spawn, run_until, now, sleep, park and
//     yield (__yo_io_spawn_task, __yo_io_run_until, __yo_io_now_ns, and
//     __yo_async_<op>_start in the native Io). sleep, park and yield have a
//     second, in-place shape the native fill picks by the field's signature
//     (AFA-8): `(ctx, op : *IoOp, ...) -> unit`, __yo_async_<op>_op.
//   * Operation in place: __yo_io_op_t (the prelude's IoOp), placed in a
//     frame's __yo_op field (__YO_IO_OP_SLOT_SIZE) by __yo_io_op_place,
//     holding one reference to the frame's task (the lingering rule).

// The prefix EVERY future starts with: a state machine, a no-await
// sync future, an I/O future, the erased `Impl(Future)` interface. The
// runtime (JoinHandle, abort, waiter registration) reads only this, so it
// must sit at the same offsets in all of them — `result` and everything
// kind-specific come after it. `vt` points at the future TYPE's operations
// (one static table per type, not three pointers per instance): `resume`
// starts or continues it, `io_offset` is where the task's `Io` is (its
// body's `io` parameter, or (size_t)-1: the type holds none), so a start
// gives the task the `Io` that starts it (__yo_future_set_io) and an
// executor can find it, and
// `cancel_pending` is the abort hook, called with the pre-abort state once
// the future is marked -2 to cancel what the task is suspended on and wake
// its waiters; it answers false, leaving the future -4 with its waiters
// unwoken, when that operation is still in flight. A NULL `vt` (a raw I/O
// future) or a NULL operation means there is none (__yo_future_abort only
// wakes the waiters).
// plans/archive/ASYNC_STATE_MACHINE_GENERATION.md phases 2 and 6;
// issues/fixed/join-handle-of-a-raw-io-future-uses-the-state-machine-header-layout.md.
typedef struct __yo_future_vtable_t {
  void (*resume)(void*);
  bool (*cancel_pending)(void*, int);
  size_t io_offset;
} __yo_future_vtable_t;
#define __YO_FUTURE_PREFIX \
  __yo_ref_header_t header; \
  int state; \
  const __yo_future_vtable_t* vt; \
  void (*continuation_fn)(void*); \
  void* continuation_sm;
typedef struct __yo_future_header_t {
  __YO_FUTURE_PREFIX
} __yo_future_header_t;
// A frame's step (plans/backlog/ALLOCATION_FREE_ASYNC.md §3, AFA-3):
// `<block>_step(frame, result, task)` runs a frame to its next suspension and
// answers pending (whoever it waits on resumes `task`, the block it runs in)
// or ready (the result is stored). A task's resume steps its root frame; a
// parent steps the child frame embedded in its await slot with a direct call.
#define __YO_STEP_PENDING 0
#define __YO_STEP_READY 1
// AddressSanitizer: a child frame embedded in its parent's await slot is
// poisoned once it has finished, so a stale pointer into it is reported
// (the slot's memory belongs to a live block, which ASan cannot see).
#if defined(__SANITIZE_ADDRESS__)
#define __YO_FRAME_ASAN 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define __YO_FRAME_ASAN 1
#endif
#endif
#ifdef __YO_FRAME_ASAN
void __asan_poison_memory_region(void const volatile* addr, size_t size);
void __asan_unpoison_memory_region(void const volatile* addr, size_t size);
#define __YO_FRAME_POISON(p, n) __asan_poison_memory_region((p), (n))
#define __YO_FRAME_UNPOISON(p, n) __asan_unpoison_memory_region((p), (n))
#else
#define __YO_FRAME_POISON(p, n) ((void)0)
#define __YO_FRAME_UNPOISON(p, n) ((void)0)
#endif
// Give a future the `Io` it runs under (`io.await(f)`, `io.spawn(f)`,
// an erased `__yo_box_future_new` block's start): copy it into its type's
// `io_offset`. A type that holds no `Io`, or has no table (a raw I/O
// future), takes none.
static inline void __yo_future_set_io(void* fut, const void* io, size_t size) {
  const __yo_future_vtable_t* vt = ((__yo_future_header_t*)fut)->vt;
  if (vt && vt->io_offset != (size_t)-1) memcpy((char*)fut + vt->io_offset, io, size);
}
// Per-type pools of released state machines
// (plans/archive/ASYNC_STATE_MACHINE_GENERATION.md phase 7). A task's memory goes back
// to its type's pool when its last reference is released, and the next task
// of that type takes it: a pop and a push instead of malloc and free, which
// were half of a cold await. A pool is thread-local, like the loop that runs
// its tasks, holds at most __YO_SM_POOL_CAP blocks, and is drained with the
// continuation pool below. Off under AddressSanitizer, which has to see every
// task freed to catch a use after free, and off in a program without the
// async runtime (a sync future nothing awaits), which has no thread-exit hook
// to drain them. The pools and these functions are defined at the end of the
// program, where the number of pooled types is known (emit_sm_pools,
// codegen-c.yo).
#define __YO_SM_POOL_CAP 32
#if defined(__SANITIZE_ADDRESS__)
#define __YO_SM_POOLS 0
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define __YO_SM_POOLS 0
#endif
#endif
#ifndef __YO_SM_POOLS
#define __YO_SM_POOLS 1
#endif
typedef struct __yo_sm_pool_t {
  void* head;
  uint32_t count;
} __yo_sm_pool_t;
static void* __yo_sm_take(size_t pool, size_t size);
static int __yo_sm_give(size_t pool, void* p);
static void __yo_sm_pools_drain(void);

// Generic I/O Future type for extern "Yo" functions returning Impl Future(T).
// The same prefix as __yo_future_header_t, spelled out because the loop's
// fields are atomic here (asserted below).
typedef struct __yo_io_future_t {
  __yo_ref_header_t header;
  _Atomic int state;
  const __yo_future_vtable_t* vt;  // NULL: an I/O operation is cancelled through cancel_fn
  _Atomic(void (*)(void*)) continuation_fn;
  _Atomic(void*) continuation_sm;
  int32_t result;
  // Deregister this operation from the I/O backend. NULL means the operation
  // has no cancel path and must be left to complete on its own; a non-NULL
  // hook returns true only when the backend is certain no completion will be
  // delivered for it. Set by the *_start function that registered the
  // operation. See __yo_async_io_cancel in the async runtime core.
  bool (*cancel_fn)(struct __yo_io_future_t*);
  // Backend-private bookkeeping for an in-flight operation, NULL otherwise.
  // The Linux ring backend links fd-bound operations into a per-descriptor
  // list here, so closing the descriptor can cancel them (O(1) to unlink at
  // completion). Zeroed by every constructor's memset.
  void* backend_link;
} __yo_io_future_t;
_Static_assert(offsetof(__yo_io_future_t, state) == offsetof(__yo_future_header_t, state), "future prefix: state");
_Static_assert(offsetof(__yo_io_future_t, vt) == offsetof(__yo_future_header_t, vt), "future prefix: vt");
_Static_assert(offsetof(__yo_io_future_t, continuation_fn) == offsetof(__yo_future_header_t, continuation_fn), "future prefix: continuation_fn");
_Static_assert(offsetof(__yo_io_future_t, continuation_sm) == offsetof(__yo_future_header_t, continuation_sm), "future prefix: continuation_sm");
// A frame's operation field (plans/backlog/ALLOCATION_FREE_ASYNC.md AFA-8):
// an I/O future placed in the frame that awaits it, after the extent and the
// owner prefix its release reads (__yo_io_op_place in the async runtime).
#define __YO_IO_OP_SLOT_SIZE (__YO_SCOPED_SLOT_SPAN(_Alignof(__yo_io_future_t)) + sizeof(__yo_io_future_t))
// The prelude's `IoOp`: an operation started in place is an I/O future.
typedef __yo_io_future_t __yo_io_op_t;

// Forward declarations will be added here if needed

typedef struct __yo_t_9674453936269307985_struct __yo_t_9674453936269307985; // Forward declaration
typedef struct __yo_t_13849170604114177508_struct __yo_t_13849170604114177508; // Forward declaration
typedef struct __yo_t_17273221453342353905_struct __yo_t_17273221453342353905; // Forward declaration
typedef struct __yo_t_739614128263397626_struct __yo_t_739614128263397626; // Forward declaration
typedef struct __yo_t_11926585000376529777_struct __yo_t_11926585000376529777; // Forward declaration
typedef struct __yo_t_789904415349558032_struct __yo_t_789904415349558032; // Forward declaration
typedef struct __yo_t_4533223314889488179_struct __yo_t_4533223314889488179; // Forward declaration
typedef struct __yo_t_17850616293117848762_struct __yo_t_17850616293117848762; // Forward declaration
typedef struct __yo_t_12552553272877905887_struct __yo_t_12552553272877905887; // Forward declaration
typedef struct __yo_t_9975630033709538725_struct __yo_t_9975630033709538725; // Forward declaration
typedef struct __yo_t_14846932616464297506_struct __yo_t_14846932616464297506; // Forward declaration
typedef struct __yo_t_10537486148561562005_struct __yo_t_10537486148561562005; // Forward declaration
typedef struct __yo_t_8119655411771554444_struct __yo_t_8119655411771554444; // Forward declaration
typedef struct __yo_t_14655161915470790594_struct __yo_t_14655161915470790594; // Forward declaration
typedef struct __yo_t_17153786837810894995_struct __yo_t_17153786837810894995; // Forward declaration
typedef struct __yo_t_17410843469008233236_struct __yo_t_17410843469008233236; // Forward declaration
typedef struct __yo_t_2921493147493634546_struct __yo_t_2921493147493634546; // Forward declaration
typedef struct __yo_t_9565944292266311575_struct __yo_t_9565944292266311575; // Forward declaration
typedef struct __yo_t_14376834994720890416_struct __yo_t_14376834994720890416; // Forward declaration
typedef struct __yo_t_13368308610582751627_struct __yo_t_13368308610582751627; // Forward declaration
typedef struct __yo_t_3481900617378444705_struct __yo_t_3481900617378444705; // Forward declaration
typedef struct __yo_t_2524735037293432189_struct __yo_t_2524735037293432189; // Forward declaration
typedef struct __yo_t_9887586458109597911_struct __yo_t_9887586458109597911; // Forward declaration
typedef struct __yo_t_14571533309425195711_struct __yo_t_14571533309425195711; // Forward declaration
typedef struct __yo_t_9315474259015521907_struct __yo_t_9315474259015521907; // Forward declaration
typedef struct __yo_t_5754156217798631567_struct __yo_t_5754156217798631567; // Forward declaration
typedef struct __yo_t_428665952938070504_struct __yo_t_428665952938070504; // Forward declaration
typedef struct __yo_t_11750034967022175239_struct __yo_t_11750034967022175239; // Forward declaration
typedef struct __yo_t_14111718244798689299_struct __yo_t_14111718244798689299; // Forward declaration
typedef struct __yo_t_4085961063780343453_struct __yo_t_4085961063780343453; // Forward declaration
typedef struct __yo_t_16705560159289962136_struct __yo_t_16705560159289962136; // Forward declaration
typedef struct __yo_t_3853329087625634136_struct __yo_t_3853329087625634136; // Forward declaration
typedef struct __yo_t_7130000636917690199_struct __yo_t_7130000636917690199; // Forward declaration
typedef struct __yo_t_5147803409499135521_struct __yo_t_5147803409499135521; // Forward declaration
typedef struct __yo_t_15457189750574387727_struct __yo_t_15457189750574387727; // Forward declaration
typedef struct __yo_t_10809042128325706958_struct __yo_t_10809042128325706958; // Forward declaration
typedef struct __yo_t_10083689916633937953_struct __yo_t_10083689916633937953; // Forward declaration
typedef struct __yo_t_2337909173727998663_struct __yo_t_2337909173727998663; // Forward declaration
typedef struct __yo_t_3940545482790035999_struct __yo_t_3940545482790035999; // Forward declaration
typedef struct __yo_t_14628988833698074628_struct __yo_t_14628988833698074628; // Forward declaration
typedef struct __yo_t_309526594765573312_struct __yo_t_309526594765573312; // Forward declaration
typedef struct __yo_t_12355994942363554960_struct __yo_t_12355994942363554960; // Forward declaration
typedef struct __yo_t_13128077964239371372_struct __yo_t_13128077964239371372; // Forward declaration
typedef struct __yo_t_13022183722425026888_struct __yo_t_13022183722425026888; // Forward declaration
typedef struct __yo_t_12967118972364768789_struct __yo_t_12967118972364768789; // Forward declaration
typedef struct __yo_t_12859176404312516099_struct __yo_t_12859176404312516099; // Forward declaration
typedef struct __yo_t_603264142428461498_struct __yo_t_603264142428461498; // Forward declaration
typedef struct __yo_t_13116959552353239573_struct __yo_t_13116959552353239573; // Forward declaration
typedef struct __yo_t_7699511410006160807_struct __yo_t_7699511410006160807; // Forward declaration
typedef struct __yo_t_6212934898367896954_struct __yo_t_6212934898367896954; // Forward declaration
typedef struct __yo_t_6348912140544136584_struct __yo_t_6348912140544136584; // Forward declaration
typedef struct __yo_t_16058403129057660583_struct __yo_t_16058403129057660583; // Forward declaration
typedef struct __yo_t_6520275198370289580_struct __yo_t_6520275198370289580; // Forward declaration
typedef struct __yo_t_8118809887329649410_struct __yo_t_8118809887329649410; // Forward declaration
typedef struct __yo_t_2616391141423248807_struct __yo_t_2616391141423248807; // Forward declaration
typedef struct __yo_t_15659052238039787489_struct __yo_t_15659052238039787489; // Forward declaration
typedef struct __yo_t_11405409689311449724_struct __yo_t_11405409689311449724; // Forward declaration
typedef struct __yo_t_16121931052171159454_struct __yo_t_16121931052171159454; // Forward declaration
typedef struct __yo_t_9291305847780690954_struct __yo_t_9291305847780690954; // Forward declaration

typedef struct { // str: builtin static string view
  const uint8_t* ptr;
  size_t len;
} __yo_str;

typedef struct { // a pointer to [T]: the data and the length
  void* ptr;
  size_t len;
} __yo_slice_t;

typedef enum { // AllocError : AllocError (optimized as simple enum)
  __YO_T_1855856456859241303_OUTOFMEMORY = 0
} __yo_t_1855856456859241303;

typedef enum { // VarError : VarError (optimized as simple enum)
  __YO_T_1758938953183718355_NOTPRESENT = 0,
  __YO_T_1758938953183718355_NOTUNICODE = 1
} __yo_t_1758938953183718355;

typedef enum { // Alignment : Alignment (optimized as simple enum)
  __YO_T_14276857332903393434_LEFT = 0,
  __YO_T_14276857332903393434_RIGHT = 1,
  __YO_T_14276857332903393434_CENTER = 2
} __yo_t_14276857332903393434;


// === Dyn Type Forward Declarations ===
typedef struct __yo_t_8212593872214777973_vtable_s __yo_t_8212593872214777973_vtable;
typedef struct { // Dyn(Fn() -> unit) (value type - fat pointer)
  void* data; // Pointer to boxed data (with __yo_ref_header_t)
  const __yo_t_8212593872214777973_vtable* vtable; // Pointer to static vtable (no allocation needed)
} __yo_t_8212593872214777973;

struct __yo_t_9674453936269307985_struct { // AllocatorVTable : AllocatorVTable
  void* __yo_v_alloc;
  void* __yo_v_realloc;
  void* __yo_v_free;
};

struct __yo_t_17273221453342353905_struct { //  : _RefCellSlot(i64)
  intptr_t _borrow;
  int64_t _value;
};

struct __yo_t_739614128263397626_struct { //  : ArrayList(T)
  void** _ptr;
  size_t _length;
  size_t _capacity;
};

typedef __yo_t_5754156217798631567* __yo_t_8953870461626214649; // Rc(T : (Escapable)) : Rc(T : (Escapable)) (newtype - zero-cost abstraction)

typedef __yo_t_12967118972364768789* __yo_t_17099863129932920879; // Rc(<struct:capture_17339672699385688717>) : Rc(<struct:capture_17339672699385688717>) (newtype - zero-cost abstraction)

struct __yo_t_11926585000376529777_struct { // __yo_cell(Dyn(Fn() -> unit)) : __yo_cell(Dyn(Fn() -> unit)) (reference counted)
  __yo_ref_header_t header; // Reference count header
  __yo_t_8212593872214777973 _u42_;
};

typedef __yo_t_13849170604114177508* __yo_t_6782283423368821846; // Rc(RefCell(Option(i64))) : Rc(RefCell(Option(i64))) (newtype - zero-cost abstraction)

typedef __yo_t_6348912140544136584* __yo_t_11525270084776537618; // Rc(RefCell(i64)) : Rc(RefCell(i64)) (newtype - zero-cost abstraction)

struct __yo_t_789904415349558032_struct { //  : <struct:capture_6459016604601109088>
  int64_t __yo_v_value;
};

typedef enum {
  __YO_T_17850616293117848762_WITHDRAW = 0,
  __YO_T_17850616293117848762_DEPOSIT = 1,
  __YO_T_17850616293117848762_BALANCE = 2
} __yo_t_17850616293117848762_tag;

typedef union {
  struct {
    int64_t __yo_v_amount;
  } __yo_v_Withdraw;
  struct {
    int64_t __yo_v_amount;
  } __yo_v_Deposit;
} __yo_t_17850616293117848762_data;

struct __yo_t_17850616293117848762_struct { // Message : Message
  __yo_t_17850616293117848762_tag tag;
  __yo_t_17850616293117848762_data data;
};

typedef enum {
  __YO_T_14846932616464297506_NONE = 0,
  __YO_T_14846932616464297506_SOME = 1
} __yo_t_14846932616464297506_tag;

typedef union {
  struct {
    int64_t __yo_v_value;
  } __yo_v_Some;
} __yo_t_14846932616464297506_data;

struct __yo_t_14846932616464297506_struct { //  : Option(i64)
  __yo_t_14846932616464297506_tag tag;
  __yo_t_14846932616464297506_data data;
};

typedef __yo_t_17273221453342353905* __yo_t_14055258122462295291; // Box(_RefCellSlot(i64)) : Box(_RefCellSlot(i64)) (newtype - zero-cost abstraction)

typedef __yo_t_8118809887329649410* __yo_t_16339866971163206800; // Box(_RefCellSlot(T)) : Box(_RefCellSlot(T)) (newtype - zero-cost abstraction)

typedef void** __yo_t_5628051526304985545; // Box(T) : Box(T) (newtype - zero-cost abstraction)

struct __yo_t_8119655411771554444_struct { //  : _RefCellSlot(T)
  intptr_t _borrow;
  void* _value;
};

struct __yo_t_14655161915470790594_struct { //  : <struct:struct_decl_collections__array_list_ArrayList_r1c2>
  void** _ptr;
  size_t _length;
  size_t _capacity;
};

typedef enum {
  __YO_T_17153786837810894995_NONE = 0,
  __YO_T_17153786837810894995_SOME = 1
} __yo_t_17153786837810894995_tag;

typedef union {
  struct {
    uint8_t const * __yo_v_value;
  } __yo_v_Some;
} __yo_t_17153786837810894995_data;

struct __yo_t_17153786837810894995_struct { //  : Option(&T)
  __yo_t_17153786837810894995_tag tag;
  __yo_t_17153786837810894995_data data;
};

typedef enum {
  __YO_T_2921493147493634546_NONE = 0,
  __YO_T_2921493147493634546_SOME = 1
} __yo_t_2921493147493634546_tag;

typedef union {
  struct {
    size_t __yo_v_value;
  } __yo_v_Some;
} __yo_t_2921493147493634546_data;

struct __yo_t_2921493147493634546_struct { //  : Option(usize)
  __yo_t_2921493147493634546_tag tag;
  __yo_t_2921493147493634546_data data;
};

struct __yo_t_3481900617378444705_struct { // _RefCellRelease : _RefCellRelease
  intptr_t* _mark;
  intptr_t _taken;
};

typedef __yo_t_4533223314889488179* __yo_t_6627337755547770077; // Box(_RefCellSlot(Option(i64))) : Box(_RefCellSlot(Option(i64))) (newtype - zero-cost abstraction)

typedef enum {
  __YO_T_2524735037293432189_INVALIDSTART = 0,
  __YO_T_2524735037293432189_UNEXPECTEDEND = 1,
  __YO_T_2524735037293432189_INVALIDCONTINUATION = 2,
  __YO_T_2524735037293432189_OVERLONG = 3,
  __YO_T_2524735037293432189_SURROGATE = 4,
  __YO_T_2524735037293432189_OUTOFRANGE = 5
} __yo_t_2524735037293432189_tag;

typedef union {
  struct {
    size_t __yo_v_index;
    uint8_t __yo_v_byte;
  } __yo_v_InvalidStart;
  struct {
    size_t __yo_v_index;
    size_t __yo_v_expected;
    size_t __yo_v_available;
  } __yo_v_UnexpectedEnd;
  struct {
    size_t __yo_v_index;
    size_t __yo_v_offset;
    uint8_t __yo_v_byte;
  } __yo_v_InvalidContinuation;
  struct {
    size_t __yo_v_index;
    uint32_t __yo_v_code;
  } __yo_v_Overlong;
  struct {
    size_t __yo_v_index;
    uint32_t __yo_v_code;
  } __yo_v_Surrogate;
  struct {
    size_t __yo_v_index;
    uint32_t __yo_v_code;
  } __yo_v_OutOfRange;
} __yo_t_2524735037293432189_data;

struct __yo_t_2524735037293432189_struct { // Utf8Error : Utf8Error
  __yo_t_2524735037293432189_tag tag;
  __yo_t_2524735037293432189_data data;
};

struct __yo_t_5754156217798631567_struct { // __yo_cell(T : (Escapable)) : __yo_cell(T : (Escapable)) (reference counted)
  __yo_ref_header_t header; // Reference count header
  void* _u42_;
};

struct __yo_t_11750034967022175239_struct { //  : <struct:capture_7404765263493889640>
  uint8_t _zst_dummy; // member-less aggregate: 1 byte on every target (an empty struct is 4 on MSVC, 0 on GNU)
};

struct __yo_t_3853329087625634136_struct { //  : <struct:capture_15213300408524466615>
  int64_t __yo_v_v;
};

typedef uint32_t __yo_t_6091267229823052527; // rune : rune (newtype - zero-cost abstraction)

struct __yo_t_7130000636917690199_struct { // _BoxOwner : _BoxOwner
  void* __yo_v_ctx;
  __yo_t_9674453936269307985* __yo_v_vtable;
};

struct __yo_t_15457189750574387727_struct { //  : <struct:capture_4145559481336831173>
  uint8_t _zst_dummy; // member-less aggregate: 1 byte on every target (an empty struct is 4 on MSVC, 0 on GNU)
};

typedef enum {
  __YO_T_10809042128325706958_NONE = 0,
  __YO_T_10809042128325706958_SOME = 1
} __yo_t_10809042128325706958_tag;

typedef union {
  struct {
    __yo_t_14276857332903393434 __yo_v_value;
  } __yo_v_Some;
} __yo_t_10809042128325706958_data;

struct __yo_t_10809042128325706958_struct { //  : Option(Alignment)
  __yo_t_10809042128325706958_tag tag;
  __yo_t_10809042128325706958_data data;
};

typedef enum {
  __YO_T_10083689916633937953_NONE = 0,
  __YO_T_10083689916633937953_SOME = 1
} __yo_t_10083689916633937953_tag;

typedef union {
  struct {
    void* __yo_v_value;
  } __yo_v_Some;
} __yo_t_10083689916633937953_data;

struct __yo_t_10083689916633937953_struct { //  : <enum:enum_decl_std__prelude_cast_s2_r8420c2>
  __yo_t_10083689916633937953_tag tag;
  __yo_t_10083689916633937953_data data;
};

struct __yo_t_2337909173727998663_struct { //  : <struct:struct_decl_std__prelude_Call_s2_r9527c2>
  uint8_t _pad;
  void* _v;
};

struct __yo_t_3940545482790035999_struct { // Io : Io
  void* __yo_v_ctx;
  __yo_t_16121931052171159454* __yo_v_vtable;
};

struct __yo_t_12355994942363554960_struct { //  : <struct:capture_15364400027879551401>
  uint8_t _zst_dummy; // member-less aggregate: 1 byte on every target (an empty struct is 4 on MSVC, 0 on GNU)
};

typedef __yo_t_8119655411771554444* __yo_t_16340721291698137522; // Box(_RefCellSlot(T)) : Box(_RefCellSlot(T)) (newtype - zero-cost abstraction)

struct __yo_t_12859176404312516099_struct { // _AllocPrefix : _AllocPrefix
  void* __yo_v_ctx;
  __yo_t_9674453936269307985* __yo_v_vtable;
};

struct __yo_t_603264142428461498_struct { //  : <struct:struct_decl_sync__refcell__RefCellSlot_r1c2>
  intptr_t _borrow;
  void* _value;
};

struct __yo_t_13116959552353239573_struct { //  : ArrayList(u8)
  uint8_t* _ptr;
  size_t _length;
  size_t _capacity;
};

struct __yo_t_7699511410006160807_struct { // Allocator : Allocator
  void* __yo_v_ctx;
  __yo_t_9674453936269307985* __yo_v_vtable;
};

typedef __yo_t_8212593872214777973 __yo_t_17427881145356278919; // Rc(Dyn(Fn() -> unit)) : Rc(Dyn(Fn() -> unit)) (newtype - zero-cost abstraction)

struct __yo_t_8118809887329649410_struct { //  : _RefCellSlot(T)
  intptr_t _borrow;
  void* _value;
};

typedef enum {
  __YO_T_15659052238039787489_ALLOCERROR = 0,
  __YO_T_15659052238039787489_INDEXOUTOFBOUNDS = 1,
  __YO_T_15659052238039787489_EMPTYLIST = 2
} __yo_t_15659052238039787489_tag;

typedef union {
  struct {
    __yo_t_1855856456859241303 __yo_v_error;
  } __yo_v_AllocError;
  struct {
    size_t __yo_v_index;
    size_t __yo_v_length;
  } __yo_v_IndexOutOfBounds;
} __yo_t_15659052238039787489_data;

struct __yo_t_15659052238039787489_struct { // ArrayListError : ArrayListError
  __yo_t_15659052238039787489_tag tag;
  __yo_t_15659052238039787489_data data;
};

struct __yo_t_16121931052171159454_struct { // IoVTable : IoVTable
  void* __yo_v_spawn;
  void* __yo_v_run_until;
  void* __yo_v_now;
  void* __yo_v_sleep;
  void* __yo_v_park;
  void* __yo_v_yield;
  void* __yo_v_openat;
  void* __yo_v_read;
  void* __yo_v_write;
  void* __yo_v_close;
  void* __yo_v_statx;
  void* __yo_v_fsync;
  void* __yo_v_fdatasync;
  void* __yo_v_ftruncate;
  void* __yo_v_mkdirat;
  void* __yo_v_unlinkat;
  void* __yo_v_renameat;
  void* __yo_v_symlinkat;
  void* __yo_v_linkat;
  void* __yo_v_getdents;
  void* __yo_v_scandir;
  void* __yo_v_opendir;
  void* __yo_v_readdir;
  void* __yo_v_closedir;
  void* __yo_v_socket;
  void* __yo_v_bind;
  void* __yo_v_listen;
  void* __yo_v_accept;
  void* __yo_v_connect;
  void* __yo_v_send;
  void* __yo_v_stream_write;
  void* __yo_v_recv;
  void* __yo_v_sendto;
  void* __yo_v_recvfrom;
  void* __yo_v_shutdown;
  void* __yo_v_setsockopt;
  void* __yo_v_getsockopt;
  void* __yo_v_spawn_cwd;
  void* __yo_v_waitpid;
  void* __yo_v_getaddrinfo;
  void* __yo_v_getnameinfo;
  void* __yo_v_poll_init;
  void* __yo_v_poll_start;
  void* __yo_v_poll_stop;
  void* __yo_v_poll_close;
  void* __yo_v_fs_event_init;
  void* __yo_v_fs_event_start;
  void* __yo_v_fs_event_stop;
  void* __yo_v_fs_event_close;
};

typedef enum {
  __YO_T_9291305847780690954_NONE = 0,
  __YO_T_9291305847780690954_SOME = 1
} __yo_t_9291305847780690954_tag;

typedef union {
  struct {
    uint8_t __yo_v_value;
  } __yo_v_Some;
} __yo_t_9291305847780690954_data;

struct __yo_t_9291305847780690954_struct { //  : Option(u8)
  __yo_t_9291305847780690954_tag tag;
  __yo_t_9291305847780690954_data data;
};

struct __yo_t_14376834994720890416_struct { //  : _BoxAlignProbe(_RefCellSlot(i64))
  uint8_t _pad;
  __yo_t_17273221453342353905 _v;
};

struct __yo_t_5147803409499135521_struct { //  : <struct:capture_17339672699385688717>
  __yo_t_6782283423368821846 __yo_v_cell;
  int64_t __yo_v_value;
};

struct __yo_t_9565944292266311575_struct { // Queue : Queue
  __yo_t_11525270084776537618 __yo_v_front;
  __yo_t_11525270084776537618 __yo_v_rear;
};

struct __yo_t_309526594765573312_struct { //  : <struct:capture_13033198724793394141>
  __yo_t_11525270084776537618 __yo_v_cell;
};

struct __yo_t_13022183722425026888_struct { //  : <struct:capture_1280388932977821880>
  __yo_t_11525270084776537618 __yo_v_cell;
};

struct __yo_t_2616391141423248807_struct { //  : <struct:capture_3756127500974049880>
  __yo_t_11525270084776537618 __yo_v_cell;
};

struct __yo_t_4533223314889488179_struct { //  : _RefCellSlot(Option(i64))
  intptr_t _borrow;
  __yo_t_14846932616464297506 _value;
};

struct __yo_t_14628988833698074628_struct { //  : RefCell(i64)
  __yo_t_14055258122462295291 _slot;
};

struct __yo_t_14111718244798689299_struct { //  : <struct:struct_decl_sync__refcell_RefCell_r1c2>
  __yo_t_16339866971163206800 _slot;
};

struct __yo_t_9315474259015521907_struct { //  : _BoxAlignProbe(_RefCellSlot(T))
  uint8_t _pad;
  __yo_t_8119655411771554444 _v;
};

struct __yo_t_428665952938070504_struct { //  : RefCell(Option(i64))
  __yo_t_6627337755547770077 _slot;
};

typedef enum {
  __YO_T_12552553272877905887_INVALIDUTF8 = 0,
  __YO_T_12552553272877905887_INTERIORNUL = 1
} __yo_t_12552553272877905887_tag;

typedef union {
  struct {
    __yo_t_2524735037293432189 __yo_v_cause;
  } __yo_v_InvalidUtf8;
  struct {
    size_t __yo_v_index;
  } __yo_v_InteriorNul;
} __yo_t_12552553272877905887_data;

struct __yo_t_12552553272877905887_struct { // StringError : StringError
  __yo_t_12552553272877905887_tag tag;
  __yo_t_12552553272877905887_data data;
};

typedef enum {
  __YO_T_11405409689311449724_OK = 0,
  __YO_T_11405409689311449724_ERR = 1
} __yo_t_11405409689311449724_tag;

typedef union {
  struct {
    __yo_t_2524735037293432189 __yo_v_error;
  } __yo_v_Err;
} __yo_t_11405409689311449724_data;

struct __yo_t_11405409689311449724_struct { //  : Result(unit, Utf8Error)
  __yo_t_11405409689311449724_tag tag;
  __yo_t_11405409689311449724_data data;
};

struct __yo_t_9975630033709538725_struct { // Decoded : Decoded
  __yo_t_6091267229823052527 __yo_v_code;
  size_t __yo_v_width;
};

struct __yo_t_10537486148561562005_struct { // FormatSpec : FormatSpec
  __yo_t_6091267229823052527 __yo_v_fill;
  __yo_t_10809042128325706958 __yo_v_align;
  bool __yo_v_plus;
  bool __yo_v_alt;
  bool __yo_v_zero;
  size_t __yo_v_width;
  __yo_t_2921493147493634546 __yo_v_precision;
  __yo_t_6091267229823052527 __yo_v_kind;
};

struct __yo_t_14571533309425195711_struct { //  : RefCell(T)
  __yo_t_16340721291698137522 _slot;
};

typedef __yo_t_13116959552353239573 __yo_t_14092231191552492466; // String : String (newtype - zero-cost abstraction)

typedef enum {
  __YO_T_17410843469008233236_NONE = 0,
  __YO_T_17410843469008233236_SOME = 1
} __yo_t_17410843469008233236_tag;

typedef union {
  struct {
    __yo_t_7699511410006160807 __yo_v_value;
  } __yo_v_Some;
} __yo_t_17410843469008233236_data;

struct __yo_t_17410843469008233236_struct { //  : Option(Allocator)
  __yo_t_17410843469008233236_tag tag;
  __yo_t_17410843469008233236_data data;
};

struct __yo_t_16058403129057660583_struct { // Thunk : Thunk
  __yo_t_6782283423368821846 __yo_v_cell;
  __yo_t_17427881145356278919 __yo_v_run;
};

typedef enum {
  __YO_T_16705560159289962136_OK = 0,
  __YO_T_16705560159289962136_ERR = 1
} __yo_t_16705560159289962136_tag;

typedef union {
  struct {
    __yo_t_15659052238039787489 __yo_v_error;
  } __yo_v_Err;
} __yo_t_16705560159289962136_data;

struct __yo_t_16705560159289962136_struct { //  : Result(unit, ArrayListError)
  __yo_t_16705560159289962136_tag tag;
  __yo_t_16705560159289962136_data data;
};

struct __yo_t_12967118972364768789_struct { // __yo_cell(<struct:capture_17339672699385688717>) : __yo_cell(<struct:capture_17339672699385688717>) (reference counted)
  __yo_ref_header_t header; // Reference count header
  __yo_t_5147803409499135521 _u42_;
};

struct __yo_t_6520275198370289580_struct { //  : _BoxAlignProbe(_RefCellSlot(Option(i64)))
  uint8_t _pad;
  __yo_t_4533223314889488179 _v;
};

struct __yo_t_6348912140544136584_struct { // __yo_cell(RefCell(i64)) : __yo_cell(RefCell(i64)) (reference counted)
  __yo_ref_header_t header; // Reference count header
  __yo_t_14628988833698074628 _u42_;
};

struct __yo_t_13849170604114177508_struct { // __yo_cell(RefCell(Option(i64))) : __yo_cell(RefCell(Option(i64))) (reference counted)
  __yo_ref_header_t header; // Reference count header
  __yo_t_428665952938070504 _u42_;
};

typedef enum {
  __YO_T_13368308610582751627_OK = 0,
  __YO_T_13368308610582751627_ERR = 1
} __yo_t_13368308610582751627_tag;

typedef union {
  struct {
    __yo_t_13116959552353239573 __yo_v_value;
  } __yo_v_Ok;
  struct {
    __yo_t_12552553272877905887 __yo_v_error;
  } __yo_v_Err;
} __yo_t_13368308610582751627_data;

struct __yo_t_13368308610582751627_struct { //  : Result(ArrayList(u8), StringError)
  __yo_t_13368308610582751627_tag tag;
  __yo_t_13368308610582751627_data data;
};

typedef enum {
  __YO_T_9887586458109597911_OK = 0,
  __YO_T_9887586458109597911_ERR = 1
} __yo_t_9887586458109597911_tag;

typedef union {
  struct {
    __yo_t_9975630033709538725 __yo_v_value;
  } __yo_v_Ok;
  struct {
    __yo_t_2524735037293432189 __yo_v_error;
  } __yo_v_Err;
} __yo_t_9887586458109597911_data;

struct __yo_t_9887586458109597911_struct { //  : Result(Decoded, Utf8Error)
  __yo_t_9887586458109597911_tag tag;
  __yo_t_9887586458109597911_data data;
};

struct __yo_t_4085961063780343453_struct { // Formatter : Formatter
  __yo_t_14092231191552492466 _out;
  __yo_t_10537486148561562005 _spec;
};

typedef enum {
  __YO_T_13128077964239371372_OK = 0,
  __YO_T_13128077964239371372_ERR = 1
} __yo_t_13128077964239371372_tag;

typedef union {
  struct {
    __yo_t_14092231191552492466 __yo_v_value;
  } __yo_v_Ok;
  struct {
    __yo_t_12552553272877905887 __yo_v_error;
  } __yo_v_Err;
} __yo_t_13128077964239371372_data;

struct __yo_t_13128077964239371372_struct { //  : Result(String, StringError)
  __yo_t_13128077964239371372_tag tag;
  __yo_t_13128077964239371372_data data;
};

typedef enum {
  __YO_T_6212934898367896954_OK = 0,
  __YO_T_6212934898367896954_ERR = 1
} __yo_t_6212934898367896954_tag;

typedef union {
  struct {
    __yo_t_14092231191552492466 __yo_v_value;
  } __yo_v_Ok;
  struct {
    __yo_t_1758938953183718355 __yo_v_error;
  } __yo_v_Err;
} __yo_t_6212934898367896954_data;

struct __yo_t_6212934898367896954_struct { //  : Result(String, VarError)
  __yo_t_6212934898367896954_tag tag;
  __yo_t_6212934898367896954_data data;
};

typedef void* __yo_t_13379172757769991471; //  : ?(*(void)) (optimized as nullable pointer)

typedef uint8_t* __yo_t_11313069545969161382; //  : ?(*(u8)) (optimized as nullable pointer)

typedef void** __yo_t_5143759377408568580; //  : ?(*(T)) (optimized as nullable pointer)

typedef char* __yo_t_1743834827935020197; //  : ?(*(char)) (optimized as nullable pointer)

typedef struct __yo_t_8212593872214777973_vtable_s { // Vtable for Dyn(Fn() -> unit)
  uintptr_t __yo_type_id; // Runtime type identity (address of unique static per concrete type)
  size_t __yo_size; // size_of_val: the payload's size
  size_t __yo_align; // align_of_val: the payload's alignment
  void (*__yo_drop_in_place)(void*); // drops the payload at the data word, frees nothing
  void (*__yo_clone_into)(void*, void*); // writes an independent payload copy at dst; NULL without Clone
  void* (*__yo_payload_of)(void*); // the payload's address from the data word (legacy: the cell's value)
  void* (*__yo_retain)(void*); // payload retain: atomic for an atomically counted payload
  void (*__yo_release)(void*); // payload release
  void* (*__yo_clone)(void*); // independent payload copy for a Dyn with Clone; NULL otherwise
  void (*call)(void* self); // Call function pointer
} __yo_t_8212593872214777973_vtable;


// === Dyn Box Types ===
// These structs wrap concrete types for dynamic dispatch

typedef struct {
  __yo_ref_header_t header;
  __yo_t_5147803409499135521 value;
} __yo_dyn_box___yo_t_5147803409499135521;

static __yo_dyn_box___yo_t_5147803409499135521* __yo_new___yo_dyn_box___yo_t_5147803409499135521(__yo_t_5147803409499135521 value);
static void __yo_dispose___yo_dyn_box___yo_t_5147803409499135521(void* ptr);


// Command-line arguments (initialized in main)
typedef struct { uint8_t** data; size_t length; } Slice_uint8_t_u42_;
static int32_t __yo_argc;
static uint8_t** __yo_argv;
static Slice_uint8_t_u42_ __yo_args;

// Function declarations
/// Extern functions

/// Object constructors
static inline void __yo_decr_rc(void* ptr); // Decrement reference count
static inline void* __yo_incr_rc(void* ptr); // Increment reference count
static inline void* __yo_dyn_retain(void* data, const void* vtable); // Dyn payload retain through its vtable
static inline void __yo_dyn_release(void* data, const void* vtable); // Dyn payload release through its vtable
static inline void* __yo_dyn_clone(void* data, const void* vtable); // Dyn payload clone through its vtable
static void __yo_decr_rc_atomic(void* ptr); // Atomic RC decrement (atomic ref objects)
static void* __yo_incr_rc_atomic(void* ptr); // Atomic RC increment (atomic ref objects)
static void __yo_cleanup_thread(void); // A worker thread's exit: frees its async runtime pools
static _Thread_local void (*__yo_async_thread_exit_hook)(void); // Frees the exiting thread's async runtime pools; installed by the async runtime, called by __yo_cleanup_thread
static __yo_t_13849170604114177508* __yo_new___yo_t_13849170604114177508(__yo_alloc_scope_t __yo_sc, __yo_t_428665952938070504 _u42_); // Constructor
static __yo_t_11926585000376529777* __yo_new___yo_t_11926585000376529777(__yo_alloc_scope_t __yo_sc, __yo_t_8212593872214777973 _u42_); // Constructor
static __yo_t_12967118972364768789* __yo_new___yo_t_12967118972364768789(__yo_alloc_scope_t __yo_sc, __yo_t_5147803409499135521 _u42_); // Constructor
static __yo_t_6348912140544136584* __yo_new___yo_t_6348912140544136584(__yo_alloc_scope_t __yo_sc, __yo_t_14628988833698074628 _u42_); // Constructor

/// Closure constructors

/// Capture dispose functions

/// Dyn type constructors

/// Regular functions
void __yo_user_main(__yo_t_3940545482790035999 __yo_v_io);
static inline __yo_t_6212934898367896954 __yo_fs_3667626032721684636(__yo_str __yo_v_name);
static inline __yo_t_13368308610582751627 yo_id_6358122206287746918000000(__yo_t_14092231191552492466 __yo_v_self);
static inline size_t yo_id_14675770019511749956000000(__yo_t_14092231191552492466 __yo_v_self);
static inline size_t yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_t_13116959552353239573 __yo_v_self);
static inline uint8_t yo_id_14860696990459683709000000(__yo_t_14092231191552492466 __yo_v_self, size_t __yo_v_index);
static inline __yo_t_9291305847780690954 yo_id_16408561670303475659000000_rtparam0_enum_std__prelude_Call_s2_r7934c2_n224_value__u8_ret_enum_std__prelude_Call_s2_r7934c2_n177_value_u8(__yo_t_17153786837810894995 __yo_v_self);
static inline __yo_t_17153786837810894995 yo_id_4318159412009959034000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_enum_std__prelude_Call_s2_r7934c2_n224_value__u8(__yo_t_13116959552353239573* __yo_v_self, size_t __yo_v_index);
static inline __yo_t_13116959552353239573 yo_id_9728679674106214903000000(__yo_t_14092231191552492466 __yo_v_self);
static inline __yo_t_13116959552353239573 __yo_fs_9921231120074935527(size_t __yo_v_cap, __yo_t_17410843469008233236 __yo_v_alloc);
static inline __yo_t_13116959552353239573 __yo_fs_6037396210698305352(__yo_t_7699511410006160807 __yo_v_a, size_t __yo_v_cap);
static inline bool yo_id_12036870946230516009000000_u8_id_u8_rtparam0_Type_rtparam1_usize_ret_bool(size_t __yo_v_count);
static inline void* yo_id_9902328070510561671000000(__yo_t_7699511410006160807 __yo_v_self, size_t __yo_v_size, size_t __yo_v_align);
static inline bool yo_id_14445606791218719323000000_bool_id_bool_rtparam0_bool_ret_bool(bool __yo_v_self);
static inline bool yo_id_15433023658911284712000000(size_t __yo_v_align);
static inline size_t yo_id_7750638085373670505000000(size_t __yo_v_align);
static inline void* yo_id_11155718705068854588000000(void* __yo_v_raw, size_t __yo_v_span, __yo_t_7699511410006160807 __yo_v_owner);
static inline __yo_t_12859176404312516099* yo_id_15089353719853882373000000(void* __yo_v_ptr);
static inline __yo_t_13116959552353239573 __yo_fs_12543311846635217515(__yo_t_17410843469008233236 __yo_v_alloc);
static inline uint8_t* yo_id_1003819649108506885000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_enum_std__prelude_Call_s2_r7934c2_n215_value___u8_(__yo_t_13116959552353239573 __yo_v_self);
static inline void yo_id_9251735934721745642000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1___u8__rtparam2_usize_ret_unit(__yo_t_13116959552353239573* __yo_v_self, uint8_t* __yo_v_src, size_t __yo_v_count);
static inline void yo_id_11835613590974686798000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_unit(__yo_t_13116959552353239573* __yo_v_self, size_t __yo_v_min_cap);
static inline size_t yo_id_13001746359699424110000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_t_13116959552353239573 __yo_v_self);
static inline void* yo_id_17897212736921192361000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_enum_std__prelude_cast_s2_r8420c2_n0_value___void_(__yo_t_13116959552353239573* __yo_v_self, size_t __yo_v_bytes);
static inline bool yo_id_13656648252763140550000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_bool(__yo_t_13116959552353239573 __yo_v_self);
static inline void* yo_id_16178049791213541497000000(void* __yo_v_ptr, size_t __yo_v_old_size, size_t __yo_v_new_size, size_t __yo_v_align);
static inline void* yo_id_11880072960447340710000000(void* __yo_v_ptr, size_t __yo_v_align);
static inline size_t yo_id_17528026761024568453000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_t_13116959552353239573 __yo_v_self);
static inline void yo_id_13742367354651633181000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_unit(__yo_t_13116959552353239573* __yo_v_self, size_t __yo_v_cap);
static inline void yo_id_9429812422874690190000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_u8_ret_unit(__yo_t_13116959552353239573* __yo_v_self, uint8_t __yo_v_value);
static inline __yo_t_16705560159289962136 __yo_fs_12901972502866940406(__yo_t_13116959552353239573* __yo_v_self, uint8_t __yo_v_value);
static inline __yo_t_14092231191552492466 yo_id_12746342897124908213000000(__yo_str __yo_v_self);
static inline __yo_t_14092231191552492466 yo_id_17531001936356039358000000(__yo_str __yo_v_slice);
static inline uint8_t* yo_id_11981414230504287334000000_rtparam0_enum_std__prelude_Call_s2_r7934c2_n215_value___u8__ret___u8_(uint8_t* __yo_v_self);
static inline __yo_t_14092231191552492466 yo_id_6647195077593841679000000();
static inline __yo_t_13128077964239371372 yo_id_4003908230781749092000000(__yo_t_13116959552353239573 __yo_v_bytes);
static inline __yo_t_11405409689311449724 yo_id_8910825389262713409000000(__yo_t_13116959552353239573 __yo_v_bytes);
static inline __yo_t_11405409689311449724 yo_id_1018996524670042958000000(__yo_t_13116959552353239573 __yo_v_bytes, size_t __yo_v_from, size_t __yo_v_to);
static inline uint8_t yo_id_83967124991463000000(__yo_t_13116959552353239573 __yo_v_bytes, size_t __yo_v_i);
static inline __yo_t_9887586458109597911 yo_id_12857974651437011951000000(uint8_t __yo_v_b0, uint8_t __yo_v_b1, uint8_t __yo_v_b2, uint8_t __yo_v_b3, size_t __yo_v_available, size_t __yo_v_index);
static inline size_t yo_id_18199491516079422025000000(uint8_t __yo_v_first);
static inline bool yo_id_18155493528242994595000000(uint8_t __yo_v_b);
static inline __yo_t_14092231191552492466 yo_id_3973015197218798840000000(__yo_t_13116959552353239573 __yo_v_bytes);
static inline void yo_id_527570578913105727000000(__yo_t_13116959552353239573 _b);
static inline bool yo_id_14755184238843551141000000(__yo_t_14092231191552492466 __yo_v_self, __yo_t_14092231191552492466 __yo_v_other);
static inline __yo_t_11525270084776537618 yo_id_17129515862386735968000000(int64_t __yo_v_v);
static inline __yo_t_11525270084776537618 __yo_fs_4961265743590912751(__yo_t_14628988833698074628 __yo_v_value, __yo_t_17410843469008233236 __yo_v_alloc);
static inline __yo_t_14628988833698074628 yo_id_10003021830438557407000000_rtparam0_i64_ret_gs_yo_id_5825571129262566254000000_i64_self_gs_yo_id_5825571129262566254000000_i64(int64_t __yo_v_value);
static inline __yo_t_14055258122462295291 __yo_fs_15222335070900817425(__yo_t_17273221453342353905 __yo_v_value, __yo_t_17410843469008233236 __yo_v_alloc);
static inline size_t yo_id_8214573905335600973000000__ret_usize_self_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64();
__attribute__((error("yo: the body of yo_id_8214573905335600973000000 failed to transpile — its definition-time evaluation failed and was swallowed (run yo check with YO_DEBUG_SWALLOW=1); this call would abort at runtime")))
static inline size_t yo_id_8214573905335600973000000();
static inline bool __yo_fs_10537380539352591547(__yo_t_17410843469008233236 __yo_v_self);
static inline size_t yo_id_10473572337989389263000000(size_t __yo_v_align);
static inline void yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit(bool __yo_v_flag, __yo_str __yo_v_msg);
static inline void yo_id_8642422075013260660000000_str_id_str_rtparam0_str_ret_never(__yo_str __yo_v_msg);
static inline int64_t yo_id_11414368364768024594000000(__yo_t_11525270084776537618 __yo_v_c);
static inline int64_t __yo_fs_10320920881545732440(__yo_t_14628988833698074628 __yo_v_self, __yo_t_15457189750574387727* __yo_v_body);
static inline int64_t closure_yo_id_10290271166824290559000000(void* closure_context, int64_t __yo_v_v);
static inline void yo_id_866004978471109708000000(__yo_t_11525270084776537618 __yo_v_c, int64_t __yo_v_v);
static inline void __yo_fs_15091979668306348434(__yo_t_14628988833698074628 __yo_v_self, __yo_t_3853329087625634136 __yo_v_body);
static inline void closure_yo_id_13018260091200808102000000(void* closure_context, int64_t* __yo_v_slot);
static inline __yo_t_11525270084776537618 __yo_fs_11880253359316621459(__yo_t_11525270084776537618 __yo_v_self);
static inline __yo_t_11525270084776537618 __yo_fs_10408201740229547987(__yo_t_14628988833698074628* __yo_v_p);
static inline __yo_t_13022183722425026888 yo_id_3489702156576812726000000(int64_t __yo_v_balance);
static inline __yo_t_309526594765573312 yo_id_17052300613295564722000000(int64_t __yo_v_balance);
static inline __yo_t_2616391141423248807 yo_id_6508998963523541086000000(int64_t __yo_v_balance);
static inline void yo_id_8825413198641738840000000_str_id_str_rtparam0_comptime_str_ret_unit(__yo_str __yo_v_v);
static inline void yo_id_17916637617276111774000000(__yo_str __yo_v_s, FILE* __yo_v_stream);
static inline __yo_str yo_id_5147629781996670945000000(__yo_t_14092231191552492466* __yo_v_self);
static inline __yo_str yo_id_17958619355192069216000000(__yo_t_14092231191552492466* __yo_v_self, size_t __yo_v_start, size_t __yo_v_end);
static inline bool yo_id_13067786747283958373000000(__yo_t_14092231191552492466 __yo_v_self, size_t __yo_v_index);
static inline bool yo_id_4328187565250169179000000(uint8_t __yo_v_b);
static inline uint8_t* yo_id_15801681647011869508000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_u8(__yo_t_13116959552353239573* __yo_v_self, size_t __yo_v_idx);
static inline void yo_id_17267293623258206392000000(FILE* __yo_v_stream);
static inline __yo_t_16058403129057660583 yo_id_6595288814116174880000000(int64_t __yo_v_value);
static inline __yo_t_6782283423368821846 __yo_fs_878980781398179450(__yo_t_428665952938070504 __yo_v_value, __yo_t_17410843469008233236 __yo_v_alloc);
static inline __yo_t_428665952938070504 __yo_fs_4905307096350331295(__yo_t_14846932616464297506 __yo_v_value);
static inline __yo_t_6627337755547770077 __yo_fs_6547136527062777040(__yo_t_4533223314889488179 __yo_v_value, __yo_t_17410843469008233236 __yo_v_alloc);
static inline size_t __yo_fs_8569840264489313625();
static inline __yo_t_6782283423368821846 __yo_fs_2976239947176189257(__yo_t_6782283423368821846 __yo_v_self);
static inline __yo_t_6782283423368821846 __yo_fs_11080914522707365522(__yo_t_428665952938070504* __yo_v_p);
static inline void __yo_fs_4871276756554777203(__yo_t_428665952938070504 __yo_v_self, __yo_t_789904415349558032 __yo_v_body);
static inline void closure_yo_id_3919749960750859288000000(void* closure_context, __yo_t_14846932616464297506* __yo_v_slot);
static inline __yo_t_17099863129932920879 __yo_fs_5873408959771379985(__yo_t_5147803409499135521 __yo_v_value, __yo_t_17410843469008233236 __yo_v_alloc);
__attribute__((error("yo: the body of yo_id_1347265329810622308000000 failed to transpile — its definition-time evaluation failed and was swallowed (run yo check with YO_DEBUG_SWALLOW=1); this call would abort at runtime")))
static inline int64_t yo_id_1347265329810622308000000(__yo_t_16058403129057660583 __yo_v_t);
static inline __yo_t_17427881145356278919 yo_id_2202051294158481984000000_rtparam0_gs_yo_id_7172592453496072257000000_dyn_Fn______unit_ret_gs_yo_id_7172592453496072257000000_dyn_Fn______unit(__yo_t_17427881145356278919 __yo_v_self);
static inline __yo_t_17427881145356278919 __yo_fs_16422394297545286168(__yo_t_8212593872214777973 __yo_v_p);
static inline __yo_t_14846932616464297506 __yo_fs_17640082936209721804(__yo_t_428665952938070504 __yo_v_self, __yo_t_11750034967022175239* __yo_v_body);
static inline __yo_t_14846932616464297506 fn_yo_id_8812036861769262610000000_rtparam0_enum_std__prelude_Call_s2_r7934c2_n175_value_i64_ret_enum_std__prelude_Call_s2_r7934c2_n175_value_i64(__yo_t_14846932616464297506 __yo_v_self);
static inline int64_t fn_yo_id_799248390830526047000000(int64_t __yo_v_self);
static inline __yo_t_14846932616464297506 closure_yo_id_7704532146928587559000000(void* closure_context, __yo_t_14846932616464297506 __yo_v_slot);
static inline int64_t __yo_fs_9945388870749016052(__yo_t_428665952938070504 __yo_v_self, __yo_t_12355994942363554960* __yo_v_body);
static inline int64_t closure_yo_id_14060707352982342677000000(void* closure_context, __yo_t_14846932616464297506 __yo_v_slot);
static inline __yo_t_9565944292266311575 yo_id_11376071952501771688000000();
static inline void yo_id_1479501348953641980000000(__yo_t_9565944292266311575 __yo_v_q, int64_t __yo_v_v);
static inline int64_t yo_id_7879141541338941990000000(__yo_t_9565944292266311575 __yo_v_q);
static inline void* yo_id_1798673954568678368000000(void* __yo_v_ctx, size_t __yo_v_size, size_t __yo_v_align);
static inline void* yo_id_4503023560423809004000000(size_t __yo_v_alignment, size_t __yo_v_size);
static inline void* yo_id_10440129770161365561000000(void* __yo_v_ctx, void* __yo_v_ptr, size_t __yo_v_old_size, size_t __yo_v_new_size, size_t __yo_v_align);
static inline void yo_id_15006793356868149678000000(void* __yo_v_ctx, void* __yo_v_ptr, size_t __yo_v_size, size_t __yo_v_align);
static inline __yo_t_14092231191552492466 fn_yo_id_11857546962376270704000000(uint8_t __yo_v_self);
static inline __yo_t_4085961063780343453 yo_id_7832759001665523860000000();
static inline __yo_t_10537486148561562005 yo_id_10640743810404593114000000();
static inline void yo_id_10550042123659769072000000(uint8_t __yo_v_self, __yo_t_4085961063780343453* __yo_v_f);
static inline void yo_id_6708204306673610983000000(__yo_t_4085961063780343453* __yo_v_self, __yo_str __yo_v_s);
static inline void yo_id_3075223379115078286000000(__yo_t_14092231191552492466* __yo_v_self, __yo_str __yo_v_s);
static inline __yo_t_14092231191552492466 yo_id_1554526051755438770000000(__yo_t_4085961063780343453 __yo_v_self);
static inline int64_t closure_yo_id_11595957916349958241000000(void* closure_context, __yo_t_17850616293117848762 __yo_v_m);
static inline size_t yo_id_8214573905335600973000000__ret_usize_self_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_6253();
static inline int64_t closure_yo_id_6617565083742340608000000(void* closure_context, __yo_t_17850616293117848762 __yo_v_m);
static inline void closure_yo_id_122320227049034976000000(void* closure_context);
static inline int64_t closure_yo_id_12521173948429746662000000(void* closure_context, int64_t __yo_v_amount);
static inline void yo_id_9013369213405514582000000(__yo_t_13849170604114177508* __yo_v_self);
static inline void yo_id_4683339436075136311000000(__yo_t_17099863129932920879* __yo_v_self);
static inline void __yo_fs_1452185062430074775(__yo_t_17099863129932920879* __yo_v_self);
static inline void yo_id_4683339436075136311000002(__yo_t_6782283423368821846* __yo_v_self);
static inline void __yo_fs_15610406062332899012(__yo_t_6782283423368821846* __yo_v_self);
static inline void yo_id_4683339436075136311000004(__yo_t_11525270084776537618* __yo_v_self);
static inline void yo_id_1445017269440258192000000_rtparam0_gs_yo_id_7172592453496072257000000_gs_yo_id_5825571129262566254000000_i64_ret_unit(__yo_t_11525270084776537618* __yo_v_self);
static inline void yo_id_4683339436075136311000006(__yo_t_14055258122462295291* __yo_v_self);
static inline void yo_id_12996909943646299163000000_rtparam0_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64_ret_unit(__yo_t_14055258122462295291* __yo_v_self);
static inline size_t yo_id_6159018756001698211000000_rtparam0_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64_ret_usize(__yo_t_14055258122462295291 __yo_v_self);
static inline __yo_t_17273221453342353905* __yo_fs_10950049761625726969(__yo_t_14055258122462295291 __yo_v_self);
static inline void yo_id_9806706138948343566000000__RefCellSlot_i64__id_gs_yo_id_17454309823820391065000000_i64_rtparam0___gs_yo_id_17454309823820391065000000_i64__ret_unit(__yo_t_17273221453342353905* __yo_v_p);
static inline void __yo_fs_13474272356818476421(__yo_t_17273221453342353905* __yo_v_cell, bool __yo_v_placed);
static inline bool yo_id_17476996369256202417000000_rtparam0_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64_ret_bool(__yo_t_14055258122462295291 __yo_v_self);
static inline void yo_id_4683339436075136311000008(__yo_t_3481900617378444705* __yo_v_self);
static inline void yo_id_2189548397636841796000000(__yo_t_3481900617378444705* __yo_v_self);
static inline void yo_id_4683339436075136311000010(__yo_t_6627337755547770077* __yo_v_self);
static inline void __yo_fs_360620962814505170(__yo_t_6627337755547770077* __yo_v_self);
static inline size_t __yo_fs_4060763563936979213(__yo_t_6627337755547770077 __yo_v_self);
static inline __yo_t_4533223314889488179* __yo_fs_11949596658798518045(__yo_t_6627337755547770077 __yo_v_self);
static inline void __yo_fs_9538897560737666573(__yo_t_4533223314889488179* __yo_v_p);
static inline void __yo_fs_3940474350558758967(__yo_t_4533223314889488179* __yo_v_cell, bool __yo_v_placed);
static inline bool __yo_fs_10560999736192284731(__yo_t_6627337755547770077 __yo_v_self);
static inline void yo_id_9013369213405514582000002(__yo_t_12967118972364768789* __yo_v_self);
static inline void yo_id_4683339436075136311000012(__yo_t_13116959552353239573* __yo_v_self);
static inline void yo_id_6727980967626197767000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_unit(__yo_t_13116959552353239573* __yo_v_self);
static inline void yo_id_16490605730378189459000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_unit(__yo_t_13116959552353239573* __yo_v_self);
static inline void yo_id_3306195533149193139000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1___u8__ret_unit(__yo_t_13116959552353239573 __yo_v_self, uint8_t* __yo_v_p);
static inline void yo_id_15468407989997992558000000(void* __yo_v_ptr, size_t __yo_v_size, size_t __yo_v_align);
static inline void yo_id_9013369213405514582000004(__yo_t_6348912140544136584* __yo_v_self);
static inline void yo_id_4683339436075136311000014(__yo_t_17427881145356278919* __yo_v_self);
static inline void yo_id_1445017269440258192000000_rtparam0_gs_yo_id_7172592453496072257000000_dyn_Fn______unit_ret_unit(__yo_t_17427881145356278919* __yo_v_self);
/// Closure vtable instances


// The calling thread's native Io (plans/reference/IO_INTERFACE_AND_STD_RUNTIME.md §2).
static __yo_t_3940545482790035999 __yo_io_native(void);
static __yo_t_16121931052171159454 __yo_io_native_vtable;
extern char** environ;
static int __yo_dispose_dispatch(void* ptr); // Type-tag based dispose dispatch; 1 = it kept the memory
static void __yo_dip___yo_t_5147803409499135521___yo_t_8212593872214777973(void* self_ptr);
static void* __yo_pof___yo_t_5147803409499135521___yo_t_8212593872214777973(void* self_ptr);

// === Dyn Wrapper Functions ===
// Wrappers that unwrap boxed values and call impl methods

static void __yo_wrap___yo_t_5147803409499135521___yo_t_8212593872214777973_call(void* self_ptr) {
  __yo_t_12967118972364768789* box = (__yo_t_12967118972364768789*)self_ptr;
  closure_yo_id_122320227049034976000000((void*)&box->_u42_);
}


// === Dyn TypeId Statics ===
// Unique static per concrete type — address is the runtime TypeId

static const char __yo_typeid___yo_t_5147803409499135521 = 0; // TypeId for __yo_t_5147803409499135521

// === Dyn Static Vtables ===
// Static vtables for dynamic dispatch

// Vtable for impl(__yo_t_5147803409499135521, __yo_t_8212593872214777973)
static const __yo_t_8212593872214777973_vtable __yo_vtable___yo_t_5147803409499135521___yo_t_8212593872214777973 = {
  .__yo_type_id = (uintptr_t)&__yo_typeid___yo_t_5147803409499135521,
  .__yo_size = sizeof(__yo_t_5147803409499135521),
  .__yo_align = _Alignof(__yo_t_5147803409499135521),
  .__yo_drop_in_place = __yo_dip___yo_t_5147803409499135521___yo_t_8212593872214777973,
  .__yo_clone_into = NULL,
  .__yo_payload_of = __yo_pof___yo_t_5147803409499135521___yo_t_8212593872214777973,
  .__yo_retain = __yo_incr_rc,
  .__yo_release = __yo_decr_rc,
  .__yo_clone = NULL,
  .call = __yo_wrap___yo_t_5147803409499135521___yo_t_8212593872214777973_call,
};

static __yo_t_9674453936269307985 _GLOBAL_VTABLE_m5229338099518208503; // module-level mutable variable


void __yo_alloc_fail(size_t size) {
  fflush(stdout); fprintf(stderr, "out of memory: requested %zu bytes\n", size);
  __yo_abort();
}
// Function implementations

// ============================================================================
// File System Helper Functions
// ============================================================================
// These functions help extract fields from struct stat, which has platform-specific layout.

#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include <string.h>

#include <sys/dirent.h>
#include <unistd.h>


// Extract fields from struct dirent
static uint8_t* __yo_dirent_name(void* entry) {
  return (uint8_t*)(((struct dirent*)entry)->d_name);
}

static uint8_t __yo_dirent_type(void* entry) {
  return ((struct dirent*)entry)->d_type;
}

#include <copyfile.h>
#include <sys/socket.h>  // macOS sendfile()

// Fallback for platforms where sendfile cannot handle all fd combinations
static int32_t __yo_sendfile_fallback_copy(int32_t out_fd, int32_t in_fd, int64_t offset, size_t count) {
  unsigned char buffer[8192];
  size_t total = 0;

  while (total < count) {
  size_t remaining = count - total;
  size_t chunk = remaining < sizeof(buffer) ? remaining : sizeof(buffer);

  ssize_t nread = pread(in_fd, buffer, chunk, (off_t)(offset + (int64_t)total));
  if (nread < 0) {
    return -errno;
  }
  if (nread == 0) {
    break;
  }

  size_t written = 0;
  while (written < (size_t)nread) {
    ssize_t nwrite = write(out_fd, buffer + written, (size_t)nread - written);
    if (nwrite < 0) {
      return -errno;
    }
    written += (size_t)nwrite;
  }

  total += (size_t)nread;
  }

  return (int32_t)total;
}


// ============================================================================
// Synchronous Operations (POSIX-only) - no IoFuture overhead
// ============================================================================

static int32_t __yo_sync_access(int32_t dirfd, const char* path, int32_t mode) {
  int result;
  if (dirfd == AT_FDCWD) {
  result = access(path, mode);
  } else {
  result = faccessat(dirfd, path, mode, 0);
  }
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_realpath(const char* path, char* resolved) {
  char* result = realpath(path, resolved);
  return result ? 0 : -errno;
}

static int32_t __yo_sync_mkdtemp(char* template) {
  char* result = mkdtemp(template);
  return result ? 0 : -errno;
}

static int32_t __yo_sync_mkstemp(char* template) {
  int fd = mkstemp(template);
  return (fd < 0) ? -errno : fd;
}


static int32_t __yo_sync_copyfile(const char* src, const char* dst, int32_t flags) {
  copyfile_flags_t cf_flags = COPYFILE_ALL;
  if (flags & 1) cf_flags |= COPYFILE_EXCL;
  if (flags & 2) cf_flags |= COPYFILE_CLONE;
  if (flags & 4) cf_flags |= COPYFILE_CLONE_FORCE;

  int result = copyfile(src, dst, NULL, cf_flags);
  return (result < 0) ? -errno : 0;
}


static int32_t __yo_sync_sendfile(int32_t out_fd, int32_t in_fd, int64_t offset, size_t count) {
  off_t len = (off_t)count;
  int result = sendfile(in_fd, out_fd, (off_t)offset, &len, NULL, 0);
  if (result < 0) {
  if (errno == ENOTSOCK || errno == EINVAL || errno == ENOSYS) {
    return __yo_sendfile_fallback_copy(out_fd, in_fd, offset, count);
  }
  return -errno;
  }
  return (int32_t)len;
}


static int32_t __yo_sync_utime(const char* path, int64_t atime_sec, int64_t atime_nsec,
                             int64_t mtime_sec, int64_t mtime_nsec) {
  struct timespec times[2];
  times[0].tv_sec = (time_t)atime_sec;
  times[0].tv_nsec = (long)atime_nsec;
  times[1].tv_sec = (time_t)mtime_sec;
  times[1].tv_nsec = (long)mtime_nsec;
  int result = utimensat(AT_FDCWD, path, times, 0);
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_futime(int32_t fd, int64_t atime_sec, int64_t atime_nsec,
                              int64_t mtime_sec, int64_t mtime_nsec) {
  struct timespec times[2];
  times[0].tv_sec = (time_t)atime_sec;
  times[0].tv_nsec = (long)atime_nsec;
  times[1].tv_sec = (time_t)mtime_sec;
  times[1].tv_nsec = (long)mtime_nsec;
  int result = futimens(fd, times);
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_lutime(const char* path, int64_t atime_sec, int64_t atime_nsec,
                              int64_t mtime_sec, int64_t mtime_nsec) {
  struct timespec times[2];
  times[0].tv_sec = (time_t)atime_sec;
  times[0].tv_nsec = (long)atime_nsec;
  times[1].tv_sec = (time_t)mtime_sec;
  times[1].tv_nsec = (long)mtime_nsec;
  int result = utimensat(AT_FDCWD, path, times, AT_SYMLINK_NOFOLLOW);
  return (result < 0) ? -errno : 0;
}

// Statfs support
#include <sys/statvfs.h>

static int32_t __yo_sync_statfs(const char* path, void* buf) {
  int result = statvfs(path, (struct statvfs*)buf);
  return (result < 0) ? -errno : 0;
}

static size_t __yo_statfs_buf_size(void) {
  return sizeof(struct statvfs);
}

static uint64_t __yo_statfs_type(void* buf) {
  (void)buf;
  return 0;
}

static uint64_t __yo_statfs_bsize(void* buf) {
  return (uint64_t)((struct statvfs*)buf)->f_bsize;
}

static uint64_t __yo_statfs_blocks(void* buf) {
  return (uint64_t)((struct statvfs*)buf)->f_blocks;
}

static uint64_t __yo_statfs_bfree(void* buf) {
  return (uint64_t)((struct statvfs*)buf)->f_bfree;
}

static uint64_t __yo_statfs_bavail(void* buf) {
  return (uint64_t)((struct statvfs*)buf)->f_bavail;
}

static uint64_t __yo_statfs_files(void* buf) {
  return (uint64_t)((struct statvfs*)buf)->f_files;
}

static uint64_t __yo_statfs_ffree(void* buf) {
  return (uint64_t)((struct statvfs*)buf)->f_ffree;
}


// ============================================================================
// Signal Operations
// ============================================================================
#include <signal.h>

static void (*__yo_signal_handlers[32])(uint8_t*) = {NULL};
static void* __yo_signal_handler_data[32] = {NULL};

static void __yo_signal_trampoline(int signum) {
  if (signum >= 0 && signum < 32 && __yo_signal_handlers[signum]) {
  __yo_signal_handlers[signum]((uint8_t*)__yo_signal_handler_data[signum]);
  }
}

static int32_t __yo_signal_start(int32_t signum, void* handler) {
  if (signum < 0 || signum >= 32) return -EINVAL;
  
  __yo_signal_handlers[signum] = (void (*)(uint8_t*))handler;
  
  struct sigaction sa;
  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = __yo_signal_trampoline;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = SA_RESTART;
  
  if (sigaction(signum, &sa, NULL) < 0) {
  return -errno;
  }
  return 0;
}

static int32_t __yo_signal_stop(int32_t signum) {
  if (signum < 0 || signum >= 32) return -EINVAL;
  
  __yo_signal_handlers[signum] = NULL;
  __yo_signal_handler_data[signum] = NULL;
  
  struct sigaction sa;
  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = SIG_DFL;
  sigemptyset(&sa.sa_mask);
  
  if (sigaction(signum, &sa, NULL) < 0) {
  return -errno;
  }
  return 0;
}

static int32_t __yo_kill(int32_t pid, int32_t signum) {
  int result = kill((pid_t)pid, signum);
  return (result < 0) ? -errno : 0;
}


// ============================================================================
// TTY Operations
// ============================================================================
#include <termios.h>
#include <sys/ioctl.h>

static struct termios __yo_orig_termios;
static bool __yo_termios_saved = false;

static int32_t __yo_tty_init(int32_t fd) {
  if (!__yo_termios_saved) {
  if (tcgetattr(fd, &__yo_orig_termios) < 0) {
    return -errno;
  }
  __yo_termios_saved = true;
  }
  return 0;
}

static int32_t __yo_tty_set_mode(int32_t fd, int32_t mode) {
  struct termios t;
  if (tcgetattr(fd, &t) < 0) return -errno;
  
  switch (mode) {
  case 0:  // TTY_MODE_NORMAL
    t = __yo_orig_termios;
    break;
  case 1:  // TTY_MODE_RAW
    t.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    t.c_oflag &= ~(OPOST);
    t.c_cflag |= (CS8);
    t.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
    t.c_cc[VMIN] = 1;
    t.c_cc[VTIME] = 0;
    break;
  case 2:  // TTY_MODE_IO (Unix binary mode)
    t.c_iflag &= ~(ICRNL | IXON);
    t.c_oflag &= ~(OPOST);
    break;
  default:
    return -EINVAL;
  }
  
  if (tcsetattr(fd, TCSAFLUSH, &t) < 0) return -errno;
  return 0;
}

static int32_t __yo_tty_reset_mode(void) {
  if (__yo_termios_saved) {
  if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &__yo_orig_termios) < 0) {
    return -errno;
  }
  }
  return 0;
}

static int32_t __yo_tty_get_winsize(int32_t fd, int32_t* width, int32_t* height) {
  struct winsize ws;
  if (ioctl(fd, TIOCGWINSZ, &ws) < 0) {
  return -errno;
  }
  *width = ws.ws_col;
  *height = ws.ws_row;
  return 0;
}

static int32_t __yo_isatty(int32_t fd) {
  return isatty(fd) ? 1 : 0;
}


// ============================================================================
// Platform-specific sync helpers (macOS)
// ============================================================================

#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/mman.h>
#include <sys/file.h>
#include <sys/uio.h>
#include <time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/un.h>

// ============================================================================
// Synchronous FD Operations (macOS) - no IoFuture overhead
// ============================================================================

static int32_t __yo_sync_pipe(int32_t* pipefd) {
  int result = pipe((int*)pipefd);
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_dup(int32_t oldfd) {
  int result = dup(oldfd);
  return (result < 0) ? -errno : result;
}

// Installed by the kqueue async runtime's __yo_io_init (NULL when this
// thread never ran an event loop): purge any pending async operations
// registered on the descriptor before it goes away, so a reused fd number
// cannot collide with a stale registration. The sys runtime is emitted for
// every program while the kqueue runtime only accompanies async ones, so the
// call must go through a hook rather than name the function directly. Per
// THREAD, like the registrations it purges (each loop's slot table is its
// own): a process-global written by every loop thread's init was a data race.
static _Thread_local void (*__yo_kq_close_hook)(int32_t) = NULL;

// dup2 silently CLOSES newfd when it is open: fail the operations still
// parked on it first, like every other runtime close path. Without this a
// recv parked on newfd waited forever — the kernel dropped its knote with the
// old file (issues/fixed/macos-dup2-over-a-descriptor-with-a-parked-op-hangs-the-op.md).
static int32_t __yo_sync_dup2(int32_t oldfd, int32_t newfd) {
  if (oldfd != newfd && __yo_kq_close_hook) __yo_kq_close_hook(newfd);
  int result = dup2(oldfd, newfd);
  return (result < 0) ? -errno : result;
}

static int64_t __yo_sync_lseek(int32_t fd, int64_t offset, int32_t whence) {
  off_t result = lseek(fd, (off_t)offset, whence);
  return (result < 0) ? (int64_t)(-errno) : (int64_t)result;
}

/* Positioned synchronous write (pwrite semantics; plain write for
   non-seekable fds). An offset of UINT64_MAX means the descriptor's own
   file position (write(2)), as in every read/write entry point here: the
   standard streams need it, because a redirected stdout shared with libc
   has no position of its own to track
   (issues/fixed/stddoc-io-stdio-handles-write-positionally-and-clobber-redirected-output.md). Exists so Drop impls — which cannot await — can
   flush bytes without reaching for libc through platform-gated imports:
   on Windows the async-opened fds wrap OVERLAPPED handles that CRT _write
   cannot serve, so a per-platform shim is the only correct home. */
static int32_t __yo_sync_write(int32_t fd, const void* buf, uint32_t count, uint64_t offset) {
  ssize_t n;
  if (offset == UINT64_MAX) {
    n = write(fd, buf, (size_t)count);
  } else {
    n = pwrite(fd, buf, (size_t)count, (off_t)offset);
    if (n < 0 && errno == ESPIPE) n = write(fd, buf, (size_t)count);
  }
  return (n < 0) ? -errno : (int32_t)n;
}

static int32_t __yo_sync_fallocate(int32_t fd, int32_t mode, int64_t offset, int64_t length) {
  if (offset < 0 || length < 0) return -EINVAL;

  uint64_t target_u = (uint64_t)offset + (uint64_t)length;
  if (target_u > 0x7FFFFFFFFFFFFFFFULL) return -EINVAL;
  off_t target = (off_t)target_u;
  if ((uint64_t)target != target_u) return -EINVAL;

  fstore_t store;
  memset(&store, 0, sizeof(store));
  store.fst_flags = F_ALLOCATECONTIG;
  store.fst_posmode = F_VOLPOSMODE;
  store.fst_offset = (off_t)offset;
  store.fst_length = (off_t)length;

  int result = fcntl(fd, F_PREALLOCATE, &store);
  if (result < 0) {
    store.fst_flags = F_ALLOCATEALL;
    result = fcntl(fd, F_PREALLOCATE, &store);
  }
  if (result < 0) {
    int alloc_errno = errno;

    // Some filesystems may not support F_PREALLOCATE. Keep a best-effort
    // fallocate behavior for basic allocation modes.
    if (alloc_errno == ENOTSUP || alloc_errno == EOPNOTSUPP || alloc_errno == ENOSYS || alloc_errno == EINVAL) {
      // FALLOC_FL_KEEP_SIZE = 0x01
      if ((mode & 0x01) != 0) {
        return 0;
      }
      if (ftruncate(fd, target) < 0) return -errno;
      return 0;
    }

    return -alloc_errno;
  }

  // FALLOC_FL_KEEP_SIZE = 0x01
  if ((mode & 0x01) == 0) {
    struct stat st;
    if (fstat(fd, &st) < 0) return -errno;
    if (st.st_size < target) {
      if (ftruncate(fd, target) < 0) return -errno;
    }
  }

  return 0;
}

static int32_t __yo_sync_fcntl_getfl(int32_t fd) {
  int result = fcntl(fd, F_GETFL, 0);
  return (result < 0) ? -errno : result;
}

static int32_t __yo_sync_fcntl_setfl(int32_t fd, int32_t flags) {
  int result = fcntl(fd, F_SETFL, flags);
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_fcntl_getfd(int32_t fd) {
  int result = fcntl(fd, F_GETFD, 0);
  return (result < 0) ? -errno : result;
}

static int32_t __yo_sync_fcntl_setfd(int32_t fd, int32_t flags) {
  int result = fcntl(fd, F_SETFD, flags);
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_flock(int32_t fd, int32_t operation) {
  int result = flock(fd, operation);
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_readv(int32_t fd, void* iov, int32_t iovcnt) {
  ssize_t result = readv(fd, (const struct iovec*)iov, (int)iovcnt);
  return (result < 0) ? -errno : (int32_t)result;
}

static int32_t __yo_sync_writev(int32_t fd, void* iov, int32_t iovcnt) {
  ssize_t result = writev(fd, (const struct iovec*)iov, (int)iovcnt);
  return (result < 0) ? -errno : (int32_t)result;
}

static int32_t __yo_sync_preadv(int32_t fd, void* iov, int32_t iovcnt, int64_t offset) {
  struct iovec* vec = (struct iovec*)iov;
  ssize_t total = 0;
  off_t current = (off_t)offset;

  for (int32_t i = 0; i < iovcnt; i++) {
    if (vec[i].iov_len == 0) continue;
    ssize_t n = pread(fd, vec[i].iov_base, vec[i].iov_len, current);
    if (n < 0) {
      return (total > 0) ? (int32_t)total : -errno;
    }
    total += n;
    if ((size_t)n < vec[i].iov_len) {
      break;
    }
    current += (off_t)n;
  }

  return (int32_t)total;
}

static int32_t __yo_sync_pwritev(int32_t fd, void* iov, int32_t iovcnt, int64_t offset) {
  struct iovec* vec = (struct iovec*)iov;
  ssize_t total = 0;
  off_t current = (off_t)offset;

  for (int32_t i = 0; i < iovcnt; i++) {
    if (vec[i].iov_len == 0) continue;
    ssize_t n = pwrite(fd, vec[i].iov_base, vec[i].iov_len, current);
    if (n < 0) {
      return (total > 0) ? (int32_t)total : -errno;
    }
    total += n;
    if ((size_t)n < vec[i].iov_len) {
      break;
    }
    current += (off_t)n;
  }

  return (int32_t)total;
}

static size_t __yo_iovec_size(void) {
  return sizeof(struct iovec);
}

static void __yo_iovec_set(void* iov, size_t index, void* base, size_t len) {
  struct iovec* vec = (struct iovec*)iov;
  vec[index].iov_base = base;
  vec[index].iov_len = len;
}

static int32_t __yo_sync_fadvise(int32_t fd, int64_t offset, int64_t len, int32_t advice) {
  (void)fd;
  (void)offset;
  (void)len;
  (void)advice;
  // No direct equivalent on macOS; treat as advisory no-op.
  return 0;
}

static int32_t __yo_sync_madvise(uint8_t* addr, size_t length, int32_t advice) {
  int result = madvise((void*)addr, length, advice);
  return (result < 0) ? -errno : 0;
}

static uint8_t* __yo_sync_mmap(uint8_t* addr, size_t length, int32_t prot, int32_t flags, int32_t fd, int64_t offset) {
  void* result = mmap((void*)addr, length, prot, flags, fd, (off_t)offset);
  if (result == MAP_FAILED) {
    return (uint8_t*)(intptr_t)(-errno);
  }
  return (uint8_t*)result;
}

static bool __yo_sync_mmap_is_error(uint8_t* addr) {
  intptr_t value = (intptr_t)addr;
  return (value < 0) && (value >= -65535);
}

static int32_t __yo_sync_mmap_errno(uint8_t* addr) {
  intptr_t value = (intptr_t)addr;
  if ((value < 0) && (value >= -65535)) {
    return (int32_t)(-value);
  }
  return 0;
}

static int32_t __yo_sync_munmap(uint8_t* addr, size_t length) {
  int result = munmap((void*)addr, length);
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_mprotect(uint8_t* addr, size_t length, int32_t prot) {
  int result = mprotect((void*)addr, length, prot);
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_msync(uint8_t* addr, size_t length, int32_t flags) {
  int result = msync((void*)addr, length, flags);
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_fchmod(int32_t fd, uint32_t mode) {
  int result = fchmod(fd, (mode_t)mode);
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_fchmodat(int32_t dirfd, const char* path, uint32_t mode, int32_t flags) {
  int result;
  if (dirfd == AT_FDCWD) {
    result = chmod(path, (mode_t)mode);
  } else {
    result = fchmodat(dirfd, path, (mode_t)mode, flags);
  }
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_fchown(int32_t fd, uint32_t uid, uint32_t gid) {
  int result = fchown(fd, (uid_t)uid, (gid_t)gid);
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_fchownat(int32_t dirfd, const char* path, uint32_t uid, uint32_t gid, int32_t flags) {
  int result;
  if (dirfd == AT_FDCWD) {
    if (flags & AT_SYMLINK_NOFOLLOW) {
      result = lchown(path, (uid_t)uid, (gid_t)gid);
    } else {
      result = chown(path, (uid_t)uid, (gid_t)gid);
    }
  } else {
    result = fchownat(dirfd, path, (uid_t)uid, (gid_t)gid, flags);
  }
  return (result < 0) ? -errno : 0;
}

static int32_t __yo_sync_readlinkat(int32_t dirfd, const char* path, char* buf, size_t bufsize) {
  ssize_t result;
  if (dirfd == AT_FDCWD) {
    result = readlink(path, buf, bufsize);
  } else {
    result = readlinkat(dirfd, path, buf, bufsize);
  }
  return (result < 0) ? -errno : (int32_t)result;
}

// Sync getsockname - get local socket address
static int32_t __yo_sync_getsockname(int32_t sockfd, void* addr, uint32_t* addrlen) {
  socklen_t len = (socklen_t)(*addrlen);
  int result = getsockname(sockfd, (struct sockaddr*)addr, &len);
  if (result < 0) {
    return -errno;
  }
  *addrlen = (uint32_t)len;
  return 0;
}

// Sync getpeername - get remote peer address
static int32_t __yo_sync_getpeername(int32_t sockfd, void* addr, uint32_t* addrlen) {
  socklen_t len = (socklen_t)(*addrlen);
  int result = getpeername(sockfd, (struct sockaddr*)addr, &len);
  if (result < 0) {
    return -errno;
  }
  *addrlen = (uint32_t)len;
  return 0;
}

// Sync setsockopt - set socket option value
static int32_t __yo_sync_setsockopt(int32_t sockfd, int32_t level, int32_t optname,
                                     const void* optval, uint32_t optlen) {
  int result = setsockopt(sockfd, level, optname, optval, (socklen_t)optlen);
  return (result < 0) ? -errno : 0;
}

// Sync getsockopt - get socket option value
static int32_t __yo_sync_getsockopt(int32_t sockfd, int32_t level, int32_t optname,
                                     void* optval, uint32_t* optlen) {
  socklen_t len = (socklen_t)(*optlen);
  int result = getsockopt(sockfd, level, optname, optval, &len);
  if (result < 0) {
    return -errno;
  }
  *optlen = (uint32_t)len;
  return 0;
}

// Sync socketpair - create a connected socket pair
static int32_t __yo_sync_socketpair(int32_t domain, int32_t sock_type, int32_t protocol, int32_t* sv) {
  int result = socketpair(domain, sock_type, protocol, (int*)sv);
  return (result < 0) ? -errno : 0;
}

// Sync clock_gettime - read current clock time
static int32_t __yo_sync_clock_gettime(int32_t clock_id, int64_t* sec, int64_t* nsec) {
  struct timespec ts;
  int result = clock_gettime((clockid_t)clock_id, &ts);
  if (result < 0) {
    return -errno;
  }
  *sec = (int64_t)ts.tv_sec;
  *nsec = (int64_t)ts.tv_nsec;
  return 0;
}

// Sync uname - system identification
static int32_t __yo_sync_uname(void* buf) {
  int result = uname((struct utsname*)buf);
  return (result < 0) ? -errno : 0;
}

// Sync gethostname - read host name
static int32_t __yo_sync_gethostname(char* name, size_t len) {
  int result = gethostname(name, len);
  if (result < 0) {
    return -errno;
  }
  if (len > 0) {
    name[len - 1] = '\0';
  }
  return 0;
}

// Sync umask - set process file mode creation mask
static int32_t __yo_sync_umask(int32_t mask) {
  mode_t prev = umask((mode_t)mask);
  return (int32_t)prev;
}

// ============================================================================
// Socket Address Helpers (macOS)
// ============================================================================

static size_t __yo_sockaddr_in_size(void) {
  return sizeof(struct sockaddr_in);
}

static size_t __yo_sockaddr_in6_size(void) {
  return sizeof(struct sockaddr_in6);
}

static size_t __yo_sockaddr_un_size(void) {
  return sizeof(struct sockaddr_un);
}

static size_t __yo_sockaddr_storage_size(void) {
  return sizeof(struct sockaddr_storage);
}

static void __yo_sockaddr_set_family(void* addr, uint16_t family) {
  ((struct sockaddr*)addr)->sa_family = family;
}

static uint16_t __yo_sockaddr_get_family(void* addr) {
  return ((struct sockaddr*)addr)->sa_family;
}

static void __yo_sockaddr_in_set_port(void* addr, uint16_t port) {
  ((struct sockaddr_in*)addr)->sin_port = htons(port);
}

static uint16_t __yo_sockaddr_in_get_port(void* addr) {
  return ntohs(((struct sockaddr_in*)addr)->sin_port);
}

static void __yo_sockaddr_in_set_addr(void* addr, uint32_t ip) {
  ((struct sockaddr_in*)addr)->sin_addr.s_addr = ip;
}

static uint32_t __yo_sockaddr_in_get_addr(void* addr) {
  return ((struct sockaddr_in*)addr)->sin_addr.s_addr;
}

static void __yo_sockaddr_in6_set_port(void* addr, uint16_t port) {
  ((struct sockaddr_in6*)addr)->sin6_port = htons(port);
}

static uint16_t __yo_sockaddr_in6_get_port(void* addr) {
  return ntohs(((struct sockaddr_in6*)addr)->sin6_port);
}

static void __yo_sockaddr_in6_set_addr(void* addr, const void* ip) {
  memcpy(&((struct sockaddr_in6*)addr)->sin6_addr, ip, 16);
}

static void __yo_sockaddr_in6_get_addr(void* addr, void* out) {
  memcpy(out, &((struct sockaddr_in6*)addr)->sin6_addr, 16);
}

static void __yo_sockaddr_un_set_path(void* addr, const char* path) {
  strncpy(((struct sockaddr_un*)addr)->sun_path, path, sizeof(((struct sockaddr_un*)addr)->sun_path) - 1);
}

static uint8_t* __yo_sockaddr_un_get_path(void* addr) {
  return (uint8_t*)(((struct sockaddr_un*)addr)->sun_path);
}

static int32_t __yo_inet_pton(int32_t af, const char* src, void* dst) {
  return inet_pton(af, src, dst);
}

static uint8_t* __yo_inet_ntop(int32_t af, const void* src, char* dst, uint32_t size) {
  return (uint8_t*)((char*)inet_ntop(af, src, dst, (socklen_t)size));
}

static uint16_t __yo_htons(uint16_t hostshort) {
  return htons(hostshort);
}

static uint16_t __yo_ntohs(uint16_t netshort) {
  return ntohs(netshort);
}

static uint32_t __yo_htonl(uint32_t hostlong) {
  return htonl(hostlong);
}

static uint32_t __yo_ntohl(uint32_t netlong) {
  return ntohl(netlong);
}

// Synchronous file operations
static int32_t __yo_file_open(const char* path, int32_t flags, int32_t mode) {
  int fd = open(path, flags, mode);
  int result = fd >= 0 ? fd : -errno;
  ASYNC_DEBUG("[Io] open(%s, 0x%x, 0%o) = %d\n", path, flags, mode, result);
  return result;
}

// __yo_kq_close_hook: see __yo_sync_dup2 above.
static void __yo_file_close(int32_t fd) {
  ASYNC_DEBUG("[Io] close(%d)\n", fd);
  if (__yo_kq_close_hook) __yo_kq_close_hook(fd);
  close(fd);
}

static int64_t __yo_file_size(int32_t fd) {
  struct stat st;
  if (fstat(fd, &st) < 0) {
    int result = -errno;
    ASYNC_DEBUG("[Io] fstat(%d) failed: %d\n", fd, result);
    return result;
  }
  ASYNC_DEBUG("[Io] fstat(%d) = %lld bytes\n", fd, (long long)st.st_size);
  return st.st_size;
}

// Fill a stat buffer from an OPEN DESCRIPTOR instead of a path — the fd form
// of __yo_async_statx_start, for a handle whose path is unknown or has since
// been renamed/unlinked. macOS has no AT_EMPTY_PATH (fstatat with an empty
// path is ENOENT), so this is a plain fstat(2) into the same struct stat
// the accessors below read. Returns 0 on success, -errno on failure.
static int32_t __yo_fstat(int32_t fd, void* statxbuf) {
  int result = fstat(fd, (struct stat*)statxbuf);
  return (result < 0) ? -errno : 0;
}

// On macOS, we use struct stat instead of struct statx
// These functions wrap struct stat access to match the Linux statx API
static size_t __yo_statx_buf_size(void) {
  return sizeof(struct stat);
}

static int64_t __yo_statx_size(void* statxbuf) {
  return (int64_t)((struct stat*)statxbuf)->st_size;
}

static uint32_t __yo_statx_mode(void* statxbuf) {
  return (uint32_t)((struct stat*)statxbuf)->st_mode;
}

static int64_t __yo_statx_mtime_sec(void* statxbuf) {
  return (int64_t)((struct stat*)statxbuf)->st_mtimespec.tv_sec;
}

static uint32_t __yo_statx_mtime_nsec(void* statxbuf) {
  return (uint32_t)((struct stat*)statxbuf)->st_mtimespec.tv_nsec;
}

static int64_t __yo_statx_atime_sec(void* statxbuf) {
  return (int64_t)((struct stat*)statxbuf)->st_atimespec.tv_sec;
}

static uint32_t __yo_statx_atime_nsec(void* statxbuf) {
  return (uint32_t)((struct stat*)statxbuf)->st_atimespec.tv_nsec;
}

static int64_t __yo_statx_ctime_sec(void* statxbuf) {
  return (int64_t)((struct stat*)statxbuf)->st_ctimespec.tv_sec;
}

static uint32_t __yo_statx_ctime_nsec(void* statxbuf) {
  return (uint32_t)((struct stat*)statxbuf)->st_ctimespec.tv_nsec;
}

static int64_t __yo_statx_btime_sec(void* statxbuf) {
  return (int64_t)((struct stat*)statxbuf)->st_birthtimespec.tv_sec;
}

static uint32_t __yo_statx_btime_nsec(void* statxbuf) {
  return (uint32_t)((struct stat*)statxbuf)->st_birthtimespec.tv_nsec;
}

static uint32_t __yo_statx_uid(void* statxbuf) {
  return (uint32_t)((struct stat*)statxbuf)->st_uid;
}

static uint32_t __yo_statx_gid(void* statxbuf) {
  return (uint32_t)((struct stat*)statxbuf)->st_gid;
}

static uint64_t __yo_statx_ino(void* statxbuf) {
  return (uint64_t)((struct stat*)statxbuf)->st_ino;
}

static uint64_t __yo_statx_dev_major(void* statxbuf) {
  return (uint64_t)major(((struct stat*)statxbuf)->st_dev);
}

static uint64_t __yo_statx_dev_minor(void* statxbuf) {
  return (uint64_t)minor(((struct stat*)statxbuf)->st_dev);
}

static uint64_t __yo_statx_nlink(void* statxbuf) {
  return (uint64_t)((struct stat*)statxbuf)->st_nlink;
}

static uint64_t __yo_statx_blksize(void* statxbuf) {
  return (uint64_t)((struct stat*)statxbuf)->st_blksize;
}

static uint64_t __yo_statx_blocks(void* statxbuf) {
  return (uint64_t)((struct stat*)statxbuf)->st_blocks;
}



// ============================================================================
// Hardware queries (std/thread: available_parallelism, cpu_id)
// ============================================================================
#include <sys/sysctl.h>
// Number of hardware threads (CPU cores)
static size_t __yo_get_hardware_threads(void) {
  int count;
  size_t size = sizeof(count);
  if (sysctlbyname("hw.ncpu", &count, &size, NULL, 0) == 0) {
    return (size_t)count;
  }
  return 1;
}
// The name std/thread declares (historically the async runtime's copy).
static size_t __yo_thread_get_hardware_threads(void) { return __yo_get_hardware_threads(); }
// CPU the current thread runs on; -1 when the platform cannot say.
static int __yo_get_cpu_id(void) {
  return -1;
}

// ============================================================================
// Async/Await Runtime - Per-Thread Cooperative Scheduler
// ============================================================================
// Cooperative async runtime with per-thread event loops. Each OS thread has its
// own scheduler and I/O backend — no shared state. Non-atomic refcounting.

// Continuation - a suspended async task waiting to be resumed
typedef struct __yo_continuation_t {
  void (*resume_fn)(void* state_machine);
  void* state_machine;
  struct __yo_continuation_t* next;
} __yo_continuation_t;

// Per-thread async task queue
typedef struct {
  __yo_continuation_t* head;
  __yo_continuation_t* tail;
  size_t count;
} __yo_async_task_queue_t;

// Thread-local async runtime state
static __thread __yo_async_task_queue_t __yo_thread_async_queue = {NULL, NULL, 0};
static __thread __yo_continuation_t* __yo_cont_free_list = NULL;

// One heap cell of an I/O-class future (an operation, a park, a yield, a join
// wait, a completed future), counted in a -DYO_ASYNC_STATS build.
static inline void* __yo_io_cell_alloc(size_t size) {
  __YO_ASYNC_STAT(__YO_AS_IO_CELLS);
  return __yo_rc_alloc(size);
}
// An operation's fields, pending and with no continuation, leaving its header
// alone: a cell's header is a fresh count of 1, an in-place operation's the
// one its placement wrote (__yo_io_op_place, plans/backlog/ALLOCATION_FREE_ASYNC.md
// AFA-8).
static inline void __yo_io_op_init(__yo_io_future_t* f) {
  atomic_init(&f->state, 0);
  f->vt = NULL;
  atomic_init(&f->continuation_fn, NULL);
  atomic_init(&f->continuation_sm, NULL);
  f->result = 0;
  f->cancel_fn = NULL;
  f->backend_link = NULL;
}
// An operation as its own heap cell: what an IoVTable entry of the cell shape
// (`-> IoFuture`) returns.
static inline __yo_io_future_t* __yo_io_cell_new(void) {
  __yo_io_future_t* f = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(f, 0, sizeof(__yo_io_future_t));
  f->header.ref_count = 1;
  __yo_io_op_init(f);
  return f;
}
static _Thread_local bool __yo_async_scheduler_initialized = false;
static _Thread_local size_t __yo_active_watch_count = 0;

// I/O subsystem init flag + forward declarations (per-thread)
static _Thread_local bool __yo_io_initialized = false;
static void __yo_io_init(void);
// Called when an event loop starts. A backend that must set up before the
// loop can wait (kqueue, IOCP, wasm) initializes here; the io_uring backend
// creates its ring on the loop's first kernel entry instead.
static void __yo_io_loop_start(void);
static void __yo_io_cleanup(void);
static bool __yo_has_pending_io(void);
static int __yo_io_poll(void);
static int __yo_io_wait(void);
// The thread-exit release (defined beside the abort machinery at the end of
// this runtime): installed as __yo_async_thread_exit_hook.
static void __yo_async_thread_exit_release(void);

// Waker / park state + forward declarations. The DEFINITIONS live further
// down, beside the rest of the waker machinery; they are declared here because
// the three event-loop drivers (__yo_async_poll_step,
// __yo_async_run_until_complete, __yo_async_wait_all) sit between the two and
// call them. The thread-local state has to be DEFINED here rather than
// declared, not merely declared: a static object has no forward-declaration
// spelling in C.
// See plans/archive/WAKER_BASED_SCHEDULING.md.
// ---------------------------------------------------------------------------
// The per-loop control block — the ONE piece of shared state in this runtime
// ---------------------------------------------------------------------------
// Everything else here is thread-local and touched only by the loop that owns
// it, which is the whole model: no mutexes, no atomics, no shared scheduler
// state. A cross-thread wake cannot join that model directly —
// __yo_async_enqueue_continuation writes an unsynchronized queue, and a thread
// parked in __yo_io_wait has no way to notice a foreign push at all.
//
// The resolution keeps the invariant rather than weakening it. Each loop owns
// ONE explicitly locked inbox plus a wakeup channel into its own I/O backend.
// A wake raised on a foreign thread pushes the TOKEN onto the owner's inbox
// and nudges that channel; the owner drains the inbox ON ITS OWN THREAD at the
// top of every tick and does the state change and the enqueue there. So
// exactly one new piece of shared state exists, it is locked, and every
// runtime variable stays single-threaded.
// See plans/archive/WAKER_BASED_SCHEDULING.md step 5.
//
// Nothing that crosses a thread boundary touches a REFERENCE COUNT. The park
// future's refcount is non-atomic like every other runtime object's, so the
// token — not the future — is what travels, the owner allocates and frees it,
// and a release raised on a foreign thread is deferred through the same inbox.
typedef struct __yo_waker_token_t {
  // OWNER-ONLY writes. Cleared by the owner loop (its drain, or a local
  // release), and only after the waker handle has been released, so no other
  // thread still holding the handle can race the store: a foreign
  // __yo_waker_is_woken reads it only while it holds the handle.
  __yo_io_future_t* future;
  struct __yo_loop_t* owner;
  // Inbox link. Written only under the owner's lock.
  struct __yo_waker_token_t* xnext;
  // 0 idle, 1 queued on the owner's inbox. The CAS is what makes a repeated
  // foreign wake idempotent without holding the lock to find out.
  _Atomic int queued;
  // Set by a foreign __yo_waker_release: the owner drops the token's reference
  // and frees the token when it drains the inbox.
  _Atomic int release_pending;
  // OWNERSHIP. Two things can hold a token and they finish with it in either
  // order, so neither may free it unilaterally:
  //   * the waker HANDLE the user code holds, dropped by __yo_waker_release;
  //   * the owner loop's INBOX, taken by a successful post and dropped by the
  //     drain.
  // A flag cannot express that. Before this counter, a foreign release set
  // release_pending and then called __yo_waker_post(t), and the drain could
  // observe the flag and free the token in between — so post dereferenced
  // freed memory, which is what AddressSanitizer caught on 'test
  // (macos-latest)' for run 34777537902
  // (issues/fixed/a-waker-token-is-freed-while-back-on-the-inbox.md).
  _Atomic int refs;
  // How many waker HANDLES share the token: 1 from __yo_waker_new, +1 per
  // __yo_waker_clone (std's Waker is a move-only value with Clone,
  // plans/archive/VALUES_BY_DEFAULT.md §3.13 A5). Each handle also holds one of
  // 'refs'. Only the LAST handle's release drops the park future and the
  // loop's live-waker count, so a token stays one live waker for the loop
  // however many handles it has. Atomic because a clone or a release may run
  // on a worker thread.
  _Atomic int handles;
  // A PARK token (plans/backlog/ALLOCATION_FREE_ASYNC.md AFA-8): the token is
  // the park's state, and the operation that waits on it is started in place,
  // in the waiting frame, only when the task awaits (__yo_async_park_op). So
  // the token cannot hold that operation's reference from the start, as a
  // cell park's token holds 'future': 'op' is the operation while it waits
  // (owner-only, linked and unlinked on the owner loop, each link holding one
  // reference to the operation and one to the token), and 'pstate' is the
  // park's answer: 0 waiting, -1 woken, -2 cancelled (its task was aborted).
  // A waker holds the token, never the frame (guard rail 3).
  bool park;
  __yo_io_future_t* op;
  _Atomic int pstate;
} __yo_waker_token_t;

typedef struct __yo_loop_t {
  __YO_THREAD_SYNC_TYPE lock;
  __yo_waker_token_t* xwake_head;
  __yo_waker_token_t* xwake_tail;
  // A lock-free "is the inbox worth locking for" read, for the hot predicate
  // the loop drivers call on every tick.
  _Atomic size_t xwake_count;
  // Waker tokens alive for tasks parked on THIS loop. Atomic because a token
  // is released wherever its last holder happens to be.
  _Atomic size_t live_wakers;
  // Blocking calls this loop is waiting on, running on other threads. While
  // this is non-zero the loop keeps waiting with no I/O outstanding and never
  // reports a wake deadlock: the wake is coming from outside its world.
  _Atomic size_t blocking_inflight;
  // Threads currently touching this loop from OUTSIDE it: a poster between
  // taking the loop's address and its last notify, a blocking_end between
  // its decrement and its notify. The loop is a _Thread_local, so its thread
  // must not exit while one is still in flight; __yo_async_loop_quiesce, run
  // before every teardown, waits for this to drain. Every visitor increments
  // it while the loop is provably alive (it holds a waker reference, or the
  // blocking bracket is still open), which is what makes the wait sufficient
  // (rule D7, plans/reference/PARALLELISM_RULES.md).
  _Atomic size_t visitors;
  // Backend wakeup channel, filled in by __yo_io_init.
  int notify_ready;
  int notify_fd;
  void* notify_handle;
} __yo_loop_t;

static _Thread_local __yo_loop_t __yo_this_loop;
static _Thread_local bool __yo_this_loop_ready = false;

// Nudge a loop out of a blocking backend wait. Defined by the platform I/O
// runtime, which owns the channel; a no-op where the target cannot have a
// second thread at all (wasm).
static void __yo_io_notify(__yo_loop_t* loop);

static __yo_loop_t* __yo_loop_self(void) {
  if (!__yo_this_loop_ready) {
    __yo_this_loop_ready = true;
    __yo_mutex_init(&__yo_this_loop.lock);
    __yo_this_loop.xwake_head = NULL;
    __yo_this_loop.xwake_tail = NULL;
    atomic_init(&__yo_this_loop.xwake_count, 0);
    atomic_init(&__yo_this_loop.live_wakers, 0);
    atomic_init(&__yo_this_loop.blocking_inflight, 0);
    atomic_init(&__yo_this_loop.visitors, 0);
    __yo_this_loop.notify_ready = 0;
    __yo_this_loop.notify_fd = -1;
    __yo_this_loop.notify_handle = NULL;
  }
  return &__yo_this_loop;
}

// How many waker tokens are alive for THIS loop.
static size_t __yo_async_live_wakers(void) {
  return atomic_load(&__yo_loop_self()->live_wakers);
}

// Is a foreign wake waiting to be drained?
static bool __yo_async_has_xwake(void) {
  return atomic_load(&__yo_loop_self()->xwake_count) > 0;
}

// Is this loop waiting on a blocking call running on another thread?
static bool __yo_async_has_blocking_inflight(void) {
  return atomic_load(&__yo_loop_self()->blocking_inflight) > 0;
}

// Could a wake still arrive from OUTSIDE this loop?
//
// The wake-deadlock report below reasons "in a single-threaded loop nothing
// can fire it", which is exactly right and stops being right the moment the
// process spawns a thread: that thread may be holding a waker token for a task
// parked here. So with any thread in the process, a live waker is a reason to
// WAIT rather than to conclude. A wake that never comes then hangs, which is
// honest — the runtime cannot tell that apart from one that is merely slow,
// and the same is true of every blocking join.
static bool __yo_async_foreign_wake_possible(void) {
  return (atomic_load(&__yo_threads_ever_spawned) > 0) && (__yo_async_live_wakers() > 0);
}

// spawn_blocking brackets: the loop must not conclude "nothing can happen"
// while a worker thread is still going to wake it.
static void __yo_async_blocking_begin(void) {
  atomic_fetch_add(&__yo_loop_self()->blocking_inflight, 1);
}
static void __yo_async_blocking_end(void* loop_p) {
  __yo_loop_t* loop = (__yo_loop_t*)loop_p;
  if (!loop) {
    return;
  }
  // The open bracket keeps the loop alive until the decrement, so the visit
  // is registered first; the loop's teardown then waits for the notify below
  // instead of letting it land on a dead _Thread_local.
  atomic_fetch_add(&loop->visitors, 1);
  atomic_fetch_sub(&loop->blocking_inflight, 1);
  __yo_io_notify(loop);
  atomic_fetch_sub(&loop->visitors, 1);
}
// Wait for every outside visitor (a poster, a blocking_end) to finish with
// this loop. Called right before the loop is torn down; by then nothing keeps
// the loop alive, so no NEW visitor can start, and the ones in flight are a
// few instructions from done.
static void __yo_thread_yield(void);
static void __yo_async_drain_xwakes(void);
static void __yo_async_loop_quiesce(void) {
  __yo_loop_t* loop = __yo_loop_self();
  while (atomic_load(&loop->visitors) > 0) {
    __yo_thread_yield();
  }
  // A visitor that finished during the wait may have left a token on the
  // inbox: a foreign release whose post re-queued it after this loop's drain
  // had already consumed the release (the drain cleared 'queued', the
  // release's CAS then won). Nothing else will drain it once the thread
  // exits, so drain it now: its release is consumed and its inbox reference
  // dropped, so the token is freed instead of leaked
  // (issues/fixed/a-release-re-queued-after-the-owners-last-drain-leaks-its-waker-token.md).
  __yo_async_drain_xwakes();
}
static void* __yo_async_loop_self_ptr(void) {
  return (void*)__yo_loop_self();
}
// The pending yields, linked through each operation's backend_link (a yield
// has no backend registration), newest first; the list holds one reference
// to each.
static _Thread_local __yo_io_future_t* __yo_yield_pending = NULL;
static void __yo_async_drain_yields(void);
static void __yo_async_drain_xwakes(void);
static bool __yo_async_has_pending_yield(void);
static bool __yo_async_has_pending_work(void);
static void __yo_async_report_wake_deadlock(void);

// Initialize async scheduler (lightweight - just sets flag)
static void __yo_async_scheduler_init(void) {
  if (__yo_async_scheduler_initialized) {
    return;
  }
  __yo_async_scheduler_initialized = true;
  ASYNC_DEBUG("[ASYNC] Scheduler initialized\n");
}

// Free this thread's recycled continuation nodes. The pool is thread-local, so
// a node still in it when the thread exits is unreachable: LeakSanitizer
// reported one for every program that awaited synchronously (a test body, a
// plain main(io)), where no event loop ends to free it. The loop drivers call
// this at their end; the thread-exit hook (__yo_async_thread_exit_release,
// armed by __yo_async_arm_thread_exit) calls it after releasing the tasks
// still queued or parked on the dying thread.
static void __yo_async_free_cont_pool(void) {
  // A yield still parked when its thread exits is completed by no drain: the
  // list holds a reference to each future, released here like the timer
  // heap's in __yo_io_cleanup. An aborted yield is such a one — abort has no
  // cancel path for it, and nothing drives the loop again.
  while (__yo_yield_pending) {
    __yo_io_future_t* yf = __yo_yield_pending;
    __yo_yield_pending = (__yo_io_future_t*)yf->backend_link;
    yf->backend_link = NULL;
    __yo_decr_rc((void*)yf);
  }
  while (__yo_cont_free_list) {
    __yo_continuation_t* node = __yo_cont_free_list;
    __yo_cont_free_list = node->next;
    __yo_free(node);
  }
  __yo_sm_pools_drain();
  // The rest of the thread's async state, for the same reason: a program that
  // awaits synchronously (a test body, a plain main(io)) never ends an event
  // loop, so __yo_io_cleanup never ran for it and the backend's per-thread
  // arrays (the timer heap) leaked
  // (issues/fixed/thread-local-async-registries-leak-at-thread-exit.md). It
  // is idempotent: the loop drivers call the cleanup themselves too.
  __yo_io_cleanup();
}

// Arm the thread-exit hook. Everything that creates per-thread async runtime
// state calls this: the continuation pool on its first node, every
// backend's __yo_io_init, and __yo_waker_new (the loop's inbox). Arming only
// from the pool left a thread whose awaits never allocated a continuation
// (a plain main(io) awaiting raw I/O or a sleep) exiting with its backend
// alive: the kqueue, the timer heap, the slot table and the node pools
// (issues/fixed/a-loop-driven-only-by-synchronous-awaits-never-releases-its-io-backend.md).
static inline void __yo_async_arm_thread_exit(void) {
  __yo_async_thread_exit_hook = __yo_async_thread_exit_release;
}

// Enqueue a continuation on the current thread's event loop (no refcount mgmt).
static void __yo_async_enqueue_continuation(void (*resume_fn)(void*), void* state_machine) {
  ASYNC_DEBUG("[ASYNC] Enqueueing continuation: resume_fn=%p, sm=%p\n", (void*)resume_fn, state_machine);
  __yo_continuation_t* cont;
  if (__yo_cont_free_list) {
    cont = __yo_cont_free_list;
    __yo_cont_free_list = cont->next;
  } else {
    cont = (__yo_continuation_t*)__yo_rc_alloc(sizeof(__yo_continuation_t));
    __yo_async_arm_thread_exit();
  }
  cont->resume_fn = resume_fn;
  cont->state_machine = state_machine;
  cont->next = NULL;
  if (__yo_thread_async_queue.tail) {
    __yo_thread_async_queue.tail->next = cont;
    __yo_thread_async_queue.tail = cont;
  } else {
    __yo_thread_async_queue.head = cont;
    __yo_thread_async_queue.tail = cont;
  }
  __yo_thread_async_queue.count++;
  ASYNC_DEBUG("[ASYNC] Queue count: %zu\n", __yo_thread_async_queue.count);
}

// Spawn an async task by enqueueing it (no refcount increment).
static void __yo_async_spawn_task(void (*resume_fn)(void*), void* state_machine) {
  ASYNC_DEBUG("[ASYNC] Spawning task: resume_fn=%p, sm=%p\n", (void*)resume_fn, state_machine);
  __yo_async_enqueue_continuation(resume_fn, state_machine);
}

// Same-step hand-off. When a task completes (or aborts) while the loop is
// running ready tasks, the waiter it wakes runs right after it, in the SAME
// scheduler step, instead of queueing behind every other ready task and an
// I/O poll: a chain of N awaiting tasks used to take N+1 steps to finish
// (plans/archive/ASYNC_STATE_MACHINE_GENERATION.md §3.4, 2.2x on a depth-4 chain with
// I/O pending). One LIFO slot, drained by __yo_async_run_task after the task
// returns — so the C stack never grows — and capped per task so a long chain
// still yields. Outside a task run the slot is never used, so nothing else in
// the loop has to know about it.
static _Thread_local void (*__yo_handoff_fn)(void*) = NULL;
static _Thread_local void* __yo_handoff_sm = NULL;
static _Thread_local int __yo_in_task_run = 0;
static void __yo_async_wake(void (*fn)(void*), void* sm) {
  if (__yo_in_task_run > 0 && __yo_handoff_fn == NULL) {
    __yo_handoff_fn = fn;
    __yo_handoff_sm = sm;
    return;
  }
  __yo_async_spawn_task(fn, sm);
}


// How many task resume functions are on the C stack right now. Zero at the
// top level (async main's loop, a synchronous await in main or a test body,
// JoinHandle.await / the std/async combinators called from there). Non-zero
// means the event loop is being driven from INSIDE a task — see
// __yo_async_poll_step.
// Per THREAD: every worker thread (std/sync ThreadPool, Thread.spawn) runs its
// own event loop over its own thread-local queue, and a task resuming on one
// thread must not make a blocking await on another look nested (the first CI
// run of the guard aborted tests/thread-pool.test.yo exactly that way).
static __thread int __yo_async_task_depth = 0;

// Run one dequeued task, then the waiters it handed off.
static void __yo_async_run_task(__yo_continuation_t* cont) {
  __yo_async_task_depth++;
  __yo_in_task_run++;
  cont->resume_fn(cont->state_machine);
  int hops = 0;
  while (__yo_handoff_fn) {
    void (*f)(void*) = __yo_handoff_fn;
    void* a = __yo_handoff_sm;
    __yo_handoff_fn = NULL;
    __yo_handoff_sm = NULL;
    if (hops++ >= 64) {
      __yo_async_spawn_task(f, a);  // a long chain still yields
      break;
    }
    f(a);
  }
  __yo_in_task_run--;
  __yo_async_task_depth--;
}

// Read by every thread's loop: atomic, so the first reads racing to fill the
// cache are not a data race (each computes the same value from the same
// environment variable).
static _Atomic int __yo_async_strict_cached = -1;
static int __yo_async_strict_nesting(void) {
  int c = atomic_load_explicit(&__yo_async_strict_cached, memory_order_relaxed);
  if (c < 0) {
    const char* v = getenv("YO_ASYNC_STRICT");
    c = (v && v[0] && v[0] != '0') ? 1 : 0;
    atomic_store_explicit(&__yo_async_strict_cached, c, memory_order_relaxed);
  }
  return c;
}

// Process the tasks that are ready NOW (non-blocking). Bounded to the queue
// length at entry: a task that re-enqueues itself on every resume (a loop
// awaiting yield_now, a poll-until-finished race) would otherwise keep this
// drain busy forever and the I/O poll that follows in __yo_async_poll_step
// would never run — timers and sockets starve and the program spins
// (issues/fixed/async-yield-loop-starves-io-poll.md). Continuations queued
// during this step run in the next step, after one I/O poll.
// Returns the number of tasks resumed, so the caller knows whether anything a
// blocking waiter watches may have changed in this step.
static int __yo_async_run_ready_tasks(void) {
  // BEFORE the budget snapshot: a foreign wake has already paid for a thread
  // hop, so it runs in THIS step rather than the next one. (A yield is the
  // opposite case and is drained after — see below.)
  __yo_async_drain_xwakes();
  int budget = (int)__yo_thread_async_queue.count;
  // AFTER the snapshot, deliberately: a completed yield enqueues its
  // continuation past the budget, so it resumes in the NEXT step — with one
  // __yo_io_poll() in between, which is the whole point of yielding.
  __yo_async_drain_yields();
  int ran = 0;
  while (__yo_thread_async_queue.head && budget > 0) {
    ran++;
    budget--;
    __yo_continuation_t* cont = __yo_thread_async_queue.head;
    __yo_thread_async_queue.head = cont->next;
    if (!__yo_thread_async_queue.head) {
      __yo_thread_async_queue.tail = NULL;
    }
    __yo_thread_async_queue.count--;
    __yo_async_run_task(cont);
    cont->next = __yo_cont_free_list;
    __yo_cont_free_list = cont;
  }
  return ran;
}

// One step of the event loop: drain task queue, then poll/wait for I/O.
static void __yo_async_poll_step(void) {
  // Re-entrancy guard (C37, issues/fixed/sync-await-in-plain-fn-nests-the-event-loop.md).
  // Every blocking wait — an io.await in a NON-io.async function,
  // JoinHandle.await, std/async's join_all/race/any/timeout — is a loop over
  // this function. Reached from inside a task it nests the event loop: every
  // task below on the C stack is frozen until the awaited I/O completes, and
  // when that I/O depends on one of them the program deadlocks silently (or a
  // frozen frame is resumed underneath itself). Fail here, deterministically,
  // at the first offending call instead.
  // Armed by YO_ASYNC_STRICT=1 (the test runner sets it for every test child,
  // so tests/ is enforced). Off by default for now: the compiler's own build
  // scheduler still drives spawned tasks that call plain awaiting helpers
  // (issues/retired/compiler-build-runner-nests-event-loop.md); those nestings cannot
  // deadlock (their I/O never depends on a sibling task) but the guard cannot
  // tell. Flip the default once that is refactored.
  if (__yo_async_task_depth > 0 && __yo_async_strict_nesting()) {
    fflush(stdout); fprintf(stderr,
      "panic: a blocking await ran inside an async task: an io.await in a "
      "non-io.async function, JoinHandle.await, or a std/async combinator "
      "(join_all/race/any/timeout) was called from a spawned or awaited task. "
      "That nests the event loop and can deadlock. Make the function an "
      "io.async future and await it; to race tasks from inside a task, poll "
      "is_finished() and await yield_now(io).\n");
    fflush(stderr);
    __yo_abort();
  }
  int ran = __yo_async_run_ready_tasks();
  if (__yo_io_initialized) {
    // Block for I/O only in a step where NOTHING ran. A resumed task may have
    // completed the very future the caller is waiting on (every blocking
    // waiter — a top-level io.await, JoinHandle.await, the std/async
    // combinators — re-checks its predicate between steps, not inside one);
    // blocking here anyway parks the thread on unrelated pending I/O, e.g. a
    // spawned server's accept that nobody will ever connect to. kqueue's
    // 100 ms wait timeout hid this on macOS; io_uring_wait_cqe waits forever
    // (issues/fixed/event-loop-blocks-after-completing-the-awaited-future.md).
    // Same rule as __yo_async_wait_all's !tasks_processed.
    //
    // When this step IS going to block, the 0-timeout poll is skipped: every
    // backend's __yo_io_wait performs the same completion drain, the same
    // submission flush and the same tick __yo_io_poll would have done, so the
    // extra non-blocking syscall only added latency to the common
    // one-completion-per-iteration shape. (A wait that is NOT given the tick
    // starves the watches: the Linux epoll and macOS waits had to learn it.)
    // It also closes the other way this step blocked after its future was
    // done: polling first, completing a top-level await's I/O future (which
    // runs no task), and then waiting on unrelated I/O
    // (issues/fixed/a-top-level-await-completed-by-the-io-poll-blocks-on-unrelated-io.md).
    // The wait itself returns as soon as it has drained a completion.
    if (ran == 0 && !__yo_thread_async_queue.head && !__yo_async_has_pending_yield()
        && !__yo_async_has_xwake()
        && ((__yo_has_pending_io() || __yo_async_has_blocking_inflight())
            || __yo_async_foreign_wake_possible())) {
      __yo_io_wait();
    } else {
      __yo_io_poll();
    }
  }
}

// One step, for a caller that is polling a predicate rather than a future:
// reports whether anything could still change. False means the caller's
// predicate will never become true, so it must stop rather than spin.
static bool __yo_async_poll_step_live(void) {
  __yo_async_poll_step();
  if (__yo_thread_async_queue.head) {
    return true;
  }
  if (__yo_async_has_pending_yield()) {
    return true;
  }
  if (__yo_async_has_xwake() || __yo_async_has_blocking_inflight()
      || __yo_async_foreign_wake_possible()) {
    return true;
  }
  if (__yo_has_pending_io()) {
    return true;
  }
  if (__yo_async_live_wakers() > 0) {
    __yo_async_report_wake_deadlock();
  }
  return false;
}

// Run event loop until a specific Future completes (for async main).
static void __yo_async_run_until_complete(void* future_ptr) {
  if (!__yo_async_scheduler_initialized) {
    __yo_async_scheduler_init();
  }
  __yo_io_loop_start();
  ASYNC_DEBUG("[ASYNC] Starting event loop for future=%p\n", future_ptr);
  typedef struct { int state; } generic_future_t;
  generic_future_t* future = (generic_future_t*)future_ptr;
  int __future_state = future->state;
  while (__future_state != -1 && __future_state != -2) {
    int tasks_run = 0;
    __yo_async_drain_xwakes();
    __yo_async_drain_yields();
    while (tasks_run < 100) {
      __yo_continuation_t* cont = __yo_thread_async_queue.head;
      if (!cont) break;
      __yo_thread_async_queue.head = cont->next;
      if (!__yo_thread_async_queue.head) {
        __yo_thread_async_queue.tail = NULL;
      }
      __yo_thread_async_queue.count--;
      __yo_async_run_task(cont);
      cont->next = __yo_cont_free_list;
      __yo_cont_free_list = cont;
      tasks_run++;
    }
    // Same skip as __yo_async_poll_step: when this iteration is about to
    // block, the backend's wait call already drains, submits and ticks, so
    // the 0-timeout poll syscall is pure overhead on the hot path.
    if (tasks_run == 0 && !__yo_thread_async_queue.head
        && !__yo_async_has_pending_yield() && !__yo_async_has_xwake()
        && ((__yo_has_pending_io() || __yo_async_has_blocking_inflight())
            || __yo_async_foreign_wake_possible())) {
      __yo_io_wait();
      __future_state = future->state;
      if (__future_state == -1 || __future_state == -2) {
        break;
      }
      continue;
    }
    __yo_io_poll();
    // Re-read the state AFTER the poll: the drain above may have completed
    // the main future while other I/O (a parked accept, a timer) stays
    // pending — waiting on it would keep the process alive after main
    // returned (the Linux-only "loop stays alive" hang; same rule as
    // __yo_async_poll_step).
    __future_state = future->state;
    if (__future_state == -1 || __future_state == -2) {
      break;
    }
    if (!__yo_thread_async_queue.head) {
      if (!__yo_async_has_pending_work()) {
        if (__future_state != -1 && __future_state != -2) {
          break;
        }
      } else if (!__yo_has_pending_io()) {
        // Live wakers but no I/O to wait on: in a single-threaded loop
        // nothing can fire them. Report and stop rather than spin.
        __yo_async_report_wake_deadlock();
        break;
      }
    }
  }
  __yo_async_loop_quiesce();
  __yo_io_cleanup();
  __yo_async_free_cont_pool();
  ASYNC_DEBUG("[ASYNC] Event loop finished, future state=%d\n", future->state);
  if (future->state == -2) {
    fflush(stdout); fprintf(stderr, "panic: async main Future was aborted\n");
    __yo_abort();
  }
}

// Wait for all async tasks to complete (drains the queue).
static void __yo_async_wait_all(void) {
  if (!__yo_async_scheduler_initialized) {
    return;
  }
  __yo_io_loop_start();
  while (true) {
    bool tasks_processed = false;
    __yo_async_drain_xwakes();
    __yo_async_drain_yields();
    while (__yo_thread_async_queue.head) {
      __yo_continuation_t* cont = __yo_thread_async_queue.head;
      __yo_thread_async_queue.head = cont->next;
      if (!__yo_thread_async_queue.head) {
        __yo_thread_async_queue.tail = NULL;
      }
      __yo_thread_async_queue.count--;
      __yo_async_run_task(cont);
      __yo_free(cont);
      tasks_processed = true;
    }
    // Same skip as __yo_async_poll_step: the blocking wait subsumes the
    // 0-timeout poll on every backend, so an iteration that is about to
    // block takes one syscall, not two.
    if (!tasks_processed && !__yo_thread_async_queue.head
        && !__yo_async_has_pending_yield() && !__yo_async_has_xwake()
        && ((__yo_has_pending_io() || __yo_async_has_blocking_inflight())
            || __yo_async_foreign_wake_possible())) {
      __yo_io_wait();
      continue;
    }
    __yo_io_poll();
    if (!__yo_thread_async_queue.head && !__yo_async_has_pending_yield()
        && !__yo_async_has_xwake() && !__yo_async_has_blocking_inflight()
        && !__yo_async_foreign_wake_possible() && !__yo_has_pending_io()) {
      if (__yo_async_live_wakers() > 0) {
        __yo_async_report_wake_deadlock();
      }
      break;
    }
  }
  __yo_async_free_cont_pool();
}

// ============================================================================
// Concurrency Helper Functions (from std/concurrency.yo)
// ============================================================================
// __yo_thread_get_hardware_threads / __yo_get_hardware_threads / __yo_get_cpu_id
// are emitted by the ALWAYS-present sys runtime (runtime-io-common.yo) — a
// program that uses neither async nor threads still calls
// std/thread.available_parallelism
// (issues/fixed/get-hardware-threads-links-only-with-async-runtime.md).
static void __yo_thread_set_maximum_threads(size_t num) {
  ASYNC_DEBUG("[CONCURRENCY] set_maximum_threads(%zu) - no-op for async/await\n", num);
  (void)num;
}

static size_t __yo_get_thread_id(void) {
  uint64_t tid;
  pthread_threadid_np(NULL, &tid);
  return (size_t)tid;
}

static void __yo_thread_yield(void) {
  sched_yield();
}

// Async yield - an immediately-ready Future for cooperative yielding
typedef struct __yo_yield_future_t {
  int state;
  void (*continuation_fn)(void*);
  void* continuation_sm;
} __yo_yield_future_t;

static __yo_yield_future_t __yo_async_yield(void) {
  __yo_yield_future_t future;
  future.state = -1;
  future.continuation_fn = NULL;
  future.continuation_sm = NULL;
  return future;
}

// ============================================================================
// Waker / park — "resume THIS task"
// ============================================================================
// The primitive every peer-waiting primitive needs
// (plans/archive/WAKER_BASED_SCHEDULING.md). Without it, everything that waits
// on ANOTHER TASK's progress — yield, a contended async Mutex, a blocked
// Channel send/recv — polls a 1 ms timer, which puts a millisecond floor under
// every hand-off.
//
// A parked task is suspended on an ordinary __yo_io_future_t that NO backend
// will ever complete: only __yo_waker_wake does. That is the entire
// difference from an I/O future, and it is why the loop needs a count of live
// wakers below — __yo_has_pending_io() asks the I/O backend, which knows about
// sockets, timers and file operations and cannot know about a park.
//
// The await point's own protocol is what makes an early wake safe: it reads
// the future state FIRST, and only registers a continuation if it is still
// pending (state-machine.yo, _emit_await_suspension_core). So a wake that
// arrives before the task suspends leaves state == -1 with no continuation,
// and the await point resumes inline instead of suspending. Nothing is lost.

// How many waker TOKENS are alive. Not how many tasks are parked: a parked
// task always has at least one live waker somewhere (whoever is going to wake
// it holds one), and if every waker for it is dropped then nothing can ever
// wake it. So this is the right liveness question for the loop to ask, and it
// is answerable without a dispose hook on the future.
// A park has no backend registration, so it can always be taken back: a
// cancelled task's park is aborted (-2), and a later wake finds it terminal
// and does nothing. That is what lets a waiter list skip a waiter whose task
// was cancelled instead of spending its one wake on it
// (issues/fixed/abort-does-not-cancel-a-nested-future-the-orphan-keeps-running.md).
static bool __yo_park_cancel(__yo_io_future_t* f) {
  (void)f;
  return true;
}

// Create a park future: pending, with no backend registration (the cell
// shape of the IoVTable entry, `park(ctx) -> IoFuture`).
static __yo_io_future_t* __yo_async_park_start(void) {
  __yo_io_future_t* f = __yo_io_cell_new();
  f->cancel_fn = __yo_park_cancel;
  return f;
}

// Hand out a waker for the future, taking a REFERENCE so the token cannot
// outlive the future it resumes — the mistake Watcher's non-owning callback
// pointer made
// (issues/fixed/a-dropped-watcher-leaves-the-event-loop-calling-freed-memory.md).
// Balanced by __yo_waker_release.
static void* __yo_waker_new(void* f) {
  if (!f) {
    return NULL;
  }
  __yo_waker_token_t* t = (__yo_waker_token_t*)__yo_rc_alloc(sizeof(__yo_waker_token_t));
  // A waker makes this thread's loop a target of foreign posts, and only the
  // thread-exit release drains an inbox no loop driver ends: a main(io) that
  // parks with a plain await arms nothing else
  // (issues/fixed/2026-10-16-the-thread-exit-release-leaks-a-join-wait-and-a-waker-token-posted-after-the-last-tick.md).
  __yo_async_arm_thread_exit();
  __yo_incr_rc(f);
  t->future = (__yo_io_future_t*)f;
  t->owner = __yo_loop_self();
  t->xnext = NULL;
  atomic_init(&t->queued, 0);
  atomic_init(&t->release_pending, 0);
  // One reference: the handle this call returns.
  atomic_init(&t->refs, 1);
  atomic_init(&t->handles, 1);
  t->park = false;
  t->op = NULL;
  atomic_init(&t->pstate, 0);
  atomic_fetch_add(&t->owner->live_wakers, 1);
  return (void*)t;
}

// A park token (std/async/waker's `Park.new`, AFA-8): waiting, no waker
// handle yet, one reference (the park's own). The park is not a waker: the
// loop counts a park as wakeable only while a waker handle on it is alive.
static void* __yo_waker_park_new(void) {
  __yo_waker_token_t* t = (__yo_waker_token_t*)__yo_rc_alloc(sizeof(__yo_waker_token_t));
  __yo_async_arm_thread_exit();
  t->future = NULL;
  t->owner = __yo_loop_self();
  t->xnext = NULL;
  atomic_init(&t->queued, 0);
  atomic_init(&t->release_pending, 0);
  atomic_init(&t->refs, 1);
  atomic_init(&t->handles, 0);
  t->park = true;
  t->op = NULL;
  atomic_init(&t->pstate, 0);
  return (void*)t;
}

// A waker handle on a park token (`Park.waker`). Owner loop only, like the
// park itself; a handle's own clone (__yo_waker_clone) is safe anywhere.
static void* __yo_waker_park_waker(void* p) {
  __yo_waker_token_t* t = (__yo_waker_token_t*)p;
  atomic_fetch_add(&t->refs, 1);
  if (atomic_fetch_add(&t->handles, 1) == 0) {
    atomic_fetch_add(&t->owner->live_wakers, 1);
  }
  return p;
}

// The park's own reference, dropped when the park is (after its wait, or
// unwaited).
static void __yo_waker_token_unref(__yo_waker_token_t* t);
static void __yo_waker_park_drop(void* p) {
  __yo_waker_token_unref((__yo_waker_token_t*)p);
}

// Unlink a park token from the operation waiting on it: drops the link's
// references to both. Owner loop only.
static void __yo_park_unlink(__yo_waker_token_t* t) {
  __yo_io_future_t* op = t->op;
  if (!op) {
    return;
  }
  t->op = NULL;
  op->backend_link = NULL;
  __yo_decr_rc((void*)op);
  __yo_waker_token_unref(t);
}

// A park operation is taken back by unlinking it: the park reads cancelled,
// so a waiter list that wakes it learns the wake reached no live task.
static bool __yo_park_op_cancel(__yo_io_future_t* f) {
  __yo_waker_token_t* t = (__yo_waker_token_t*)f->backend_link;
  if (t) {
    int expected = 0;
    (void)atomic_compare_exchange_strong(&t->pstate, &expected, -2);
    __yo_park_unlink(t);
  }
  return true;
}

// Start the wait on the park token `p` in `f` (the in-place IoVTable
// entry `park(ctx, op, token)`). A park woken before its task waits
// completes at once, so the await takes the inline fast path.
static void __yo_async_park_op(__yo_io_future_t* f, void* p) {
  __yo_waker_token_t* t = (__yo_waker_token_t*)p;
  __yo_io_op_init(f);
  f->cancel_fn = __yo_park_op_cancel;
  if (!t || !t->park || t->op || atomic_load(&t->pstate) != 0) {
    // Woken already (or not a park token, or one some other wait holds):
    // nothing to wait for.
    atomic_store(&f->state, -1);
    return;
  }
  t->op = (__yo_io_future_t*)__yo_incr_rc((void*)f);
  f->backend_link = (void*)t;
  atomic_fetch_add(&t->refs, 1);
}

// Another handle on the same token (std's Waker.clone). Safe on any thread:
// it touches only the token's atomic counts, never the park future, whose
// count is non-atomic and belongs to the owner loop. The caller holds a
// handle, so the token is alive and its future is not released yet. Balanced
// by __yo_waker_release.
static void* __yo_waker_clone(void* p) {
  if (!p) {
    return NULL;
  }
  __yo_waker_token_t* t = (__yo_waker_token_t*)p;
  atomic_fetch_add(&t->handles, 1);
  atomic_fetch_add(&t->refs, 1);
  return p;
}

// Complete a park future and enqueue whoever is suspended on it. ONLY ever
// called on the loop that owns the future, so every field it touches — the
// ready queue included — is single-threaded exactly as before.
static void __yo_waker_wake_local(__yo_io_future_t* f) {
  int expected = 0;
  if (!atomic_compare_exchange_strong(&f->state, &expected, -1)) {
    return;
  }
  void (*cont)(void*) = atomic_exchange(&f->continuation_fn, NULL);
  void* sm = atomic_load(&f->continuation_sm);
  if (cont) {
    atomic_store(&f->continuation_sm, NULL);
    __yo_async_enqueue_continuation(cont, sm);
  }
}

// Fire a token on its owner loop: a cell park's future completes, a park
// token reads woken and the operation waiting on it (if any) completes.
static void __yo_waker_fire_local(__yo_waker_token_t* t) {
  if (t->park) {
    int expected = 0;
    if (!atomic_compare_exchange_strong(&t->pstate, &expected, -1)) {
      return;
    }
    __yo_io_future_t* op = t->op;
    if (op) {
      __yo_waker_wake_local(op);
      __yo_park_unlink(t);
    }
    return;
  }
  if (t->future) {
    __yo_waker_wake_local(t->future);
  }
}

// Release one reference to a token; the last one out frees it. The token's
// memory is plain malloc, so any thread may do the free — what may NOT happen
// on a foreign thread is touching 'future' -- the non-atomic refcount, which is why
// 'release_pending' still defers that one step to the owner's drain.
static void __yo_waker_token_unref(__yo_waker_token_t* t) {
  if (!t) {
    return;
  }
  if (atomic_fetch_sub(&t->refs, 1) == 1) {
    __yo_free(t);
  }
}

// Hand a token to its owner loop and nudge that loop awake. The push is the
// only shared write, and the CAS above it makes a repeated wake free.
//
// The caller must already hold a reference — every caller does, either the
// handle (__yo_waker_wake, __yo_waker_release) or the inbox. Without that this
// function would be racing a concurrent free of its own argument.
//
// INVARIANT, and it is not obvious from this file: __yo_io_notify MUST NOT be
// called while holding owner->lock. The Linux backend's notify takes that same
// mutex to close a TOCTOU against __yo_io_cleanup closing the eventfd, and the
// mutex is not recursive — so moving the notify below up into the locked
// section, which reads as an obvious tidy-up, deadlocks every Linux program
// that uses a cross-thread wake, and nothing else. Both call sites in this
// function are deliberately outside the lock.
static void __yo_waker_post(__yo_waker_token_t* t) {
  __yo_loop_t* owner = t->owner;
  // A wake's caller holds a token reference whose waker is still counted
  // live on the owner, so the owner cannot have exited yet; register the
  // visit before anything else. A foreign release has published
  // release_pending, after which that count may already be gone, so it
  // registers its own visit first (__yo_waker_release) and this one nests.
  atomic_fetch_add(&owner->visitors, 1);
  int expected = 0;
  if (!atomic_compare_exchange_strong(&t->queued, &expected, 1)) {
    // Already on the inbox: the owner will see the state this wake just set.
    __yo_io_notify(owner);
    atomic_fetch_sub(&owner->visitors, 1);
    return;
  }
  // The CAS won, so this call is the one that puts the token on the inbox:
  // take the inbox's reference BEFORE linking it, so the drain always has a
  // reference to drop and never frees a token a releaser is still inside.
  atomic_fetch_add(&t->refs, 1);
  __yo_mutex_lock(&owner->lock);
  t->xnext = NULL;
  if (owner->xwake_tail) {
    owner->xwake_tail->xnext = t;
  } else {
    owner->xwake_head = t;
  }
  owner->xwake_tail = t;
  atomic_fetch_add(&owner->xwake_count, 1);
  __yo_mutex_unlock(&owner->lock);
  __yo_io_notify(owner);
  atomic_fetch_sub(&owner->visitors, 1);
}

// Consume a token's pending release exactly once (the exchange is what makes
// the drain's two checks safe): drop the park future's reference and the
// loop's live-waker count for that waker. Owner loop only.
static void __yo_waker_consume_release(__yo_waker_token_t* t, __yo_loop_t* loop) {
  if (!atomic_exchange(&t->release_pending, 0)) {
    return;
  }
  if (t->future) {
    __yo_decr_rc((void*)t->future);
    t->future = NULL;
  }
  atomic_fetch_sub(&loop->live_wakers, 1);
}

// Drain the inbox onto this loop's own ready queue. Takes the whole list under
// the lock and then works outside it, so a wake raised while this runs lands
// on the next list instead of blocking the waker.
static void __yo_async_drain_xwakes(void) {
  __yo_loop_t* loop = __yo_loop_self();
  if (atomic_load(&loop->xwake_count) == 0) {
    return;
  }
  __yo_mutex_lock(&loop->lock);
  __yo_waker_token_t* t = loop->xwake_head;
  loop->xwake_head = NULL;
  loop->xwake_tail = NULL;
  atomic_store(&loop->xwake_count, 0);
  __yo_mutex_unlock(&loop->lock);
  while (t) {
    __yo_waker_token_t* next = t->xnext;
    t->xnext = NULL;
    __yo_waker_fire_local(t);
    // A release raised on a foreign thread (or a local one while a wake was
    // queued) defers to here: the park future's refcount is non-atomic and
    // belongs to this loop, and the loop's live-waker count is dropped HERE,
    // after the release has been consumed, so the loop never sees zero live
    // wakers while a release addressed to it is in flight (rule D7). The
    // token itself is freed by whoever drops the last reference, which may be
    // this drain or may be the releaser — see __yo_waker_token_unref.
    __yo_waker_consume_release(t, loop);
    // Off the inbox: a later post may queue it again and will take its own
    // reference. Clearing this BEFORE dropping the inbox reference is safe now
    // in a way it was not before the refcount — a racing post can re-queue the
    // token, but it cannot be looking at freed memory, because it holds the
    // handle reference while it does so.
    atomic_store(&t->queued, 0);
    // A release whose post lost the 'queued' CAS to this very entry (it set
    // release_pending, saw queued == 1, and only notified) is visible now:
    // it set the flag before its CAS read 1, and that read precedes the store
    // above. Consuming it only on the first check leaked the park future and,
    // with the count dropped here, would hang the loop
    // (issues/fixed/a-foreign-waker-release-racing-the-owners-drain-leaks-the-park-future.md).
    __yo_waker_consume_release(t, loop);
    __yo_waker_token_unref(t);
    t = next;
  }
}

// Make the parked task runnable. Idempotent: a second wake, or a wake of a
// future that reached a terminal state some other way, is a no-op — which is
// what lets a waiter list wake everyone without tracking who already ran.
static void __yo_waker_wake(void* p) {
  if (!p) {
    return;
  }
  __yo_waker_token_t* t = (__yo_waker_token_t*)p;
  if (t->owner != __yo_loop_self()) {
    __yo_waker_post(t);
    return;
  }
  __yo_waker_fire_local(t);
}

// Non-blocking read: has this park future been woken? A CANCELLED park
// (its task was aborted) was not: a waiter list that just woke it asks this
// to learn whether the wake reached a live task, and passes it on if not.
static bool __yo_waker_is_woken(void* p) {
  if (!p) {
    return true;
  }
  __yo_waker_token_t* t = (__yo_waker_token_t*)p;
  if (t->park) {
    return atomic_load(&t->pstate) == -1;
  }
  __yo_io_future_t* f = t->future;
  return !f || atomic_load(&f->state) == -1;
}

// Drop a waker handle; the last handle on a token releases the token.
static void __yo_waker_release(void* p) {
  if (!p) {
    return;
  }
  __yo_waker_token_t* t = (__yo_waker_token_t*)p;
  // Another handle still shares the token (__yo_waker_clone): drop only this
  // handle's reference. The last handle does the release below.
  if (atomic_fetch_sub(&t->handles, 1) != 1) {
    __yo_waker_token_unref(t);
    return;
  }
  __yo_loop_t* owner = t->owner;
  if (owner != __yo_loop_self()) {
    // The park future's refcount belongs to the owner loop, so that drop is
    // deferred to its drain — and so is the owner's live-waker decrement: done
    // here, before the post, it let a loop on a spawned thread see zero live
    // wakers, exit and die while this post was still on its way into it
    // (issues/fixed/a-foreign-waker-release-can-post-into-a-loop-whose-thread-has-exited.md).
    // Post so the owner actually looks at the token, then drop the HANDLE
    // reference: this thread must not touch the token again after that, and
    // does not.
    //
    // The visit is registered BEFORE release_pending is published. Until
    // then this waker is still counted live on the owner, so the owner is
    // provably alive; once the flag is set, a drain already working on this
    // token (a wake the same thread posted earlier) may consume the release
    // at its second check, see zero live wakers and exit. Registering the
    // visit inside __yo_waker_post, after the store, wrote into the exited
    // thread's freed _Thread_local loop
    // (issues/fixed/a-foreign-waker-release-registers-its-visit-after-publishing-the-release.md).
    atomic_fetch_add(&owner->visitors, 1);
    atomic_store(&t->release_pending, 1);
    __yo_waker_post(t);
    atomic_fetch_sub(&owner->visitors, 1);
    __yo_waker_token_unref(t);
    return;
  }
  // Local release. The future's refcount is ours to drop; what decides the
  // token's lifetime is only whether the inbox still holds a reference.
  //
  // BUT a wake may already be ON the inbox: a worker thread posted it (CAS on
  // 'queued', link under the owner's lock) and this loop has not drained yet.
  // Nulling 'future' here made the drain skip that wake ('if (t->future)')
  // and the parked task never resumed — the macOS test-leg hang
  // (issues/fixed/a-foreign-wake-queued-before-the-owner-drops-its-waker-is-lost.md):
  // spawn_blocking's worker finishes and wakes BEFORE the spawning frame drops
  // its own copy of the waker whenever the loop thread is descheduled right
  // after pthread_create, which a loaded 3-core runner does about one time in
  // four and an idle machine almost never. So: if the token is queued, defer
  // the future drop to the drain exactly as the foreign path does. The check
  // is taken under the owner's lock because the post links under that same
  // lock right after its CAS — a token whose CAS won but is not linked yet
  // still reads as queued here, and the drain that consumes it will see
  // 'release_pending'.
  __yo_mutex_lock(&owner->lock);
  bool on_inbox = atomic_load(&t->queued) != 0;
  if (on_inbox) {
    atomic_store(&t->release_pending, 1);
  }
  __yo_mutex_unlock(&owner->lock);
  if (on_inbox) {
    // The drain consumes the release, live-waker count included.
    __yo_waker_token_unref(t);
    return;
  }
  if (t->future) {
    __yo_decr_rc((void*)t->future);
    t->future = NULL;
  }
  atomic_fetch_sub(&owner->live_wakers, 1);
  __yo_waker_token_unref(t);
}

// ============================================================================
// Deferred yields — a fairness yield with no timer under it
// ============================================================================
// A yield must give the loop a turn, which means the yielding task has to
// resume AFTER an I/O poll, not before it. An immediately-completed future
// cannot do that: the await point sees state == -1 and takes its inline
// fast-path, so the task never leaves the C stack. A 1 ms timer does it by
// accident, at the cost of a millisecond.
//
// So a yield future is created PENDING and parked on this list. The list is
// completed at the top of each ready-task drain, AFTER the drain's budget has
// been measured — which puts the resumed continuation beyond the budget, so it
// runs in the next step, after exactly one __yo_io_poll(). That is the
// property the 1 ms sleep was standing in for, and losing it is what made an
// earlier timer-free yield spin a poll-until-finished loop without ever
// polling I/O (issues/fixed/build-smoke-hangs-registry-perturbation.md).
// Start a yield in `f`: pending now, completed by the next drain. The
// IoVTable entry of the in-place shape (`yield(ctx, op)`,
// plans/backlog/ALLOCATION_FREE_ASYNC.md AFA-8) starts it in the caller's
// operation; the cell shape (`yield(ctx) -> IoFuture`) in a cell of its own.
// No cancel path: an aborted task's yield is completed by the next drain, and
// the task lingers until then (an in-place yield holds its task's block).
static void __yo_async_yield_op(__yo_io_future_t* f) {
  __yo_io_op_init(f);
  f->backend_link = (void*)__yo_yield_pending;
  __yo_yield_pending = (__yo_io_future_t*)__yo_incr_rc((void*)f);
  // The pending list is per-thread state the thread-exit hook releases.
  __yo_async_arm_thread_exit();
}
static __yo_io_future_t* __yo_async_yield_start(void) {
  __yo_io_future_t* f = __yo_io_cell_new();
  __yo_async_yield_op(f);
  return f;
}

// Complete every parked yield, IN THE ORDER THEY YIELDED. Takes the whole list
// first, so a yield created by a continuation this call resumes lands on the
// NEXT list rather than looping here forever.
//
// The pending list is built by head insertion in __yo_async_yield_op, so it
// arrives in REVERSE yield order and has to be reversed before waking. A yield
// is a FAIRNESS primitive: waking LIFO resumes the most recent yielder first,
// which starves the earliest one and reverses the round-robin that two tasks
// alternating on a yield are entitled to. tests/async-await.test.yo's "basic
// spawn of two futures" is the oracle — it pins
// task1 state0, task2 state0, task1 state1, task2 state1 — and it read
// counter == 11 where it expected 12 the moment std's yield stopped being
// a 1 ms timer, because the timer had been supplying the ordering that this
// list was not.
static void __yo_async_drain_yields(void) {
  __yo_io_future_t* n = __yo_yield_pending;
  __yo_yield_pending = NULL;
  __yo_io_future_t* fifo = NULL;
  while (n) {
    __yo_io_future_t* next = (__yo_io_future_t*)n->backend_link;
    n->backend_link = (void*)fifo;
    fifo = n;
    n = next;
  }
  n = fifo;
  while (n) {
    __yo_io_future_t* next = (__yo_io_future_t*)n->backend_link;
    n->backend_link = NULL;
    // The FUTURE-level completion, not __yo_waker_wake: that one takes a
    // waker TOKEN now (it has to know which loop owns the park), and a yield
    // has no token — it is its own loop's business by construction.
    __yo_waker_wake_local(n);
    __yo_decr_rc((void*)n);
    n = next;
  }
}

// Is a yield waiting to be completed? A yielding task is runnable work the
// I/O backend cannot see, exactly like a parked task.
static bool __yo_async_has_pending_yield(void) {
  return __yo_yield_pending != NULL;
}

// Could anything still make progress? The I/O backend cannot see a parked
// task, so a live waker counts as pending work — otherwise the loops below
// decide there is nothing left to wait for and return with the parked task's
// future unresolved.
static bool __yo_async_has_pending_work(void) {
  return __yo_has_pending_io() || __yo_async_live_wakers() > 0
    || __yo_async_has_pending_yield() || __yo_async_has_xwake()
    || __yo_async_has_blocking_inflight();
}

// Nothing runnable, no I/O outstanding, and yet a waker is alive: in a
// single-threaded loop nothing can ever fire it, so this is a genuine
// deadlock. Report it and let the caller stop, instead of exiting silently
// with the future unresolved or spinning at 100% CPU. A lost wake is
// otherwise invisible — it shows up as a hang, and on one platform only.
static void __yo_async_report_wake_deadlock(void) {
  // A blocking call running on another thread WILL wake this loop, so the
  // premise of the report ("nothing can fire it") does not hold while one is
  // outstanding.
  if (__yo_async_has_blocking_inflight() || __yo_async_has_xwake()
      || __yo_async_foreign_wake_possible()) {
    return;
  }
  fprintf(stderr,
    "panic: every async task is parked on a waker that nothing can fire "
    "(%zu waker token(s) alive, no runnable task, no pending I/O). A wake was "
    "lost, or two tasks are each waiting for the other.\n",
    __yo_async_live_wakers());
  fflush(stderr);
}

// ============================================================================
// I/O cancellation — release what a suspended task is waiting on
// ============================================================================
// abort() marks a task Aborted, but the operation it is suspended IN stays
// registered with the backend: the timer keeps counting down, and everything
// it holds (the operation's future, the task's state machine, its captures)
// is retained until that operation completes on its own. For a timeout that
// the task wins, that is the whole remaining deadline
// (issues/fixed/timeout-deadline-timer-future-leak.md).
//
// This is the prompt path: deregister the operation so no completion is ever
// delivered, and hand the caller ownership of both the future and the task.
// It returns true ONLY when the backend confirms the registration is gone —
// the kernel will never again read or write the memory the operation was
// given — AND this call took the continuation, i.e. nothing can resume the
// task any more. Every other case returns false with the continuation in
// place, and the resume function's aborted-entry guard is the release: the
// operation completes and releases the task then. A backend whose
// cancellation is itself asynchronous (io_uring's ASYNC_CANCEL, IOCP's
// CancelIoEx) requests it and returns false: the operation owns the buffers
// it was given until its completion arrives, and the buffers live in the
// task's block or a block that awaits it, so those blocks linger until then
// (issues/fixed/2026-11-25-an-aborted-tasks-frame-is-released-while-io-uring-can-still-write-into-it.md).
static void __yo_waiters_dispatch(void* p);
static bool __yo_async_io_cancel(void* p) {
  if (!p) {
    return false;
  }
  __yo_io_future_t* f = (__yo_io_future_t*)p;
  if (atomic_load(&f->state) != 0) {
    return false;  // already terminal: the completion path owns the wake
  }
  if (!f->cancel_fn) {
    return false;  // this operation has no cancel path
  }
  void (*cont)(void*) = atomic_exchange(&f->continuation_fn, NULL);
  if (!cont) {
    return false;  // nobody is suspended on it
  }
  if (cont == __yo_waiters_dispatch) {
    // Several tasks wait on this operation: one of them being cancelled is
    // no reason to take it away from the others.
    atomic_store(&f->continuation_fn, cont);
    return false;
  }
  if (!f->cancel_fn(f)) {
    atomic_store(&f->continuation_fn, cont);  // backend refused — put it back
    return false;
  }
  atomic_store(&f->continuation_sm, NULL);
  atomic_store(&f->state, -2);
  return true;
}

// JoinHandle introspection/cancellation — every future starts with the
// __yo_future_header_t prefix (types/generation.yo), which is all a handle or
// an abort ever reads.

// ---------------------------------------------------------------------------
// Waiters. A future has ONE inline waiter slot (continuation_fn/sm), which is
// the common case. A second waiter turns the slot into a list: the slot then
// holds __yo_waiters_dispatch and the list, so whoever completes, aborts or
// wakes the future fires the slot exactly as before and the dispatcher wakes
// every waiter, in the order they registered. The inline-only slot let a
// second awaiter evict the first, which then never resumed
// (issues/fixed/two-tasks-awaiting-one-pending-future-lose-the-first-waiter.md).
// ---------------------------------------------------------------------------
typedef struct __yo_waiter_t {
  void (*fn)(void*);
  void* sm;
  struct __yo_waiter_t* next;
} __yo_waiter_t;
typedef struct {
  __yo_waiter_t* head;
  __yo_waiter_t* tail;
} __yo_waiter_list_t;

static void __yo_waiters_dispatch(void* p) {
  __yo_waiter_list_t* l = (__yo_waiter_list_t*)p;
  __yo_waiter_t* w = l->head;
  __yo_free(l);
  while (w) {
    __yo_waiter_t* next = w->next;
    __yo_async_spawn_task(w->fn, w->sm);
    __yo_free(w);
    w = next;
  }
}

static void __yo_waiter_list_push(__yo_waiter_list_t* l, void (*fn)(void*), void* sm) {
  __yo_waiter_t* w = (__yo_waiter_t*)__yo_malloc(sizeof(__yo_waiter_t));
  w->fn = fn;
  w->sm = sm;
  w->next = NULL;
  if (l->tail) {
    l->tail->next = w;
  } else {
    l->head = w;
  }
  l->tail = w;
}

// Register (fn, sm) to be resumed when the future completes or aborts.
static void __yo_future_add_waiter(void* fut, void (*fn)(void*), void* sm) {
  __yo_future_header_t* f = (__yo_future_header_t*)fut;
  if (f->continuation_fn == NULL) {
    f->continuation_fn = fn;
    f->continuation_sm = sm;
    return;
  }
  __yo_waiter_list_t* l;
  if (f->continuation_fn == __yo_waiters_dispatch) {
    l = (__yo_waiter_list_t*)f->continuation_sm;
  } else {
    l = (__yo_waiter_list_t*)__yo_malloc(sizeof(__yo_waiter_list_t));
    l->head = NULL;
    l->tail = NULL;
    __yo_waiter_list_push(l, f->continuation_fn, f->continuation_sm);
    f->continuation_fn = __yo_waiters_dispatch;
    f->continuation_sm = (void*)l;
  }
  __yo_waiter_list_push(l, fn, sm);
}

// Take (fn, sm) back out of the future's waiters, before it fires. False when
// it is not registered (any more): the future has fired it, or never had it.
static bool __yo_future_remove_waiter(void* fut, void (*fn)(void*), void* sm) {
  __yo_future_header_t* f = (__yo_future_header_t*)fut;
  if (f->continuation_fn == fn && f->continuation_sm == sm) {
    f->continuation_fn = NULL;
    f->continuation_sm = NULL;
    return true;
  }
  if (f->continuation_fn != __yo_waiters_dispatch) {
    return false;
  }
  __yo_waiter_list_t* l = (__yo_waiter_list_t*)f->continuation_sm;
  __yo_waiter_t* prev = NULL;
  for (__yo_waiter_t* w = l->head; w; prev = w, w = w->next) {
    if (w->fn == fn && w->sm == sm) {
      if (prev) {
        prev->next = w->next;
      } else {
        l->head = w->next;
      }
      if (l->tail == w) {
        l->tail = prev;
      }
      __yo_free(w);
      return true;
    }
  }
  return false;
}

// Take the waiter slot and schedule it: every awaiter of this future runs.
static void __yo_future_wake_waiters(void* fut) {
  __yo_future_header_t* f = (__yo_future_header_t*)fut;
  void (*fn)(void*) = f->continuation_fn;
  void* sm = f->continuation_sm;
  f->continuation_fn = NULL;
  f->continuation_sm = NULL;
  if (fn) {
    __yo_async_wake(fn, sm);
  }
}

// Non-blocking FutureState read, io.state's mapping: positive step indices
// read as Running (1), and so does a raw I/O future's pending 0 — it was
// submitted when it was created, so it is never Cold (0 Cold, -1 Completed,
// -2 Aborted).
static int32_t __yo_join_handle_state_raw(void* fut) {
  __yo_future_header_t* h = (__yo_future_header_t*)fut;
  int s = h->state;
  // -4 (Aborting: an operation it was suspended in is still in flight, see
  // __yo_future_abort) reads as Aborted: the abort is decided, only the
  // release waits.
  if (s == -4) s = -2;
  // -3: completed, and its result was moved out by an await (§3.13 A1).
  if (s == -3) return -1;
  return (s > 0 || (s == 0 && h->vt == NULL)) ? 1 : s;
}

// Abort a future: mark a non-terminal one Aborted, then let its hook cancel
// what it is suspended on (recursively — structured cancellation) and wake
// its waiters, who observe -2. Without the wake, a task awaiting an aborted
// task hung forever
// (issues/fixed/aborting-a-task-never-wakes-its-awaiter.md). The hook may
// drop the future's last suspension reference, so nothing touches f after
// it. Terminal futures (Completed/Aborted/Aborting) are left untouched.
//
// Returns true when the future RETIRED at once: no operation it (or a future
// it awaits) started can touch its memory any more. False means an operation
// is still in flight — the backend could not take it back synchronously — and
// the future lingers: a state machine reads -4 (Aborting) until that
// operation's completion resumes it, and its aborted-entry guard then marks
// it -2, wakes its waiters and releases it. A state machine awaiting a
// lingering future lingers with it, because the buffer the operation writes
// into may be one of its locals lent down the await chain
// (issues/fixed/2026-11-25-an-aborted-tasks-frame-is-released-while-io-uring-can-still-write-into-it.md).
//
// A future that is already Aborting (-4) has not retired: aborting it again
// answers false, so whoever aborts it waits for it like the first aborter
// (VERDICTS-83 §3 part 3). Completed and Aborted futures have retired.
static bool __yo_future_abort_now(void* fut) {
  __yo_future_header_t* f = (__yo_future_header_t*)fut;
  int prev = f->state;
  if (prev < 0) {
    return prev != -4;
  }
  if (!f->vt) {
    // A raw I/O future (an IoFuture spawned or held directly): no state
    // machine, so no hook. Take the operation back where the backend can —
    // the waiters are detached first so the cancel's completion wakes nobody
    // with a Completed state — then mark it Aborted and wake them. An
    // operation the backend cannot take back synchronously (no cancel path,
    // or an asynchronous one) keeps its waiters: its completion wakes them,
    // and it leaves the Aborted state alone (every backend's completion skips
    // -2), so a handle never reads an aborted task as Completed again
    // (issues/fixed/abort-of-a-directly-spawned-raw-io-future-is-undone-by-its-completion.md).
    __yo_io_future_t* io = (__yo_io_future_t*)fut;
    void (*cont)(void*) = atomic_exchange(&io->continuation_fn, NULL);
    void* csm = atomic_exchange(&io->continuation_sm, NULL);
    bool retired = io->cancel_fn && io->cancel_fn(io);
    atomic_store(&io->state, -2);
    if (!retired) {
      atomic_store(&io->continuation_sm, csm);
      atomic_store(&io->continuation_fn, cont);
      return false;
    }
    if (cont) {
      __yo_async_wake(cont, csm);
    }
    return true;
  }
  f->state = -2;
  if (f->vt->cancel_pending) {
    return f->vt->cancel_pending(fut, prev);
  }
  __yo_future_wake_waiters(fut);
  return true;
}

// ---------------------------------------------------------------------------
// The abort walk (VERDICTS-83 §3). Once an aborted task's await slot has
// retired, the task drops its live locals, newest first, and only then wakes
// its waiters. A combinator's scoped operands (`_Scoped`, std/async) and a
// pending operation held in a local are reachable only through the frame, so
// the abort is not observed until the frame's drops have aborted them. A drop
// that aborts a future which does not retire at once (__yo_future_abort
// answers false) stops the walk there: the task stays Aborting (-4) and
// continues the walk when that future has retired, so a local declared before
// a lingering child is not dropped while the child can still use it
// (issues/fixed/2026-11-25-aborting-a-task-that-awaits-timeout-or-select-returns-its-join-while-the-operands-read-is-in-flight.md,
// issues/fixed/2026-11-25-an-aborted-tasks-locals-are-dropped-when-its-last-handle-is-released.md).
//
// The walk is `<block>_state_dispose_locals`: it drops one local at a time,
// records how many it has dropped in the task's `__yo_walk`, and returns
// false right after a drop that lingered. While it runs, __yo_abort_walk_on
// is set and every __yo_future_abort that answers false adds the walk's GATE
// as a waiter of the future it could not retire. The gate counts what the
// walk waits for; the last count resumes the task, whose aborted-entry guard
// continues the walk.
// ---------------------------------------------------------------------------
// The gate's first field is a future header in state -2, so the thread-exit
// drain, which aborts and then resumes every queued node, treats it like any
// other: aborting it is a no-op and resuming it fires it.
typedef struct __yo_abort_gate_t {
  __yo_future_header_t h;
  int pending;            // futures the walk waits for, plus a resume the task is owed
  void* sm;               // the walking task
  void (*resume)(void*);  // its resume function: the aborted-entry guard continues the walk
  void** slot;            // the task's __yo_walk_gate, cleared when the gate fires
} __yo_abort_gate_t;
static _Thread_local bool __yo_abort_walk_on = false;
static _Thread_local __yo_abort_gate_t* __yo_abort_walk_gate = NULL;

// One count of the gate is done: a future the walk waits for retired, or the
// resume the task was owed arrived. The last count resumes the task.
static void __yo_abort_gate_fire(void* p) {
  __yo_abort_gate_t* g = (__yo_abort_gate_t*)p;
  if (--g->pending > 0) {
    return;
  }
  void* sm = g->sm;
  void (*resume)(void*) = g->resume;
  *g->slot = NULL;
  __yo_free(g);
  resume(sm);
}

// Did a drop of the running walk abort a future that has not retired?
static bool __yo_abort_walk_lingers(void) {
  return __yo_abort_walk_gate != NULL;
}

// Abort a future. Inside a walk, a future that does not retire at once is
// added to the walk's gate: the walk waits for it.
static bool __yo_future_abort(void* fut) {
  bool on = __yo_abort_walk_on;
  __yo_abort_gate_t* g = __yo_abort_walk_gate;
  // The abort's own hook runs its own walk, with its own gate.
  __yo_abort_walk_on = false;
  __yo_abort_walk_gate = NULL;
  bool retired = __yo_future_abort_now(fut);
  __yo_abort_walk_on = on;
  __yo_abort_walk_gate = g;
  if (!retired && on) {
    if (!__yo_abort_walk_gate) {
      __yo_abort_gate_t* ng = (__yo_abort_gate_t*)__yo_malloc(sizeof(__yo_abort_gate_t));
      memset(ng, 0, sizeof(__yo_abort_gate_t));
      ng->h.state = -2;
      __yo_abort_walk_gate = ng;
    }
    __yo_abort_walk_gate->pending++;
    __yo_future_add_waiter(fut, __yo_abort_gate_fire, (void*)__yo_abort_walk_gate);
  }
  return retired;
}

// A pending operation held in a local is in flight like the one in the await
// slot: the walk aborts it before the local's reference is released, and
// waits for it when the backend cannot take it back (VERDICTS-83 §3 part 5).
// Outside a walk the local's reference is only released.
static void __yo_abort_walk_io_local(void* fut) {
  if (__yo_abort_walk_on && atomic_load(&((__yo_io_future_t*)fut)->state) == 0) {
    (void)__yo_future_abort(fut);
  }
}

// Run, or continue, the abort walk of the task `task`, whose root frame is
// `frame` (plans/backlog/ALLOCATION_FREE_ASYNC.md §3: the walk drops the
// frame's locals and those of every child frame embedded in it). True when
// every live local has been dropped. False when a drop lingered: the task is
// Aborting (-4), and its gate, stored in `*gate_slot`, resumes it once what
// that drop aborted has retired. `owed` is 1 when a resume of the task is
// already on its way (the hook retired it, and the future it awaited, or the
// queue, resumes it to release it): the gate counts that resume too, so the
// task continues the walk only after both, in either order.
static bool __yo_sm_abort_walk(void* frame, bool (*walk)(void*), void* task, void (*resume)(void*), void** gate_slot, int owed) {
  bool on = __yo_abort_walk_on;
  __yo_abort_gate_t* outer = __yo_abort_walk_gate;
  __yo_abort_walk_on = true;
  __yo_abort_walk_gate = NULL;
  bool done = walk(frame);
  __yo_abort_gate_t* g = __yo_abort_walk_gate;
  __yo_abort_walk_on = on;
  __yo_abort_walk_gate = outer;
  if (done) {
    return true;
  }
  g->sm = task;
  g->resume = resume;
  g->slot = gate_slot;
  g->pending += owed;
  *gate_slot = (void*)g;
  ((__yo_future_header_t*)task)->state = -4;
  return false;
}

// The locals of a task released by its last reference while it was Aborted
// (`<block>_state_dispose`): whatever the walk has not dropped is dropped
// here, outside any walk, so a drop that aborts something waits for
// nothing and every local is dropped, also when the release happens inside
// another task's walk. `sm` is the frame the walk drops.
static void __yo_sm_drop_locals(void* sm, bool (*walk)(void*)) {
  bool on = __yo_abort_walk_on;
  __yo_abort_gate_t* outer = __yo_abort_walk_gate;
  __yo_abort_walk_on = false;
  __yo_abort_walk_gate = NULL;
  (void)walk(sm);
  __yo_abort_walk_on = on;
  __yo_abort_walk_gate = outer;
}

// The end of a task cell a sync-context await built in its own C frame
// (plans/backlog/ALLOCATION_FREE_ASYNC.md §3, AFA-3): `run_until` returned,
// so the task is terminal and its own reference is gone; the awaiter's is the
// last. Its dispose runs here instead of the pool's, and the stack bytes the
// frames poisoned are handed back to the C frame.
static void __yo_sm_stack_release(void* sm, void (*dispose)(void*), size_t size) {
  __yo_ref_header_t* h = (__yo_ref_header_t*)sm;
  if ((h->ref_count & __YO_RC_COUNT) != 1 || h->borrow_count) {
    fflush(stdout); fprintf(stderr,
      "panic: a task that an io.await outside io.async ran in place is still "
      "referenced after the await (an Io whose run_until returned before the "
      "task ended, or kept a reference to it)\n");
    fflush(stderr);
    __yo_abort();
  }
  dispose(sm);
  __YO_FRAME_UNPOISON(sm, size);
}

// A scoped child's task block embedded in its parent's frame
// (plans/backlog/ALLOCATION_FREE_ASYNC.md §2, AFA-6). `io.spawn_scoped`
// places the child's cell in a field of the frame that starts it, laid out
// as an explicit allocator places a cell (__yo_rc_alloc_in): the extent and
// the owner prefix in front, the header's tag bit set. Its last release,
// whoever drops it, runs its dispose and hands the bytes to this owner, whose
// free gives nothing back (the bytes are the frame's): it marks the slot
// empty (a zero count) and poisons it under ASan.
static inline void __yo_scoped_slot_empty(void* obj, size_t span, size_t size) {
  ((__yo_ref_header_t*)obj)->ref_count = 0;
  __YO_FRAME_POISON((char*)obj - span, span + size);
}
static void __yo_scoped_slot_free(void* ctx, void* raw, size_t size, size_t align) {
  (void)ctx;
  // `align` is the block's (__yo_rc_cell_block_align), which gives the span.
  size_t span = align > __YO_RC_CELL_PREFIX_SIZE ? align : __YO_RC_CELL_PREFIX_SIZE;
  __yo_scoped_slot_empty((char*)raw + span, span, size - span);
}
static const __yo_alloc_vtable_t __yo_scoped_slot_vtable = { NULL, NULL, __yo_scoped_slot_free };

// Place a scoped child's cell of `size` bytes and alignment `align` in the
// frame field `slot` (__YO_SCOPED_SLOT_SPAN(align) + size bytes, aligned for
// the cell) and answer the cell's address. The caller builds the cell there
// and sets its tag bit.
static inline void* __yo_scoped_slot_place(void* slot, size_t size, size_t align) {
  size_t span = __YO_SCOPED_SLOT_SPAN(align);
  __YO_FRAME_UNPOISON(slot, span + size);
  char* obj = (char*)slot + span;
  __yo_alloc_extent_t* ext = (__yo_alloc_extent_t*)(obj - __YO_RC_CELL_PREFIX_SIZE);
  ext->size = size;
  ext->align = align;
  __yo_alloc_prefix_t* pre = (__yo_alloc_prefix_t*)(obj - __YO_ALLOC_PREFIX_SIZE);
  pre->ctx = NULL;
  pre->vtable = (const void*)&__yo_scoped_slot_vtable;
  return obj;
}

// An operation started in place (plans/backlog/ALLOCATION_FREE_ASYNC.md
// AFA-8): the in-place IoVTable entries (`yield`, `park`, `sleep`) and the
// join wait start their operation in a field of the frame that awaits it,
// `__yo_op` (one per frame: a frame awaits one operation at a time), laid
// out like a scoped child's block (the extent and an owner prefix in front, the
// header's tag bit). The owner's ctx is the task the frame runs in, and the
// operation holds one reference to it from its placement to its last release.
// That is the lingering rule: an aborted task's block is released when its
// last in-flight operation retires, because the backend's reference to a
// pending operation keeps the operation, and so the block, alive.
static void __yo_io_op_slot_free(void* ctx, void* raw, size_t size, size_t align) {
  size_t span = align > __YO_RC_CELL_PREFIX_SIZE ? align : __YO_RC_CELL_PREFIX_SIZE;
  __yo_scoped_slot_empty((char*)raw + span, span, size - span);
  __yo_decr_rc(ctx);
}
static const __yo_alloc_vtable_t __yo_io_op_slot_vtable = { NULL, NULL, __yo_io_op_slot_free };

// Place an operation in the frame field `slot` of a frame running in
// `task`, with one reference: the awaiter's. A frame's initializer zeroes the
// slot, so a frame starts with it empty (a zero count). Placing it into a slot whose
// last operation is still referenced is a compiler bug.
static __yo_io_future_t* __yo_io_op_place(unsigned char* slot, void* task) {
  size_t span = __YO_SCOPED_SLOT_SPAN(_Alignof(__yo_io_future_t));
  __YO_FRAME_UNPOISON(slot, span + sizeof(__yo_io_future_t));
  __yo_io_future_t* f = (__yo_io_future_t*)(slot + span);
  if (f->header.ref_count & __YO_RC_COUNT) {
    fflush(stdout); fprintf(stderr,
      "panic: an operation is started in a frame whose previous operation is "
      "still referenced\n");
    fflush(stderr);
    __yo_abort();
  }
  __yo_alloc_extent_t* ext = (__yo_alloc_extent_t*)((char*)f - __YO_RC_CELL_PREFIX_SIZE);
  ext->size = sizeof(__yo_io_future_t);
  ext->align = _Alignof(__yo_io_future_t);
  __yo_alloc_prefix_t* pre = (__yo_alloc_prefix_t*)((char*)f - __YO_ALLOC_PREFIX_SIZE);
  pre->ctx = __yo_incr_rc(task);
  pre->vtable = (const void*)&__yo_io_op_slot_vtable;
  memset(f, 0, sizeof(__yo_io_future_t));
  f->header.ref_count = 1u | __YO_RC_TAG;
  __yo_io_op_init(f);
  __YO_ASYNC_STAT(__YO_AS_OPS_IN_PLACE);
  return f;
}
// A frame with an operation slot is released: its last operation has been
// released, because it held the task the frame runs in.
static inline void __yo_io_op_slot_release(unsigned char* slot) {
  size_t span = __YO_SCOPED_SLOT_SPAN(_Alignof(__yo_io_future_t));
  __YO_FRAME_UNPOISON(slot, span + sizeof(__yo_io_future_t));
  if (((__yo_ref_header_t*)(slot + span))->ref_count & __YO_RC_COUNT) {
    fflush(stdout); fprintf(stderr,
      "panic: an operation is still referenced when the frame it was started "
      "in is released\n");
    fflush(stderr);
    __yo_abort();
  }
}
// `__yo_io_op_new()` outside an `io.async` body: no frame to start the
// operation in, so it is a cell of its own (the cell shape's allocation).
static __yo_io_future_t* __yo_io_op_new(void) {
  return __yo_io_cell_new();
}
// The operation as the `IoFuture` an `io.await` consumes, with the
// awaiter's reference its placement took.
static inline __yo_io_future_t* __yo_io_op_future(__yo_io_future_t* op) {
  return op;
}
// A Yo-written `Io` that knows an operation's answer at once completes it
// inline, from the entry that started it, instead of returning
// `IoFuture.completed(result)`: the await reads -1 and takes the fast path.
static inline void __yo_io_op_complete(__yo_io_future_t* op, int32_t result) {
  op->result = result;
  atomic_store(&op->state, -1);
}

// Whether the task `fut` is a scoped child embedded in its parent's frame.
static inline bool __yo_task_in_frame_slot(void* fut) {
  return (((__yo_ref_header_t*)fut)->ref_count & __YO_RC_TAG)
      && ((const __yo_alloc_prefix_t*)((char*)fut - __YO_ALLOC_PREFIX_SIZE))->vtable == (const void*)&__yo_scoped_slot_vtable;
}

// A frame with a scoped child's slot is released: the child was joined, or
// the abort walk dropped its handle and waited until it was released, so the
// slot is empty. The bytes go back unpoisoned, like the await slot's union.
static inline void __yo_scoped_slot_release(void* slot, size_t size, size_t align) {
  size_t span = __YO_SCOPED_SLOT_SPAN(align);
  __YO_FRAME_UNPOISON(slot, span + size);
  if (((__yo_ref_header_t*)((char*)slot + span))->ref_count & __YO_RC_COUNT) {
    fflush(stdout); fprintf(stderr,
      "panic: a scoped child task is still referenced when the frame it is "
      "embedded in is released\n");
    fflush(stderr);
    __yo_abort();
  }
}

// The consumed ScopedJoinHandle's reference, at the end of its join. An
// embedded child has been released by everything else by then (an aborted
// one retires only once released, see the abort hook), so the handle holds
// its last reference: the child's dispose runs here and its slot is empty.
static void __yo_scoped_join_release(void* fut) {
  if (!__yo_task_in_frame_slot(fut)) {
    __yo_decr_rc(fut);
    return;
  }
  if ((((__yo_ref_header_t*)fut)->ref_count & __YO_RC_COUNT) != 1) {
    fflush(stdout); fprintf(stderr,
      "panic: a scoped child task is still referenced after its join (an Io "
      "whose spawn deferred the task, or kept a reference to it)\n");
    fflush(stderr);
    __yo_abort();
  }
  (void)__yo_dispose_dispatch(fut);  // keeps no tagged block
  const __yo_alloc_extent_t* ext = (const __yo_alloc_extent_t*)((char*)fut - __YO_RC_CELL_PREFIX_SIZE);
  __yo_scoped_slot_empty(fut, __yo_rc_cell_prefix_span(ext->align), ext->size);
}

// Cancel a spawned task (JoinHandle.abort).
static void __yo_join_handle_abort_raw(void* fut) {
  (void)__yo_future_abort(fut);
}

// The last copy of a JoinHandle was dropped: release the reference the handle
// owns (taken at io.spawn). A running task keeps its own reference and frees
// itself when it finishes — the detach.
static void __yo_join_handle_release_raw(void* fut) {
  if (fut) {
    __yo_decr_rc(fut);
  }
}

// ============================================================================
// Thread-exit task release
// ============================================================================
// A task still pending or queued when its thread's program body returned is
// unreachable: nothing will ever drive this loop again, yet the task, the
// future its await slot owns and everything it captured stayed allocated
// (issues/fixed/tasks-still-pending-or-queued-at-thread-exit-are-never-released.md).
// Backend teardown aborts the tasks parked on pending operations (below); this
// half releases what the ready queue still holds.

// Abort the tasks still parked on a pending future, and leave the future
// terminal with its waiters taken. Backend teardown only: the operation is
// about to be stranded — its completion will never be delivered — so every
// waiter is a task that can never resume. Aborting it (the ordinary abort
// path) cancels what it is suspended on while the backend's cancel hooks are
// still live and releases the task's own reference without running another
// line of its body: the aborted-entry guard returns at once. A waiter parked
// through a NAMED future has no await slot, so its abort left it registered
// on this future and never enqueued — fail the operation and wake the slot,
// which enqueues the already-aborted task for the ready-queue drain in
// __yo_async_thread_exit_release.
static void __yo_io_teardown_abort_waiters(__yo_io_future_t* f) {
  if (atomic_load(&f->state) != 0) {
    return;  // terminal: its completion path owns the wake
  }
  // The abort below can drop every other reference (the backend registration
  // and the waiter task's await slot): hold one of our own across it.
  __yo_incr_rc((void*)f);
  void (*fn)(void*) = atomic_load(&f->continuation_fn);
  if (fn == __yo_waiters_dispatch) {
    __yo_waiter_list_t* l = (__yo_waiter_list_t*)atomic_load(&f->continuation_sm);
    for (__yo_waiter_t* w = l->head; w; w = w->next) {
      (void)__yo_future_abort(w->sm);
    }
  } else if (fn) {
    (void)__yo_future_abort(atomic_load(&f->continuation_sm));
  }
  if (atomic_load(&f->state) == 0) {
    atomic_store(&f->state, -2);
    __yo_future_wake_waiters((void*)f);
  }
  __yo_decr_rc((void*)f);
}

// The thread-exit release. The backend goes first: its teardown aborts every
// task still parked on a pending operation and thereby ENQUEUES each one it
// could not release itself (a waiter parked through a named future). The
// ready queue is then drained the way the loop would have, except that each
// task is aborted first, so its resume runs only the aborted-entry guard —
// which releases the pending await's future and the task's own reference —
// and never the body: no user code runs after main returned. A waiter list
// node re-queues its waiters, each of which this same drain then aborts and
// releases. A node whose payload the abort could not mark Aborted (a
// completed task never sits on the queue, so this is belt and braces) is left
// unresumed rather than resumed blind. Idempotent, like the pool free it ends
// with: the full-GC runtime's thread cleanup calls the hook again on an empty
// runtime.
//
// Two kinds of pending work are not tasks, and both used to leak at exit
// (issues/fixed/2026-10-16-the-thread-exit-release-leaks-a-join-wait-and-a-waker-token-posted-after-the-last-tick.md):
//   * the cross-thread inbox. A loop driver quiesces it before its teardown;
//     a thread driven only by synchronous awaits (a test body, a plain
//     main(io)) ends here instead, and a waker release a worker posted after
//     the last tick held its token and the park future forever. Quiesce the
//     same way first: its wakes land on the ready queue the drain below empties.
//   * a join wait's waiter entry (__yo_join_wait_fire). Its payload is the
//     wait, not a task, and the wait may already be Completed by the other
//     task it watched, so the abort below cannot mark it Aborted; the entry
//     owns a reference to the wait that only running it drops.
static void __yo_join_wait_fire(void* p);
static void __yo_async_thread_exit_release(void) {
  __yo_async_loop_quiesce();
  __yo_io_cleanup();
  while (__yo_thread_async_queue.head) {
    __yo_continuation_t* cont = __yo_thread_async_queue.head;
    __yo_thread_async_queue.head = cont->next;
    if (!__yo_thread_async_queue.head) {
      __yo_thread_async_queue.tail = NULL;
    }
    __yo_thread_async_queue.count--;
    if (cont->resume_fn == __yo_waiters_dispatch) {
      // A waiter list: re-queue every waiter, each of which the next
      // iteration aborts and releases through its own guard.
      __yo_waiters_dispatch(cont->state_machine);
    } else {
      __yo_future_header_t* sm = (__yo_future_header_t*)cont->state_machine;
      (void)__yo_future_abort(cont->state_machine);
      if (sm->state == -2 || sm->state == -4 || cont->resume_fn == __yo_join_wait_fire) {
        cont->resume_fn(cont->state_machine);
      }
    }
    __yo_free(cont);
  }
  __yo_async_free_cont_pool();
}

// JoinHandle.join / the std/async combinators: a WAIT is a park future that
// completes when any task added to it reaches a terminal state (Completed or
// Aborted). A task that is already terminal completes the wait at once, so an
// await of it takes the inline fast path. Otherwise the wait is registered as
// one of the task's waiters, exactly like an awaiting task is, and fires when
// the task's completion or abort wakes them. The waiter entry holds a
// reference to the wait so a wait the joiner has already dropped or cancelled
// is still valid memory when the entry fires (the wake is then a no-op: a park
// completes only from state 0). This is what makes a JoinHandle awaitable from
// INSIDE a task without nesting the event loop
// (plans/archive/ASYNC_IO_API_AUDIT.md A1).
static void __yo_join_wait_fire(void* p) {
  __yo_io_future_t* w = (__yo_io_future_t*)p;
  __yo_waker_wake_local(w);
  __yo_decr_rc((void*)w);
}
static void __yo_join_wait_add(__yo_io_future_t* w, void* task) {
  if (!w || !task) {
    return;
  }
  __yo_future_header_t* t = (__yo_future_header_t*)task;
  // An Aborting task (-4) is not terminal yet: the wait fires when its
  // in-flight operation retires and the task is released.
  if (t->state < 0 && t->state != -4) {
    __yo_waker_wake_local(w);
    return;
  }
  // A wait on an Aborting task cannot be cancelled: its operation is still in
  // flight, so a joiner that is aborted while it waits lingers until the task
  // has retired instead of handing back what the task borrows
  // (VERDICTS-83 §3 part 4; `select` joining the loser it has just aborted).
  if (t->state == -4) {
    w->cancel_fn = NULL;
  }
  __yo_incr_rc((void*)w);
  __yo_future_add_waiter(task, __yo_join_wait_fire, (void*)w);
}

// A wait for ANY of several tasks (std/async's `race` and `any`): one
// operation registered as a waiter of each, which __yo_join_wait_add takes.
// A run-time number of registrations cannot be unlinked from a frame, so this
// wait is a cell of its own, a park no waker fires, and a stale entry fires it
// harmlessly after it was cancelled (plans/backlog/ALLOCATION_FREE_ASYNC.md
// AFA-8: the "where possible" limit).
static __yo_io_future_t* __yo_join_wait_new(void) {
  return __yo_async_park_start();
}

// An in-place join wait is taken back by unlinking it from the task it
// watches (backend_link), whose waiter entry held one reference to it. A wait
// whose entry has already fired is completing: its completion is queued.
static bool __yo_join_op_cancel(__yo_io_future_t* w) {
  void* task = w->backend_link;
  if (!task || !__yo_future_remove_waiter(task, __yo_join_wait_fire, (void*)w)) {
    return false;
  }
  w->backend_link = NULL;
  __yo_decr_rc((void*)w);
  return true;
}

// Start a join wait on `task` in the operation `w`, in place in the
// joining frame (plans/backlog/ALLOCATION_FREE_ASYNC.md AFA-8). The same wait
// as __yo_join_wait_add's, with no park cell: a terminal task completes it at
// once, and a running one fires it from its waiters. The waiter entry holds
// a reference to the wait, so the joining task's block lingers until the
// entry fires or is unlinked. A wait on an Aborting task cannot be
// unlinked: the joiner lingers until that task has retired (VERDICTS-83 §3
// part 4).
static void __yo_join_wait_op(__yo_io_future_t* w, void* task) {
  __yo_io_op_init(w);
  if (!task) {
    atomic_store(&w->state, -1);
    return;
  }
  __yo_future_header_t* t = (__yo_future_header_t*)task;
  if (t->state < 0 && t->state != -4) {
    atomic_store(&w->state, -1);
    return;
  }
  if (t->state != -4) {
    w->cancel_fn = __yo_join_op_cancel;
    w->backend_link = task;
  }
  __yo_incr_rc((void*)w);
  __yo_future_add_waiter(task, __yo_join_wait_fire, (void*)w);
}

// ============================================================================
// Async I/O Runtime (macOS - kqueue)
// ============================================================================

#include <sys/event.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/mman.h>
#include <sys/file.h>
#include <sys/uio.h>
#include <time.h>
#include <errno.h>

// Identifier of this loop's EVFILT_USER wakeup channel. Any value works as
// long as no real fd/ident collides with it under EVFILT_USER, which has its
// own ident namespace.
#define __YO_KQ_NOTIFY_IDENT ((uintptr_t)1)
// kqueue file descriptor for async I/O (per-thread — each thread has its own
// event loop)
static _Thread_local int __yo_io_kq = -1;
// __yo_io_initialized is defined in runtime-core
// Everything that keeps the loop alive: parked descriptor operations AND
// armed timers (the timer heap below is part of this count).
static _Thread_local size_t __yo_pending_io_count = 0;
// Bumped by every kevent() pass over the loop's kqueue (__yo_kq_drive). A
// recv parked in pass P has its enable submitted by pass P + 1; delivered BY
// that pass, its data was already there when it parked, and the descriptor's
// recv-parks hint was wrong (see __yo_kq_slot_t). Delivered by a later pass,
// the hint saved a doomed syscall. (Linux asks "delivered before the loop
// next blocked?", which a ping-pong answers "yes" every time: a task is always
// ready, so the loop never blocks, and the hint never held.)
static _Thread_local uint32_t __yo_kq_pass = 0;
// Busy-step polls since the loop last entered the kernel (see __yo_io_poll).
#define __YO_KQ_BUSY_POLL_INTERVAL 61
static _Thread_local uint32_t __yo_kq_busy_polls = 0;
// A blocking wait that was answered within __YO_KQ_HOT_WAIT_NS makes the loop
// "hot": its next wait is bounded by that window instead of being unbounded.
// Measured on macOS 26 (M4): a kevent() wait with a deadline within ~50 us
// wakes measurably sooner when its event arrives than an unbounded one (a
// loopback-TCP ping-pong in C: 10.3 vs 11.1 us a round trip, with LESS CPU),
// and the runtime's TCP echo went from 7% behind libuv to parity. The
// mechanism is the kernel's (a near-term deadline keeps the core in a
// shallower idle state, most likely); the cost is bounded: a hot wait that
// times out empty ends the hot state, so an idle loop pays one extra timed
// wakeup per transition to idle.
#define __YO_KQ_HOT_WAIT_NS (50ull * 1000ull)
static _Thread_local bool __yo_kq_hot = false;

// Batched kevent changelist. Registrations append here and ride the next
// kevent() the loop makes anyway (poll or wait), so arming an operation costs
// no syscall of its own — the kqueue analogue of deferred io_uring submission.
// Size = 64 matches the events[] buffer so EV_ERROR packets always fit
// alongside the reaped events.
#define __YO_KQ_CHANGES_MAX 64
static _Thread_local struct kevent __yo_kq_changes[__YO_KQ_CHANGES_MAX];
static _Thread_local size_t __yo_kq_n_changes = 0;

// Pending operation types for kqueue completion dispatch (the readiness
// family; everything else completes synchronously in its op start).
typedef enum {
  __YO_IO_OP_READ,
  __YO_IO_OP_WRITE,
  __YO_IO_OP_ACCEPT,
  __YO_IO_OP_CONNECT,
  __YO_IO_OP_SEND,
  __YO_IO_OP_RECV,
  __YO_IO_OP_SENDTO,
  __YO_IO_OP_RECVFROM,
} __yo_io_op_type;

struct __yo_io_registration_t;

// A parked operation: a waiter on its descriptor's (fd, filter) registration.
typedef struct __yo_io_pending_op_t {
  __yo_io_op_type op;
  __yo_io_future_t* future;
  union {
    struct { int fd; void* buf; uint32_t size; } read;
    struct { int fd; const void* buf; uint32_t size; } write;
    struct { int fd; void* addr; uint32_t* addrlen; } accept;
    struct { int fd; } connect;
    struct { int fd; const void* buf; size_t len; int flags; } send;
    struct { int fd; void* buf; size_t len; int flags; } recv;
    struct { int fd; const void* buf; size_t len; int flags; const void* addr; uint32_t addrlen; } sendto;
    struct { int fd; void* buf; size_t len; int flags; void* addr; uint32_t* addrlen; } recvfrom;
  };
  // FIFO links within the owning registration's waiter list, and the
  // registration itself: a cancel unlinks in O(1) (the future reaches its
  // pending through backend_link). Separate fields rather than an overlay:
  // the free-list overlay below tramples the front of the struct.
  struct __yo_io_pending_op_t* next_waiter;
  struct __yo_io_pending_op_t* prev_waiter;
  struct __yo_io_registration_t* reg;
  uint32_t pass;  // __yo_kq_pass when it parked
} __yo_io_pending_op_t;

// Per-thread free list for __yo_io_pending_op_t to eliminate malloc/free
// per async I/O op. The first sizeof(void*) bytes are overlaid with a
// 'next' pointer when the struct sits on the free list; allocation sites
// fully re-initialize all fields they care about (op, future, and the
// active union arm), so trampling the front of the struct is safe.
static _Thread_local __yo_io_pending_op_t* __yo_io_pending_free_list = NULL;

static inline __yo_io_pending_op_t* __yo_kq_alloc_pending(void) {
  if (__yo_io_pending_free_list) {
    __yo_io_pending_op_t* p = __yo_io_pending_free_list;
    __yo_io_pending_free_list = *(__yo_io_pending_op_t**)p;
    return p;
  }
  return (__yo_io_pending_op_t*)__yo_rc_alloc(sizeof(__yo_io_pending_op_t));
}

static inline void __yo_kq_free_pending(__yo_io_pending_op_t* p) {
  if (!p) return;
  *(__yo_io_pending_op_t**)p = __yo_io_pending_free_list;
  __yo_io_pending_free_list = p;
}

// One registration per (fd, filter) pair: the FIFO of operations waiting on
// that direction of that descriptor. kqueue keeps a SINGLE knote per
// (ident, filter) — a second EV_ADD for the same pair updates the existing
// knote instead of adding one — so concurrent operations on one descriptor
// multiplex over this list the way Linux's per-SQE io_uring requests and
// Windows' overlapped IOCP requests do
// (issues/fixed/macos-kqueue-concurrent-ops-on-one-fd-orphan-the-earlier-pending-op.md).
//
// The knote is registered EV_DISPATCH: a delivery disables it, and the next
// park re-enables it with EV_ADD|EV_ENABLE, which finds the knote and only
// enables it (XNU's EV_ADD alone does NOT re-enable a dispatched knote).
// Before this every park was EV_ADD|EV_ONESHOT, which DELETES the knote on
// delivery, so each park allocated a knote and attached it to the socket
// again. Nothing is ever enabled without a waiter, so an idle registered
// socket cannot wake the loop, and closing the descriptor removes the knote.
//
// Events are matched to registrations by (ident, filter) through the slot
// table below, never by a udata pointer: an event can arrive for a
// registration whose last waiter was cancelled and freed (the knote was still
// enabled), and it must find nothing rather than dangling memory.
typedef struct __yo_io_registration_t {
  int fd;
  int16_t filter;
  // An enable for this direction is queued or live: set when one is queued,
  // cleared by the delivery that disables the knote again.
  bool armed;
  __yo_io_pending_op_t* waiters_head;
  __yo_io_pending_op_t* waiters_tail;
  struct __yo_io_registration_t* next_free;
} __yo_io_registration_t;

// One slot per descriptor number (descriptors are small dense integers —
// libuv's watcher array): the read and write registrations, O(1) from a park,
// an event, a cancel or a close. It replaces a linked list every park and
// every event walked (O(connections) each).
typedef struct {
  __yo_io_registration_t* dir[2];  // [0] EVFILT_READ waiters, [1] EVFILT_WRITE waiters
  // The last inline recv would have blocked: park the next one directly
  // (the arm reports data that is already there, so nothing is missed) and
  // save the doomed syscall. Cleared by a recv delivered by the very pass that
  // armed it (see __yo_kq_pass), and when the fd closes. Linux's recv_parks.
  bool recv_parks;
} __yo_kq_slot_t;
static _Thread_local __yo_kq_slot_t* __yo_kq_slots = NULL;
static _Thread_local size_t __yo_kq_slot_cap = 0;
static _Thread_local __yo_io_registration_t* __yo_io_registration_free_list = NULL;

static inline int __yo_kq_dir(int16_t filter) {
  return (filter == EVFILT_WRITE) ? 1 : 0;
}

static inline __yo_kq_slot_t* __yo_kq_slot(int fd) {
  if (fd < 0 || (size_t)fd >= __yo_kq_slot_cap) return NULL;
  return &__yo_kq_slots[fd];
}

static __yo_kq_slot_t* __yo_kq_slot_grow(int fd) {
  if (fd < 0) return NULL;
  if ((size_t)fd >= __yo_kq_slot_cap) {
    size_t cap = __yo_kq_slot_cap ? __yo_kq_slot_cap : 64;
    while (cap <= (size_t)fd) cap *= 2;
    __yo_kq_slot_t* slots = (__yo_kq_slot_t*)__yo_realloc(__yo_kq_slots, cap * sizeof(__yo_kq_slot_t));
    if (!slots) return NULL;
    memset(slots + __yo_kq_slot_cap, 0, (cap - __yo_kq_slot_cap) * sizeof(__yo_kq_slot_t));
    __yo_kq_slots = slots;
    __yo_kq_slot_cap = cap;
  }
  return &__yo_kq_slots[fd];
}

// Does fd have a parked waiter in this direction? An inline attempt must then
// queue behind it instead of taking the bytes (or the buffer space) the
// earlier waiter is owed.
static inline bool __yo_kq_dir_busy(int fd, int d) {
  __yo_kq_slot_t* slot = __yo_kq_slot(fd);
  return slot && slot->dir[d] != NULL;
}

static inline __yo_io_registration_t* __yo_kq_alloc_registration(void) {
  if (__yo_io_registration_free_list) {
    __yo_io_registration_t* r = __yo_io_registration_free_list;
    __yo_io_registration_free_list = r->next_free;
    return r;
  }
  return (__yo_io_registration_t*)__yo_rc_alloc(sizeof(__yo_io_registration_t));
}

// A registration whose FIFO drained leaves its slot. No kevent: a knote still
// enabled for it fires at most once, finds an empty slot, and stays disabled.
static void __yo_kq_release_registration(__yo_io_registration_t* reg) {
  __yo_kq_slot_t* slot = __yo_kq_slot(reg->fd);
  int d = __yo_kq_dir(reg->filter);
  if (slot && slot->dir[d] == reg) slot->dir[d] = NULL;
  reg->next_free = __yo_io_registration_free_list;
  __yo_io_registration_free_list = reg;
}

// Forward declarations — defined after the loop drivers below
static void __yo_io_wake_continuation(__yo_io_future_t* future);
static void __yo_kq_set_nonblocking(int fd);
static void __yo_kq_flush_changes(void);

// Queue the enable of a registration's knote onto the deferred changelist.
static void __yo_kq_arm(__yo_io_registration_t* reg) {
  if (reg->armed) return;
  if (__yo_kq_n_changes >= __YO_KQ_CHANGES_MAX) {
    __yo_kq_flush_changes();
  }
  EV_SET(&__yo_kq_changes[__yo_kq_n_changes], reg->fd, reg->filter,
         EV_ADD | EV_ENABLE | EV_DISPATCH, 0, 0, NULL);
  __yo_kq_n_changes++;
  reg->armed = true;
}

// Take a waiter off its registration's FIFO.
static void __yo_kq_unlink(__yo_io_pending_op_t* p) {
  __yo_io_registration_t* reg = p->reg;
  if (p->prev_waiter) {
    p->prev_waiter->next_waiter = p->next_waiter;
  } else {
    reg->waiters_head = p->next_waiter;
  }
  if (p->next_waiter) {
    p->next_waiter->prev_waiter = p->prev_waiter;
  } else {
    reg->waiters_tail = p->prev_waiter;
  }
  p->future->backend_link = NULL;
  p->future->cancel_fn = NULL;
}

// Complete an unlinked waiter: release the loop's pending-I/O slot, wake the
// continuation, drop the reference the registration held.
static void __yo_kq_finish(__yo_io_pending_op_t* pending) {
  __yo_io_future_t* future = pending->future;
  __yo_pending_io_count--;
  __yo_io_wake_continuation(future);
  __yo_kq_free_pending(pending);
  __yo_decr_rc((void*)future);
}

// Fail every waiter of a registration with -err (a registration the kernel
// refused, or one torn down with its descriptor), then release it.
static void __yo_kq_fail_registration(__yo_io_registration_t* reg, int err) {
  while (reg->waiters_head) {
    __yo_io_pending_op_t* p = reg->waiters_head;
    __yo_kq_unlink(p);
    p->future->result = -err;
    __yo_kq_finish(p);
  }
  __yo_kq_release_registration(reg);
}

// Abort one parked op (__yo_async_io_cancel's backend half). The waiter
// completes with -ECANCELED and its buffer is never touched again. Before
// this the kqueue backend had no cancel path: an aborted task's recv stayed
// FIRST in its descriptor's FIFO and took the next bytes the peer sent, and a
// recv parked behind it waited for data that had already been delivered
// (issues/fixed/macos-an-aborted-tasks-parked-recv-keeps-its-place-and-takes-the-next-bytes.md).
static bool __yo_kq_cancel(__yo_io_future_t* future) {
  __yo_io_pending_op_t* p = (__yo_io_pending_op_t*)future->backend_link;
  if (!p) return false;
  __yo_io_registration_t* reg = p->reg;
  __yo_kq_unlink(p);
  future->result = -ECANCELED;
  __yo_kq_finish(p);
  if (!reg->waiters_head) __yo_kq_release_registration(reg);
  return true;
}

// Park one op on the (fd, filter) registration, creating it and arming its
// knote on first use. Returns the pending for the CALLER to fill (the union
// arm). Takes the reference the registration holds and the pending-I/O slot.
static __yo_io_pending_op_t* __yo_kq_park(__yo_io_op_type op, __yo_io_future_t* future,
                                          int fd, int16_t filter) {
  __yo_kq_slot_t* slot = __yo_kq_slot_grow(fd);
  if (!slot) return NULL;
  int d = __yo_kq_dir(filter);
  __yo_io_registration_t* reg = slot->dir[d];
  if (!reg) {
    reg = __yo_kq_alloc_registration();
    reg->fd = fd;
    reg->filter = filter;
    reg->armed = false;
    reg->waiters_head = NULL;
    reg->waiters_tail = NULL;
    slot->dir[d] = reg;
  }
  __yo_kq_arm(reg);
  __yo_io_pending_op_t* pending = __yo_kq_alloc_pending();
  pending->op = op;
  pending->future = future;
  pending->pass = __yo_kq_pass;
  pending->reg = reg;
  pending->next_waiter = NULL;
  pending->prev_waiter = reg->waiters_tail;
  if (reg->waiters_tail) {
    reg->waiters_tail->next_waiter = pending;
  } else {
    reg->waiters_head = pending;
  }
  reg->waiters_tail = pending;
  future->backend_link = pending;
  future->cancel_fn = __yo_kq_cancel;
  future->header.ref_count++;
  __yo_pending_io_count++;
  return pending;
}

// An fd is about to be closed: fail its waiters with -EBADF and forget it.
// The kernel deletes the knotes when the last descriptor closes, so anything
// still waiting on that (fd, filter) could never be delivered — the waiters
// are WOKEN (they read the error like any failed operation) instead of staying
// suspended forever. This also keeps a reused descriptor number from
// inheriting a stale registration. Reached from __yo_async_close_start and,
// through __yo_kq_close_hook, from __yo_file_close and __yo_sync_dup2 — std's
// Drop paths close synchronously, which is exactly the abort-and-drop
// timing where an operation is likeliest to still be pending.
static void __yo_kq_drop_fd(int fd) {
  // Queued enables for this descriptor would only fail on the closed fd (or
  // arm the next file to get its number): drop them.
  size_t w = 0;
  for (size_t i = 0; i < __yo_kq_n_changes; i++) {
    if ((int)__yo_kq_changes[i].ident != fd || __yo_kq_changes[i].filter == EVFILT_USER) {
      __yo_kq_changes[w++] = __yo_kq_changes[i];
    }
  }
  __yo_kq_n_changes = w;
  __yo_kq_slot_t* slot = __yo_kq_slot(fd);
  if (!slot) return;
  slot->recv_parks = false;
  for (int d = 0; d < 2; d++) {
    __yo_io_registration_t* reg = slot->dir[d];
    if (reg) __yo_kq_fail_registration(reg, EBADF);
  }
}

// --- Timers ------------------------------------------------------------------
// A sleep is a node in a per-thread binary min-heap keyed by its
// CLOCK_MONOTONIC deadline; the loop's blocking kevent() is bounded by the
// earliest deadline, and every poll and wait completes the due ones. Arming
// and cancelling cost no syscall. Each sleep used to be an EVFILT_TIMER knote:
// one kevent() to add it and, when std/async's timeout won the race and
// aborted its deadline task (almost always), one more to EV_DELETE it.
// A fired timer completes with 8, the contract every platform keeps
// (std/sys/timer.yo).
typedef struct __yo_timer_t {
  uint64_t deadline_ns;
  uint64_t seq;  // FIFO among equal deadlines
  __yo_io_future_t* future;
  size_t index;
} __yo_timer_t;
static _Thread_local __yo_timer_t** __yo_timers = NULL;
static _Thread_local size_t __yo_timer_count = 0;
static _Thread_local size_t __yo_timer_cap = 0;
static _Thread_local uint64_t __yo_timer_seq = 0;

static uint64_t __yo_mono_ns(void) {
  return clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
}

static inline bool __yo_timer_less(__yo_timer_t* a, __yo_timer_t* b) {
  return a->deadline_ns < b->deadline_ns || (a->deadline_ns == b->deadline_ns && a->seq < b->seq);
}

static void __yo_timer_place(__yo_timer_t* t, size_t i) {
  __yo_timers[i] = t;
  t->index = i;
}

static void __yo_timer_sift_up(size_t i) {
  __yo_timer_t* t = __yo_timers[i];
  while (i > 0) {
    size_t parent = (i - 1) / 2;
    if (!__yo_timer_less(t, __yo_timers[parent])) break;
    __yo_timer_place(__yo_timers[parent], i);
    i = parent;
  }
  __yo_timer_place(t, i);
}

static void __yo_timer_sift_down(size_t i) {
  __yo_timer_t* t = __yo_timers[i];
  for (;;) {
    size_t child = 2 * i + 1;
    if (child >= __yo_timer_count) break;
    if (child + 1 < __yo_timer_count &&
        __yo_timer_less(__yo_timers[child + 1], __yo_timers[child])) {
      child++;
    }
    if (!__yo_timer_less(__yo_timers[child], t)) break;
    __yo_timer_place(__yo_timers[child], i);
    i = child;
  }
  __yo_timer_place(t, i);
}

// Remove any node: the last one takes its place and moves whichever way
// restores the heap.
static void __yo_timer_remove(__yo_timer_t* t) {
  size_t i = t->index;
  __yo_timer_count--;
  if (i == __yo_timer_count) return;
  __yo_timer_t* last = __yo_timers[__yo_timer_count];
  __yo_timer_place(last, i);
  if (i > 0 && __yo_timer_less(last, __yo_timers[(i - 1) / 2])) {
    __yo_timer_sift_up(i);
  } else {
    __yo_timer_sift_down(i);
  }
}

// Complete a timer the heap no longer holds: result, pending slot, wake, and
// the reference the heap held.
static void __yo_timer_finish(__yo_timer_t* t, int32_t result) {
  __yo_io_future_t* future = t->future;
  future->cancel_fn = NULL;
  future->backend_link = NULL;
  future->result = result;
  __yo_pending_io_count--;
  __yo_io_wake_continuation(future);
  __yo_free(t);
  __yo_decr_rc((void*)future);
}

static bool __yo_timer_cancel(__yo_io_future_t* future) {
  __yo_timer_t* t = (__yo_timer_t*)future->backend_link;
  if (!t) return false;
  __yo_timer_remove(t);
  __yo_timer_finish(t, -ECANCELED);
  return true;
}

// Called by the common runtime's sleep. A zero sleep is due at once and
// completes on the next loop turn, like the other runtimes'.
static void __yo_timer_arm(__yo_io_future_t* future, uint64_t milliseconds) {
  if (__yo_timer_count == __yo_timer_cap) {
    size_t cap = __yo_timer_cap ? __yo_timer_cap * 2 : 16;
    __yo_timer_t** heap = (__yo_timer_t**)__yo_realloc(__yo_timers, cap * sizeof(__yo_timer_t*));
    if (!heap) {
      future->result = -ENOMEM;
      atomic_store(&future->state, -1);
      return;
    }
    __yo_timers = heap;
    __yo_timer_cap = cap;
  }
  __yo_timer_t* t = (__yo_timer_t*)__yo_rc_alloc(sizeof(__yo_timer_t));
  uint64_t span = (milliseconds > (UINT64_MAX / 2000000ull)) ? (UINT64_MAX / 2) : milliseconds * 1000000ull;
  t->deadline_ns = __yo_mono_ns() + span;
  t->seq = __yo_timer_seq++;
  t->future = future;
  __yo_timers[__yo_timer_count] = t;
  __yo_timer_count++;
  __yo_timer_sift_up(__yo_timer_count - 1);
  future->cancel_fn = __yo_timer_cancel;
  future->backend_link = t;
  future->header.ref_count++;
  __yo_pending_io_count++;
}

// Teardown for __yo_io_cleanup: every armed timer ends -ECANCELED and the
// heap's reference is released. The task still parked on each timer is
// released first, through its ordinary abort path, while the future's cancel
// hook can still deregister the timer (__yo_io_teardown_abort_waiters); the
// abort cancels and REMOVES heap nodes, so the pass walks a snapshot of the
// futures (each still holds the heap's reference until its own abort, and the
// helper holds its own across it).
static void __yo_timer_teardown(void) {
  if (__yo_timer_count > 0) {
    __yo_io_future_t** snapshot = (__yo_io_future_t**)__yo_malloc(__yo_timer_count * sizeof(__yo_io_future_t*));
    if (snapshot) {
      for (size_t i = 0; i < __yo_timer_count; i++) {
        snapshot[i] = __yo_timers[i]->future;
      }
      for (size_t i = 0; i < __yo_timer_count; i++) {
        __yo_io_teardown_abort_waiters(snapshot[i]);
      }
      __yo_free(snapshot);
    }
  }
  for (size_t i = 0; i < __yo_timer_count; i++) {
    __yo_timer_t* t = __yo_timers[i];
    t->future->cancel_fn = NULL;
    t->future->backend_link = NULL;
    t->future->result = -ECANCELED;
    atomic_store(&t->future->state, -1);
    __yo_pending_io_count--;
    __yo_decr_rc((void*)t->future);
    __yo_free(t);
  }
  __yo_free(__yo_timers);
  __yo_timers = NULL;
  __yo_timer_count = 0;
  __yo_timer_cap = 0;
}

// Complete every timer whose deadline has passed, in deadline order.
static int __yo_timer_expire(void) {
  if (__yo_timer_count == 0) return 0;
  uint64_t now = __yo_mono_ns();
  int fired = 0;
  while (__yo_timer_count > 0 && __yo_timers[0]->deadline_ns <= now) {
    __yo_timer_t* t = __yo_timers[0];
    __yo_timer_remove(t);
    __yo_timer_finish(t, 8);
    fired++;
  }
  return fired;
}

// --- Watch set ---------------------------------------------------------------
// Poll handles and fs-event handles (the common runtime's __yo_poll_t and
// __yo_fs_event_t) register their descriptors in ONE per-thread kqueue, and
// that kqueue is itself registered, level-triggered, in the loop's kqueue: a
// ready watch ends a blocked wait like any operation, and the tick drains the
// watch kqueue only when the loop's kevent() reported it. Before this a
// watch-only loop slept 10 ms at a time, every other wait was capped at
// 100 ms so the watches got ticked, every fs-event handle owned a private
// kqueue that each tick polled with its own kevent(), and every poll handle
// cost a poll() per tick.
static _Thread_local int __yo_watch_kq = -1;
// The loop's last kevent() reported the watch kqueue readable.
static _Thread_local bool __yo_watch_ready = false;
// Defined by the common runtime: the earliest time a watch needs servicing
// without an event (a directory rescan, a missing path to look for, a
// descriptor kqueue refused), UINT64_MAX for none, 0 for now.
static uint64_t __yo_watch_next_due_ns(void);

static int __yo_watch_kq_open(void) {
  if (__yo_watch_kq >= 0) return 0;
  __yo_io_init();
  int wkq = kqueue();
  if (wkq < 0) return -errno;
  struct kevent ev;
  EV_SET(&ev, wkq, EVFILT_READ, EV_ADD, 0, 0, NULL);
  if (kevent(__yo_io_kq, &ev, 1, NULL, 0, NULL) < 0) {
    int err = errno;
    close(wkq);
    return -err;
  }
  __yo_watch_kq = wkq;
  return 0;
}

// Add (on) or remove a (fd, filter) interest in the watch set. Returns 0 or
// -errno; a descriptor kqueue cannot watch is refused here and the caller
// polls it instead.
static int32_t __yo_io_watch_set(int32_t fd, int16_t filter, bool on) {
  if (!on && __yo_watch_kq < 0) return 0;
  int rc = __yo_watch_kq_open();
  if (rc < 0) return rc;
  struct kevent ev;
  EV_SET(&ev, fd, filter, on ? EV_ADD : EV_DELETE, 0, 0, NULL);
  if (kevent(__yo_watch_kq, &ev, 1, NULL, 0, NULL) < 0) {
    return (!on && errno == ENOENT) ? 0 : -errno;
  }
  return 0;
}

// Watch a vnode (an fs-event handle's O_EVTONLY descriptor). Edge-triggered:
// each change is reported once. Closing the descriptor removes it.
static int32_t __yo_io_watch_vnode(int32_t fd, uint32_t fflags) {
  int rc = __yo_watch_kq_open();
  if (rc < 0) return rc;
  struct kevent ev;
  EV_SET(&ev, fd, EVFILT_VNODE, EV_ADD | EV_CLEAR, fflags, 0, NULL);
  return (kevent(__yo_watch_kq, &ev, 1, NULL, 0, NULL) < 0) ? -errno : 0;
}

// The close hook the always-emitted sync close (and dup2) calls — see
// __yo_kq_drop_fd.
static void __yo_io_init(void);
// This backend sets up before its loop can wait: initialize at loop start.
static void __yo_io_loop_start(void) {
  __yo_io_init();
}

static void __yo_io_init(void) {
  if (__yo_io_initialized) return;
  // This thread now has backend state to release when it exits.
  __yo_async_arm_thread_exit();

  __yo_io_kq = kqueue();
  if (__yo_io_kq < 0) {
    fflush(stdout); fprintf(stderr, "panic: kqueue() failed: %s\n", strerror(errno));
    __yo_abort();
  }
  __yo_io_initialized = true;
  // Route the always-emitted sync close through this backend's fd purge.
  __yo_kq_close_hook = __yo_kq_drop_fd;
  // Cross-thread wakeup channel (plans/archive/WAKER_BASED_SCHEDULING.md step 5): a
  // user event on this loop's own kqueue. kevent() is the documented way to
  // interrupt a kevent() wait from another thread, and unlike a self-pipe it
  // costs no file descriptor and no read() on the wake path. The loop's waits
  // are unbounded when no timer or watch needs them sooner, so this channel is
  // the ONLY way a foreign wake or a finished spawn_blocking can end one:
  // failing to create it is fatal, like failing to create the kqueue.
  {
    __yo_loop_t* loop = __yo_loop_self();
    struct kevent uev;
    EV_SET(&uev, __YO_KQ_NOTIFY_IDENT, EVFILT_USER, EV_ADD | EV_CLEAR, 0, 0, NULL);
    if (kevent(__yo_io_kq, &uev, 1, NULL, 0, NULL) != 0) {
      fprintf(stderr, "panic: kqueue EVFILT_USER registration failed: %s\n", strerror(errno));
      abort();
    }
    __yo_mutex_lock(&loop->lock);
    loop->notify_handle = (void*)(intptr_t)__yo_io_kq;
    loop->notify_ready = 1;
    __yo_mutex_unlock(&loop->lock);
  }
  ASYNC_DEBUG("[Io] kqueue initialized: kq=%d\n", __yo_io_kq);
}

// Nudge a loop out of its kevent() wait. Safe from any thread: the kqueue
// descriptor is the only thing touched, and kevent() is thread-safe.
// Under loop->lock, like the Linux backend: the ready check, the handle read
// and the kevent() are one step against __yo_io_cleanup's clear-then-close,
// which takes the same lock. Without it a foreign notify could read
// ready == 1, be preempted, and kevent() a descriptor cleanup had closed and
// the kernel had reused
// (issues/fixed/macos-io-notify-races-io-cleanup-on-the-notify-handle.md).
// The caller never holds loop->lock here (runtime_core's post invariant).
static void __yo_io_notify(__yo_loop_t* loop) {
  if (!loop) {
    return;
  }
  __yo_mutex_lock(&loop->lock);
  if (loop->notify_ready) {
    int kq = (int)(intptr_t)loop->notify_handle;
    struct kevent uev;
    EV_SET(&uev, __YO_KQ_NOTIFY_IDENT, EVFILT_USER, 0, NOTE_TRIGGER, 0, NULL);
    kevent(kq, &uev, 1, NULL, 0, NULL);
  }
  __yo_mutex_unlock(&loop->lock);
}

// Cleanup kqueue
static void __yo_io_cleanup(void) {
  if (!__yo_io_initialized) return;
  // The wakeup channel goes with the kqueue it lives on. Clear the loop's
  // pointer FIRST, under the lock __yo_io_notify holds across its kevent(),
  // so a foreign wake racing the shutdown either finished before the clear or
  // sees it — never a descriptor this function is about to close.
  {
    __yo_loop_t* loop = __yo_loop_self();
    __yo_mutex_lock(&loop->lock);
    loop->notify_ready = 0;
    loop->notify_handle = NULL;
    __yo_mutex_unlock(&loop->lock);
  }
  // If async main returns while operations are still parked, cancel them
  // explicitly instead of letting close(kqueue) destroy their knotes
  // silently: their waiters would stay counted and forever pending. The task
  // parked on each is released first, through its ordinary abort path, while
  // the future's cancel hook can still deregister the operation
  // (__yo_io_teardown_abort_waiters); the abort unlinks and frees pending ops
  // (and can release their registrations), so the pass walks a snapshot of
  // the futures and the drain below re-reads every slot.
  __yo_kq_n_changes = 0;
  {
    size_t abortable = 0;
    for (size_t fd = 0; fd < __yo_kq_slot_cap; fd++) {
      for (int d = 0; d < 2; d++) {
        __yo_io_registration_t* reg = __yo_kq_slots[fd].dir[d];
        if (!reg) continue;
        for (__yo_io_pending_op_t* p = reg->waiters_head; p; p = p->next_waiter) {
          abortable++;
        }
      }
    }
    if (abortable > 0) {
      __yo_io_future_t** snapshot = (__yo_io_future_t**)__yo_malloc(abortable * sizeof(__yo_io_future_t*));
      if (snapshot) {
        size_t i = 0;
        for (size_t fd = 0; fd < __yo_kq_slot_cap; fd++) {
          for (int d = 0; d < 2; d++) {
            __yo_io_registration_t* reg = __yo_kq_slots[fd].dir[d];
            if (!reg) continue;
            for (__yo_io_pending_op_t* p = reg->waiters_head; p; p = p->next_waiter) {
              snapshot[i++] = p->future;
            }
          }
        }
        for (i = 0; i < abortable; i++) {
          __yo_io_teardown_abort_waiters(snapshot[i]);
        }
        __yo_free(snapshot);
      }
    }
  }
  for (size_t fd = 0; fd < __yo_kq_slot_cap; fd++) {
    for (int d = 0; d < 2; d++) {
      __yo_io_registration_t* reg = __yo_kq_slots[fd].dir[d];
      if (!reg) continue;
      while (reg->waiters_head) {
        __yo_io_pending_op_t* p = reg->waiters_head;
        __yo_kq_unlink(p);
        p->future->result = -ECANCELED;
        { if (atomic_load_explicit(&p->future->state, memory_order_acquire) != -2) atomic_store_explicit(&p->future->state, -1, memory_order_release); }
        __yo_pending_io_count--;
        __yo_kq_free_pending(p);
        __yo_decr_rc((void*)p->future);
      }
      __yo_kq_release_registration(reg);
    }
    __yo_kq_slots[fd].recv_parks = false;
  }
  __yo_timer_teardown();
  __yo_pending_io_count = 0;
  if (__yo_watch_kq >= 0) {
    close(__yo_watch_kq);
    __yo_watch_kq = -1;
  }
  __yo_watch_ready = false;
  if (__yo_io_kq >= 0) {
    close(__yo_io_kq);
    __yo_io_kq = -1;
  }
  // The per-thread tables go too. This is also the thread-exit path
  // (__yo_async_arm_thread_exit), where anything left here is unreachable, and
  // a later __yo_io_init on this thread starts them again from empty.
  __yo_free(__yo_kq_slots);
  __yo_kq_slots = NULL;
  __yo_kq_slot_cap = 0;
  while (__yo_io_pending_free_list) {
    __yo_io_pending_op_t* p = __yo_io_pending_free_list;
    __yo_io_pending_free_list = *(__yo_io_pending_op_t**)p;
    __yo_free(p);
  }
  while (__yo_io_registration_free_list) {
    __yo_io_registration_t* r = __yo_io_registration_free_list;
    __yo_io_registration_free_list = r->next_free;
    __yo_free(r);
  }
  // No backend, no descriptors to purge: __yo_io_init installs it again.
  __yo_kq_close_hook = NULL;
  __yo_io_initialized = false;
  ASYNC_DEBUG("[Io] kqueue cleaned up\n");
}

// Check if there are pending I/O operations
static inline bool __yo_has_pending_io(void) {
  return __yo_pending_io_count > 0 || __yo_active_watch_count > 0;
}

// Is anything in flight IN THE KERNEL? Timers are counted in
// __yo_pending_io_count (they keep the loop alive) but live in userspace, so
// a poll whose only pending work is timers needs no syscall.
static inline bool __yo_kq_kernel_work(void) {
  return __yo_kq_n_changes > 0 || __yo_pending_io_count > __yo_timer_count
      || (__yo_watch_kq >= 0 && __yo_active_watch_count > 0);
}

// Forward declaration for poll/fs_event tick (defined in runtime-io-common)
static int __yo_poll_and_fs_event_tick(void);

// Helper to wake continuation from I/O completion (inline, single-threaded)
static void __yo_io_wake_continuation(__yo_io_future_t* future) {
  // Mark as completed
  { if (atomic_load_explicit(&future->state, memory_order_acquire) != -2) atomic_store_explicit(&future->state, -1, memory_order_release); }

  // Wake continuation if registered — enqueue directly (same thread)
  void (*cont_fn)(void*) = atomic_load_explicit(&future->continuation_fn, memory_order_acquire);
  void* cont_sm = atomic_load_explicit(&future->continuation_sm, memory_order_acquire);

  ASYNC_DEBUG("[Io] Waking continuation: cont_fn=%p, cont_sm=%p, result=%d\n",
              (void*)cont_fn, cont_sm, future->result);

  if (cont_fn && cont_sm) {
    __yo_async_spawn_task(cont_fn, cont_sm);
  }
}

// Service a delivered registration: walk waiters FIFO, retrying each op
// until one would block (a spurious wakeup, or an earlier waiter consuming
// the readiness). A would-block waiter stays parked and the knote is enabled
// again for it; when the FIFO drains, the registration is released.
//
// ev is the delivery. For EVFILT_READ its data is the byte count the
// descriptor had ready and EV_EOF marks end-of-stream. The FIRST waiter's
// flag-less recv is then a plain read(): something is readable, so it cannot
// block whatever the descriptor's mode, and it is the cheaper syscall
// (recvfrom takes the address path). Later waiters keep MSG_DONTWAIT (a
// datagram socket's byte count need not match what the next read can take).
// A stream's count used up ends the walk without the doomed attempt; a
// miscount only means one re-arm, since the knote is level-triggered.
static void __yo_kq_process_reg(__yo_io_registration_t* reg, const struct kevent* ev) {
  bool eof = (ev->flags & EV_EOF) != 0;
  int64_t avail = (ev->filter == EVFILT_READ) ? (int64_t)ev->data : -1;
  bool first = true;
  while (reg->waiters_head) {
    __yo_io_pending_op_t* pending = reg->waiters_head;
    bool would_block = false;
    if (ev->filter == EVFILT_READ && !eof && avail == 0 && pending->op != __YO_IO_OP_ACCEPT) {
      // The bytes this delivery reported are consumed: the next waiter would
      // only get EAGAIN. (Accept counts connections, not bytes.)
      break;
    }
    switch (pending->op) {
      case __YO_IO_OP_READ: {
        ssize_t r = read(pending->read.fd, pending->read.buf, pending->read.size);
        if (r > 0 && avail > 0) avail = (r >= avail) ? 0 : avail - r;
        if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
          pending->future->result = (r < 0) ? -errno : (int32_t)r;
        } else {
          would_block = true;
        }
        break;
      }
      case __YO_IO_OP_WRITE: {
        ssize_t r = write(pending->write.fd, pending->write.buf, pending->write.size);
        if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
          pending->future->result = (r < 0) ? -errno : (int32_t)r;
        } else {
          would_block = true;
        }
        break;
      }
      case __YO_IO_OP_ACCEPT: {
        int r = accept(pending->accept.fd, (struct sockaddr*)pending->accept.addr,
                       (socklen_t*)pending->accept.addrlen);
        if (r >= 0) {
          __yo_kq_set_nonblocking(r);
          pending->future->result = r;
        } else if (errno == EAGAIN || errno == EWOULDBLOCK) {
          would_block = true;
        } else {
          pending->future->result = -errno;
        }
        break;
      }
      case __YO_IO_OP_CONNECT: {
        // Connect readiness is terminal: the SO_ERROR answer never
        // would-blocks, so every queued connect completes on this delivery.
        int so_error = 0;
        socklen_t len = sizeof(so_error);
        getsockopt(pending->connect.fd, SOL_SOCKET, SO_ERROR, &so_error, &len);
        pending->future->result = (so_error == 0) ? 0 : -so_error;
        break;
      }
      case __YO_IO_OP_SEND: {
        ssize_t r = send(pending->send.fd, pending->send.buf, pending->send.len, pending->send.flags | MSG_DONTWAIT);
        if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
          pending->future->result = (r < 0) ? -errno : (int32_t)r;
        } else {
          would_block = true;
        }
        break;
      }
      case __YO_IO_OP_RECV: {
        ssize_t r = (first && pending->recv.flags == 0 && (avail > 0 || eof))
            ? read(pending->recv.fd, pending->recv.buf, pending->recv.len)
            : recv(pending->recv.fd, pending->recv.buf, pending->recv.len, pending->recv.flags | MSG_DONTWAIT);
        if (r > 0 && avail > 0) avail = (r >= avail) ? 0 : avail - r;
        if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
          pending->future->result = (r < 0) ? -errno : (int32_t)r;
          if (r >= 0 && pending->pass + 1 == __yo_kq_pass) {
            __yo_kq_slot_t* rs = __yo_kq_slot(pending->recv.fd);
            if (rs) rs->recv_parks = false;
          }
        } else {
          would_block = true;
        }
        break;
      }
      case __YO_IO_OP_SENDTO: {
        ssize_t r = sendto(pending->sendto.fd, pending->sendto.buf, pending->sendto.len,
                           pending->sendto.flags | MSG_DONTWAIT, (const struct sockaddr*)pending->sendto.addr,
                           (socklen_t)pending->sendto.addrlen);
        if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
          pending->future->result = (r < 0) ? -errno : (int32_t)r;
        } else {
          would_block = true;
        }
        break;
      }
      case __YO_IO_OP_RECVFROM: {
        ssize_t r = recvfrom(pending->recvfrom.fd, pending->recvfrom.buf, pending->recvfrom.len,
                             pending->recvfrom.flags | MSG_DONTWAIT, (struct sockaddr*)pending->recvfrom.addr,
                             (socklen_t*)pending->recvfrom.addrlen);
        // A datagram socket reports its queued BYTES; one recvfrom takes one
        // whole datagram, which may be fewer than it asked for.
        if (r > 0 && avail > 0) avail = (r >= avail) ? 0 : avail - r;
        if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
          pending->future->result = (r < 0) ? -errno : (int32_t)r;
        } else {
          would_block = true;
        }
        break;
      }
    }
    if (would_block) break;
    first = false;
    __yo_kq_unlink(pending);
    __yo_kq_finish(pending);
  }
  if (reg->waiters_head) {
    __yo_kq_arm(reg);
  } else {
    __yo_kq_release_registration(reg);
  }
}

// Handle the events one kevent() returned. Descriptor events are matched to
// their registration by (ident, filter); an EV_ERROR is a change the kernel
// refused and fails that registration's waiters.
static int __yo_kq_dispatch(struct kevent* events, int n) {
  int processed = 0;
  for (int i = 0; i < n; i++) {
    struct kevent* ev = &events[i];
    if (ev->filter == EVFILT_USER) {
      // The cross-thread wakeup channel. It carries no operation — its only
      // job is to end the kevent() wait so the loop reaches
      // __yo_async_drain_xwakes.
      continue;
    }
    if (ev->filter == EVFILT_READ && (int)ev->ident == __yo_watch_kq && __yo_watch_kq >= 0
        && !(ev->flags & EV_ERROR)) {
      // A watched descriptor is ready: the tick that follows services it.
      __yo_watch_ready = true;
      processed++;
      continue;
    }
    if (ev->filter != EVFILT_READ && ev->filter != EVFILT_WRITE) continue;
    __yo_kq_slot_t* slot = __yo_kq_slot((int)ev->ident);
    if (!slot) continue;
    __yo_io_registration_t* reg = slot->dir[__yo_kq_dir(ev->filter)];
    if (!reg) continue;  // every waiter was cancelled while the knote was enabled
    if (ev->flags & EV_ERROR) {
      __yo_kq_fail_registration(reg, (int)ev->data);
      processed++;
      continue;
    }
    // The dispatch knote is disabled now.
    reg->armed = false;
    __yo_kq_process_reg(reg, ev);
    processed++;
  }
  return processed;
}

// Fail the registration a refused change named (by ident and filter: the
// change carries no pointer).
static void __yo_kq_fail_change(const struct kevent* change, int err) {
  __yo_kq_slot_t* slot = __yo_kq_slot((int)change->ident);
  __yo_io_registration_t* reg = slot ? slot->dir[__yo_kq_dir(change->filter)] : NULL;
  if (reg) __yo_kq_fail_registration(reg, err);
}

// Submit the queued changes WITHOUT reaping: EV_RECEIPT makes the kernel
// answer every change with its own status entry instead of scanning for
// events, so a refused change is reported per entry and nothing pending is
// drained. ~0.2 us.
static void __yo_kq_submit(void) {
  int nchanges = (int)__yo_kq_n_changes;
  if (nchanges == 0) return;
  struct kevent changes[__YO_KQ_CHANGES_MAX];
  struct kevent receipts[__YO_KQ_CHANGES_MAX];
  memcpy(changes, __yo_kq_changes, (size_t)nchanges * sizeof(struct kevent));
  __yo_kq_n_changes = 0;
  for (int i = 0; i < nchanges; i++) changes[i].flags |= EV_RECEIPT;
  struct timespec zero = {0, 0};
  int n;
  do {
    n = kevent(__yo_io_kq, changes, nchanges, receipts, nchanges, &zero);
  } while (n < 0 && errno == EINTR);
  if (n < 0) {
    int err = errno;
    for (int i = 0; i < nchanges; i++) __yo_kq_fail_change(&changes[i], err);
    return;
  }
  for (int i = 0; i < n; i++) {
    if ((receipts[i].flags & EV_ERROR) && receipts[i].data != 0) {
      __yo_kq_fail_change(&receipts[i], (int)receipts[i].data);
    }
  }
}

// Is an event waiting in the loop's kqueue? A zero-timeout kevent() that finds
// NOTHING costs ~12 us on macOS 26 (it finds a ready event in ~0.2 us); a
// zero-timeout select() on the kqueue descriptor answers the same question in
// ~0.2 us either way. That empty scan was the whole price of a zero-delay
// sleep and of every loop pass that polled with nothing ready — the file
// cycle's and the timer churn's hot path. A descriptor past FD_SETSIZE cannot
// go in an fd_set; there the kevent() scan asks instead.
static bool __yo_kq_has_events(void) {
  if (__yo_io_kq >= FD_SETSIZE) return true;
  fd_set rs;
  FD_ZERO(&rs);
  FD_SET(__yo_io_kq, &rs);
  struct timeval tv = {0, 0};
  int r = select(__yo_io_kq + 1, &rs, NULL, NULL, &tv);
  return r != 0;  // an error falls through to the kevent() that reports it
}

// One pass over the loop's kqueue. timeout NULL: wait until an event;
// nonzero: wait at most that long; zero: do not wait. The queued changes ride
// the same kevent() that waits or reaps (one syscall). A non-blocking pass
// first asks whether anything is pending (see __yo_kq_has_events) and, when
// nothing is, only submits. On a hard failure (the
// changelist was not processed) every queued registration fails, so counters
// stay balanced.
static int __yo_kq_drive(const struct timespec* timeout) {
  __yo_kq_pass++;
  __yo_kq_busy_polls = 0;
  struct kevent events[64];
  struct timespec zero = {0, 0};
  bool immediate = timeout && timeout->tv_sec == 0 && timeout->tv_nsec == 0;
  if (immediate) {
    if (!__yo_kq_has_events()) {
      // Nothing to reap: only submit. A change that makes its own event ready
      // (the data was already there) is reaped by the next pass.
      __yo_kq_submit();
      return 0;
    }
    timeout = &zero;
  }
  int nchanges = (int)__yo_kq_n_changes;
  int n;
  do {
    n = kevent(__yo_io_kq, __yo_kq_changes, nchanges, events, 64, timeout);
  } while (n < 0 && errno == EINTR);
  if (n < 0) {
    int err = errno;
    struct kevent failed[__YO_KQ_CHANGES_MAX];
    memcpy(failed, __yo_kq_changes, (size_t)nchanges * sizeof(struct kevent));
    __yo_kq_n_changes = 0;
    for (int i = 0; i < nchanges; i++) __yo_kq_fail_change(&failed[i], err);
    return 0;
  }
  __yo_kq_n_changes = 0;
  return __yo_kq_dispatch(events, n);
}

// Submit the queued changes synchronously (the deferred changelist is full).
static void __yo_kq_flush_changes(void) {
  __yo_kq_submit();
}

// Process completions (non-blocking)
static int __yo_io_poll(void) {
  int processed = 0;
  // Only descriptors need kevent(); a poll whose pending work is all timers
  // (or nothing) costs no syscall. A loop that is only running tasks — a
  // CPU-bound fan-out, a yield loop, a chain of file operations that all
  // complete at start — used to pay one kevent() per tick.
  //
  // Nor does a poll after which nothing is runnable: no task queued, no yield
  // due, no foreign wake. With descriptor work pending, every loop driver's
  // next step then blocks in __yo_io_wait (runtime-core.yo's wait condition),
  // and that kevent() submits and reaps exactly what this one would have — in
  // the same syscall, and without the empty-scan cost when nothing is ready
  // yet. A ping-pong's every step is that shape: the one woken task sends and
  // parks, and the peer's event is what the next wait returns at once.
  //
  // A poll in a BUSY step (tasks still queued) enters the kernel only every
  // __YO_KQ_BUSY_POLL_INTERVAL such polls: a busy step is almost always a
  // cascade of completions that needs no I/O (a std wrapper's future waking
  // its caller, which runs next step), and the loop enters the kernel anyway
  // as soon as the queue drains. The interval bounds how late a CPU-bound
  // loop (a fan-out, a yield loop) sees ready I/O — tokio's event_interval,
  // same value. Each such probe was ~0.3 us on a loop that pays ~2 of them
  // per hop of a std TcpStream ping-pong.
  bool next_step_waits = !__yo_thread_async_queue.head && !__yo_async_has_pending_yield()
      && !__yo_async_has_xwake();
  if (__yo_io_initialized && __yo_kq_kernel_work() && !next_step_waits
      && ++__yo_kq_busy_polls >= __YO_KQ_BUSY_POLL_INTERVAL) {
    struct timespec ts = {0, 0};
    processed = __yo_kq_drive(&ts);
  }
  processed += __yo_timer_expire();
  if (processed > 0) {
    ASYNC_DEBUG("[Io] Polled %d completions\n", processed);
  }
  return processed + __yo_poll_and_fs_event_tick();
}

// Wait for at least one I/O completion (blocking)
static int __yo_io_wait(void) {
  if (__yo_pending_io_count == 0 && __yo_active_watch_count == 0
      && !__yo_async_has_blocking_inflight() && !__yo_async_foreign_wake_possible()) {
    // Nothing can complete and nothing can wake the loop: submit what is
    // queued (registration bumps __yo_pending_io_count, so this is normally
    // a no-op) and return.
    if (__yo_kq_n_changes > 0) __yo_kq_flush_changes();
    return 0;
  }
  // With no I/O outstanding but a blocking call running on another thread, the
  // kevent() below is a wait on the EVFILT_USER wakeup channel alone — which
  // is exactly what the loop should be doing rather than spinning.
  //
  // The wait is bounded only by what needs the loop at a known time: the
  // earliest timer and the earliest watch deadline. It used to be a fixed
  // 100 ms (and a 10 ms nanosleep for a loop with only watches), which woke an
  // idle process ten times a second and delayed a watch by up to 100 ms.
  uint64_t due = __yo_watch_next_due_ns();
  if (__yo_timer_count > 0 && __yo_timers[0]->deadline_ns < due) due = __yo_timers[0]->deadline_ns;
  //
  // The clock is read only when an answer needs it: a finite deadline to turn
  // into a span, or a cold wait whose latency decides whether the loop turns
  // hot. A hot loop with no deadline reads it never (two clock reads were
  // ~15 ns of a ~750 ns socketpair echo hop).
  uint64_t now = (due != UINT64_MAX || !__yo_kq_hot) ? __yo_mono_ns() : 0;
  uint64_t span = (due == UINT64_MAX) ? UINT64_MAX : ((due > now) ? (due - now) : 0);
  if (__yo_kq_hot && span > __YO_KQ_HOT_WAIT_NS) span = __YO_KQ_HOT_WAIT_NS;
  struct timespec ts;
  const struct timespec* timeout = NULL;
  if (span != UINT64_MAX) {
    ts.tv_sec = (time_t)(span / 1000000000ull);
    ts.tv_nsec = (long)(span % 1000000000ull);
    timeout = &ts;
  }
  int processed = __yo_kq_drive(timeout);
  // Hot: this wait was answered within the hot window, so the next one is
  // likely to be too. A hot-bounded wait that timed out empty ends it, and the
  // loop's next wait is unbounded again. A wait bounded by the window (or
  // closer) that returned events was answered within it by construction, so
  // only a longer wait reads the clock again.
  __yo_kq_hot = processed > 0
      && (span <= __YO_KQ_HOT_WAIT_NS || (__yo_mono_ns() - now) < __YO_KQ_HOT_WAIT_NS);
  processed += __yo_timer_expire();
  // The loop drivers skip their 0-timeout __yo_io_poll in an iteration that
  // blocks here (runtime-core.yo), so this wait must tick the poll/fs-event
  // handles itself: without it a started watch was never serviced while any
  // other I/O was pending (issues/fixed/poll-and-fs-event-watches-starve-while-the-loop-waits.md).
  return processed + __yo_poll_and_fs_event_tick();
}

// Make a descriptor this runtime created non-blocking: one ioctl, where
// F_GETFL + F_SETFL was two syscalls.
static void __yo_kq_set_nonblocking(int fd) {
  int on = 1;
  (void)ioctl(fd, FIONBIO, &on);
}

// A future that is complete at creation.
static __yo_io_future_t* __yo_kq_done_future(int32_t result) {
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  future->header.ref_count = 1;
  future->result = result;
  atomic_init(&future->state, -1);
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  return future;
}

// A future for an operation that is about to park.
static __yo_io_future_t* __yo_kq_new_future(void) {
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  future->header.ref_count = 1;
  atomic_init(&future->state, 0);
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  return future;
}

// Park a would-block op, or fail it when the slot table cannot grow.
static __yo_io_pending_op_t* __yo_kq_park_or_fail(__yo_io_op_type op, __yo_io_future_t* future,
                                                  int fd, int16_t filter) {
  __yo_io_pending_op_t* p = __yo_kq_park(op, future, fd, filter);
  if (!p) {
    future->result = -ENOMEM;
    atomic_store(&future->state, -1);
  }
  return p;
}

// Read. Regular files (and anything else that seeks) complete synchronously
// with pread: fast, backed by the unified buffer cache. pread answers ESPIPE
// for a pipe, socket or FIFO and ENXIO for a tty, which then take the
// non-blocking read and park on EVFILT_READ. This used to fstat every read
// first to choose (two syscalls for every file read).
static __yo_io_future_t* __yo_async_read_start(int32_t fd, void* buffer, uint32_t size, uint64_t offset) {
  __yo_io_init();
  if (!__yo_kq_dir_busy(fd, 0)) {
    ssize_t r;
    if (offset != UINT64_MAX) {
      r = pread(fd, buffer, size, (off_t)offset);
      if (r >= 0 || (errno != ESPIPE && errno != ENXIO)) {
        return __yo_kq_done_future((r < 0) ? -errno : (int32_t)r);
      }
    }
    r = read(fd, buffer, size);
    if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
      return __yo_kq_done_future((r < 0) ? -errno : (int32_t)r);
    }
  }
  __yo_io_future_t* future = __yo_kq_new_future();
  __yo_io_pending_op_t* p = __yo_kq_park_or_fail(__YO_IO_OP_READ, future, fd, EVFILT_READ);
  if (p) {
    p->read.fd = fd;
    p->read.buf = buffer;
    p->read.size = size;
  }
  ASYNC_DEBUG("[Io] Started async read: fd=%d size=%u offset=%llu (pending=%zu)\n",
              fd, size, (unsigned long long)offset, __yo_pending_io_count);
  return future;
}

// Write. An O_APPEND descriptor writes at end-of-file whatever offset is
// supplied: macOS pwrite honors the offset even there (unlike Linux), so
// those take write(), as does offset UINT64_MAX (the descriptor's own
// position; see __yo_sync_write). Everything else is a positioned pwrite, and a
// non-seekable descriptor (ESPIPE; a tty's ENXIO) the non-blocking write that
// parks on EVFILT_WRITE. F_GETFL + pwrite replaces fstat + F_GETFL + pwrite.
static __yo_io_future_t* __yo_async_write_start(int32_t fd, const void* buffer, uint32_t size, uint64_t offset) {
  __yo_io_init();
  if (!__yo_kq_dir_busy(fd, 1)) {
    int fl = fcntl(fd, F_GETFL);
    if (fl < 0) {
      return __yo_kq_done_future(-errno);
    }
    ssize_t w;
    if ((fl & O_APPEND) || offset == UINT64_MAX) {
      w = write(fd, buffer, size);
    } else {
      w = pwrite(fd, buffer, size, (off_t)offset);
      if (w < 0 && (errno == ESPIPE || errno == ENXIO)) {
        w = write(fd, buffer, size);
      }
    }
    if (w >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
      return __yo_kq_done_future((w < 0) ? -errno : (int32_t)w);
    }
  }
  __yo_io_future_t* future = __yo_kq_new_future();
  __yo_io_pending_op_t* p = __yo_kq_park_or_fail(__YO_IO_OP_WRITE, future, fd, EVFILT_WRITE);
  if (p) {
    p->write.fd = fd;
    p->write.buf = buffer;
    p->write.size = size;
  }
  ASYNC_DEBUG("[Io] Started async write: fd=%d size=%u offset=%llu (pending=%zu)\n",
              fd, size, (unsigned long long)offset, __yo_pending_io_count);
  return future;
}
// Async openat - synchronous open wrapped in immediately-completed future
static __yo_io_future_t* __yo_async_openat_start(int32_t dirfd, const char* path, int32_t flags, int32_t mode) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  // Perform synchronous open
  int fd;
  if (dirfd == AT_FDCWD) {
    fd = open(path, flags, mode);
  } else {
    fd = openat(dirfd, path, flags, mode);
  }
  
  if (fd < 0) {
    future->result = -errno;
  } else {
    future->result = fd;
  }
  
  // Mark as immediately completed
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] openat completed: path=%s result=%d\n", path, future->result);
  
  return future;
}

// Async close
static __yo_io_future_t* __yo_async_close_start(int32_t fd) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);

  // Fail (and wake) anything still registered on this descriptor before it
  // goes away — see __yo_kq_drop_fd.
  __yo_kq_drop_fd(fd);
  int result = close(fd);
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] close completed: fd=%d result=%d\n", fd, future->result);
  
  return future;
}

// Async stat - uses synchronous fstatat on macOS
static __yo_io_future_t* __yo_async_statx_start(int32_t dirfd, const char* path, int32_t flags, uint32_t mask, void* statxbuf) {
  __yo_io_init();
  (void)mask;  // Unused on macOS
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  // On macOS, we use fstatat instead of statx
  // The statxbuf is actually a struct stat on macOS
  int at_flags = 0;
  if (flags & AT_SYMLINK_NOFOLLOW) {
    at_flags |= AT_SYMLINK_NOFOLLOW;
  }
  
  int result;
  if (dirfd == AT_FDCWD) {
    if (at_flags & AT_SYMLINK_NOFOLLOW) {
      result = lstat(path, (struct stat*)statxbuf);
    } else {
      result = stat(path, (struct stat*)statxbuf);
    }
  } else {
    result = fstatat(dirfd, path, (struct stat*)statxbuf, at_flags);
  }
  
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] stat completed: path=%s result=%d\n", path, future->result);
  
  return future;
}

// Async mkdirat
static __yo_io_future_t* __yo_async_mkdirat_start(int32_t dirfd, const char* path, int32_t mode) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result;
  if (dirfd == AT_FDCWD) {
    result = mkdir(path, (mode_t)mode);
  } else {
    result = mkdirat(dirfd, path, (mode_t)mode);
  }
  
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] mkdirat completed: path=%s result=%d\n", path, future->result);
  
  return future;
}

// Async unlinkat
static __yo_io_future_t* __yo_async_unlinkat_start(int32_t dirfd, const char* path, int32_t flags) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result;
  if (dirfd == AT_FDCWD) {
    if (flags & AT_REMOVEDIR) {
      result = rmdir(path);
    } else {
      result = unlink(path);
    }
  } else {
    result = unlinkat(dirfd, path, flags);
  }
  
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] unlinkat completed: path=%s result=%d\n", path, future->result);
  
  return future;
}

// Async renameat
static __yo_io_future_t* __yo_async_renameat_start(int32_t olddirfd, const char* oldpath, int32_t newdirfd, const char* newpath) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result;
  if (olddirfd == AT_FDCWD && newdirfd == AT_FDCWD) {
    result = rename(oldpath, newpath);
  } else {
    result = renameat(olddirfd, oldpath, newdirfd, newpath);
  }
  
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] renameat completed: %s -> %s result=%d\n", oldpath, newpath, future->result);
  
  return future;
}

// Async symlinkat
static __yo_io_future_t* __yo_async_symlinkat_start(const char* target, int32_t newdirfd, const char* linkpath) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result;
  if (newdirfd == AT_FDCWD) {
    result = symlink(target, linkpath);
  } else {
    result = symlinkat(target, newdirfd, linkpath);
  }
  
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] symlinkat completed: %s -> %s result=%d\n", target, linkpath, future->result);
  
  return future;
}

// Async linkat
static __yo_io_future_t* __yo_async_linkat_start(int32_t olddirfd, const char* oldpath, int32_t newdirfd, const char* newpath, int32_t flags) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result;
  if (olddirfd == AT_FDCWD && newdirfd == AT_FDCWD) {
    result = link(oldpath, newpath);
  } else {
    result = linkat(olddirfd, oldpath, newdirfd, newpath, flags);
  }
  
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] linkat completed: %s -> %s result=%d\n", oldpath, newpath, future->result);
  
  return future;
}

// Async fsync
static __yo_io_future_t* __yo_async_fsync_start(int32_t fd) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result = fsync(fd);
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] fsync completed: fd=%d result=%d\n", fd, future->result);
  
  return future;
}

// Async fdatasync - macOS doesn't have fdatasync, use fsync
static __yo_io_future_t* __yo_async_fdatasync_start(int32_t fd) {
  // macOS: fdatasync is not available, fall back to fsync
  // F_FULLFSYNC is even stronger than fsync on macOS
  return __yo_async_fsync_start(fd);
}

// Async ftruncate
static __yo_io_future_t* __yo_async_ftruncate_start(int32_t fd, int64_t length) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result = ftruncate(fd, (off_t)length);
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] ftruncate completed: fd=%d length=%lld result=%d\n",
              fd, (long long)length, future->result);
  
  return future;
}

// ============================================================================
// Socket Operations (macOS)
// ============================================================================
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/un.h>

// ============================================================================
// Socket Operations (macOS)
// ============================================================================
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/un.h>

// Async socket - create socket (non-blocking for async kqueue operations)
static __yo_io_future_t* __yo_async_socket_start(int32_t domain, int32_t type, int32_t protocol) {
  __yo_io_init();
  int result = socket(domain, type, protocol);
  if (result >= 0) __yo_kq_set_nonblocking(result);
  ASYNC_DEBUG("[Io] socket completed: domain=%d type=%d protocol=%d result=%d\n",
              domain, type, protocol, result);
  return __yo_kq_done_future((result < 0) ? -errno : result);
}

// Async bind - bind socket to address
static __yo_io_future_t* __yo_async_bind_start(int32_t sockfd, const void* addr, uint32_t addrlen) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result = bind(sockfd, (const struct sockaddr*)addr, (socklen_t)addrlen);
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] bind completed: sockfd=%d result=%d\n", sockfd, future->result);
  
  return future;
}

// Async listen - mark socket as listening
static __yo_io_future_t* __yo_async_listen_start(int32_t sockfd, int32_t backlog) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result = listen(sockfd, backlog);
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] listen completed: sockfd=%d backlog=%d result=%d\n", sockfd, backlog, future->result);
  
  return future;
}

// Async accept - accept incoming connection using kqueue for true async. The
// accepted socket is made non-blocking like every socket this runtime creates
// (macOS accept inherits the listener's O_NONBLOCK, but a listener created
// elsewhere may be blocking).
static __yo_io_future_t* __yo_async_accept_start(int32_t sockfd, void* addr, uint32_t* addrlen) {
  __yo_io_init();
  if (!__yo_kq_dir_busy(sockfd, 0)) {
    int r = accept(sockfd, (struct sockaddr*)addr, (socklen_t*)addrlen);
    if (r >= 0) {
      __yo_kq_set_nonblocking(r);
      return __yo_kq_done_future(r);
    }
    if (errno != EAGAIN && errno != EWOULDBLOCK) {
      return __yo_kq_done_future(-errno);
    }
  }
  __yo_io_future_t* future = __yo_kq_new_future();
  __yo_io_pending_op_t* p = __yo_kq_park_or_fail(__YO_IO_OP_ACCEPT, future, sockfd, EVFILT_READ);
  if (p) {
    p->accept.fd = sockfd;
    p->accept.addr = addr;
    p->accept.addrlen = addrlen;
  }
  ASYNC_DEBUG("[Io] accept waiting via kqueue: sockfd=%d\n", sockfd);
  return future;
}

// Async connect - connect to remote address using kqueue for true async
static __yo_io_future_t* __yo_async_connect_start(int32_t sockfd, const void* addr, uint32_t addrlen) {
  __yo_io_init();
  int result = connect(sockfd, (const struct sockaddr*)addr, (socklen_t)addrlen);
  if (result == 0) {
    return __yo_kq_done_future(0);
  }
  if (errno != EINPROGRESS) {
    return __yo_kq_done_future(-errno);
  }
  // Connection in progress — wait for writable via kqueue
  __yo_io_future_t* future = __yo_kq_new_future();
  __yo_io_pending_op_t* p = __yo_kq_park_or_fail(__YO_IO_OP_CONNECT, future, sockfd, EVFILT_WRITE);
  if (p) p->connect.fd = sockfd;
  ASYNC_DEBUG("[Io] connect waiting via kqueue: sockfd=%d\n", sockfd);
  return future;
}

// Stream write: write(2) on a connected stream socket that std/net owns.
// std makes its sockets non-blocking and sets SO_NOSIGPIPE on them when it
// creates them, so write() can neither block the loop nor raise SIGPIPE, and
// it is the cheaper entry point: 1.40 us a call against 1.46-1.51 us for
// send(2) on TCP loopback (plans/reference/MACOS_ASYNC_IO_PERFORMANCE.md).
// That precondition is the caller's; __yo_async_send_start is the op for a
// socket nobody configured. A would-block write parks as a WRITE, which
// retries with write() too, behind any write already parked on the socket.
static __yo_io_future_t* __yo_async_stream_write_start(int32_t sockfd, const void* buf, size_t len) {
  __yo_io_init();
  uint32_t size = (len > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)len;
  if (!__yo_kq_dir_busy(sockfd, 1)) {
    ssize_t r = write(sockfd, buf, (size_t)size);
    if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
      return __yo_kq_done_future((r < 0) ? -errno : (int32_t)r);
    }
  }
  __yo_io_future_t* future = __yo_kq_new_future();
  __yo_io_pending_op_t* p = __yo_kq_park_or_fail(__YO_IO_OP_WRITE, future, sockfd, EVFILT_WRITE);
  if (p) {
    p->write.fd = sockfd;
    p->write.buf = buf;
    p->write.size = size;
  }
  return future;
}

// Async send - send data on socket using kqueue for true async. Inline first,
// unless a send is already parked on the socket: that one is owed the buffer
// space first.
static __yo_io_future_t* __yo_async_send_start(int32_t sockfd, const void* buf, size_t len, int32_t flags) {
  __yo_io_init();
  if (!__yo_kq_dir_busy(sockfd, 1)) {
    ssize_t r = send(sockfd, buf, len, flags | MSG_DONTWAIT);
    if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
      return __yo_kq_done_future((r < 0) ? -errno : (int32_t)r);
    }
  }
  __yo_io_future_t* future = __yo_kq_new_future();
  __yo_io_pending_op_t* p = __yo_kq_park_or_fail(__YO_IO_OP_SEND, future, sockfd, EVFILT_WRITE);
  if (p) {
    p->send.fd = sockfd;
    p->send.buf = buf;
    p->send.len = len;
    p->send.flags = flags;
  }
  ASYNC_DEBUG("[Io] send waiting via kqueue: sockfd=%d\n", sockfd);
  return future;
}

// Async recv - receive data from socket using kqueue for true async. Inline
// first, unless a recv is already parked on the socket (it is owed the first
// bytes: issues/fixed/macos-an-inline-recv-overtakes-a-parked-recv.md) or the
// socket's last inline recv would have blocked (the recv-parks hint: the
// armed knote reports data that is already there, so parking directly misses
// nothing and saves the doomed syscall).
static __yo_io_future_t* __yo_async_recv_start(int32_t sockfd, void* buf, size_t len, int32_t flags) {
  __yo_io_init();
  __yo_kq_slot_t* hint = __yo_kq_slot(sockfd);
  if (!(hint && (hint->dir[0] || hint->recv_parks))) {
    ssize_t r = recv(sockfd, buf, len, flags | MSG_DONTWAIT);
    if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
      return __yo_kq_done_future((r < 0) ? -errno : (int32_t)r);
    }
    __yo_kq_slot_t* slot = __yo_kq_slot_grow(sockfd);
    if (slot) slot->recv_parks = true;
  }
  __yo_io_future_t* future = __yo_kq_new_future();
  __yo_io_pending_op_t* p = __yo_kq_park_or_fail(__YO_IO_OP_RECV, future, sockfd, EVFILT_READ);
  if (p) {
    p->recv.fd = sockfd;
    p->recv.buf = buf;
    p->recv.len = len;
    p->recv.flags = flags;
  }
  ASYNC_DEBUG("[Io] recv waiting via kqueue: sockfd=%d\n", sockfd);
  return future;
}

// Async sendto - send data to specific address (UDP) using kqueue for true async
static __yo_io_future_t* __yo_async_sendto_start(int32_t sockfd, const void* buf, size_t len, int32_t flags,
                                                const void* dest_addr, uint32_t addrlen) {
  __yo_io_init();
  if (!__yo_kq_dir_busy(sockfd, 1)) {
    ssize_t r = sendto(sockfd, buf, len, flags | MSG_DONTWAIT, (const struct sockaddr*)dest_addr, (socklen_t)addrlen);
    if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
      return __yo_kq_done_future((r < 0) ? -errno : (int32_t)r);
    }
  }
  __yo_io_future_t* future = __yo_kq_new_future();
  __yo_io_pending_op_t* p = __yo_kq_park_or_fail(__YO_IO_OP_SENDTO, future, sockfd, EVFILT_WRITE);
  if (p) {
    p->sendto.fd = sockfd;
    p->sendto.buf = buf;
    p->sendto.len = len;
    p->sendto.flags = flags;
    p->sendto.addr = dest_addr;
    p->sendto.addrlen = addrlen;
  }
  ASYNC_DEBUG("[Io] sendto waiting via kqueue: sockfd=%d\n", sockfd);
  return future;
}

// Async recvfrom - receive data with source address (UDP) using kqueue for true async
static __yo_io_future_t* __yo_async_recvfrom_start(int32_t sockfd, void* buf, size_t len, int32_t flags,
                                                  void* src_addr, uint32_t* addrlen) {
  __yo_io_init();
  if (!__yo_kq_dir_busy(sockfd, 0)) {
    ssize_t r = recvfrom(sockfd, buf, len, flags | MSG_DONTWAIT, (struct sockaddr*)src_addr, (socklen_t*)addrlen);
    if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
      return __yo_kq_done_future((r < 0) ? -errno : (int32_t)r);
    }
  }
  __yo_io_future_t* future = __yo_kq_new_future();
  __yo_io_pending_op_t* p = __yo_kq_park_or_fail(__YO_IO_OP_RECVFROM, future, sockfd, EVFILT_READ);
  if (p) {
    p->recvfrom.fd = sockfd;
    p->recvfrom.buf = buf;
    p->recvfrom.len = len;
    p->recvfrom.flags = flags;
    p->recvfrom.addr = src_addr;
    p->recvfrom.addrlen = addrlen;
  }
  ASYNC_DEBUG("[Io] recvfrom waiting via kqueue: sockfd=%d\n", sockfd);
  return future;
}

// Async shutdown - shutdown socket
static __yo_io_future_t* __yo_async_shutdown_start(int32_t sockfd, int32_t how) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result = shutdown(sockfd, how);
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] shutdown completed: sockfd=%d how=%d result=%d\n", sockfd, how, future->result);
  
  return future;
}

// Async setsockopt - set socket option
static __yo_io_future_t* __yo_async_setsockopt_start(int32_t sockfd, int32_t level, int32_t optname,
                                                    const void* optval, uint32_t optlen) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result = setsockopt(sockfd, level, optname, optval, (socklen_t)optlen);
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] setsockopt completed: sockfd=%d level=%d optname=%d result=%d\n",
              sockfd, level, optname, future->result);
  
  return future;
}

// Async getsockopt - get socket option
static __yo_io_future_t* __yo_async_getsockopt_start(int32_t sockfd, int32_t level, int32_t optname,
                                                    void* optval, uint32_t* optlen) {
  __yo_io_init();
  
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result = getsockopt(sockfd, level, optname, optval, (socklen_t*)optlen);
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  ASYNC_DEBUG("[Io] getsockopt completed: sockfd=%d level=%d optname=%d result=%d\n",
              sockfd, level, optname, future->result);
  
  return future;
}



// ============================================================================
// Timer Operations (macOS - the runtime's timer heap)
// ============================================================================

// Async sleep. A sleep is a node in the thread's timer heap
// (runtime-io-macos.yo, __yo_timer_arm), whose earliest deadline bounds the
// loop's blocking kevent(): arming and cancelling it cost no syscall. It was
// an EVFILT_TIMER knote — one kevent() to add it and one more to EV_DELETE it
// when a std/async timeout's deadline lost the race. Completes with 8, the
// timer contract. The future owns no resource.
// The in-place IoVTable entry (`sleep(ctx, op, ms)`, AFA-8) and the cell
// shape, as on Linux.
static void __yo_async_sleep_op(__yo_io_future_t* future, uint64_t milliseconds) {
  __yo_io_init();
  __yo_io_op_init(future);

  __yo_timer_arm(future, milliseconds);

  ASYNC_DEBUG("[TIMER] Started async sleep: %llu ms (pending=%zu)\n",
              (unsigned long long)milliseconds, __yo_pending_io_count);
}
static __yo_io_future_t* __yo_async_sleep_start(uint64_t milliseconds) {
  __yo_io_future_t* future = __yo_io_cell_new();
  __yo_async_sleep_op(future, milliseconds);
  return future;
}


// ============================================================================
// Directory Scanning Operations
// ============================================================================

static __yo_io_future_t* __yo_async_scandir_start(int32_t dirfd, const char* path) {
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int fd;
  if (dirfd == AT_FDCWD) {
    fd = open(path, O_RDONLY | O_DIRECTORY);
  } else {
    fd = openat(dirfd, path, O_RDONLY | O_DIRECTORY);
  }
  
  future->result = (fd < 0) ? -errno : fd;
  atomic_init(&future->state, -1);
  
  return future;
}

static __yo_io_future_t* __yo_async_opendir_start(const char* path) {
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  DIR* dir = opendir(path);
  future->result = dir ? (int32_t)(intptr_t)dir : -errno;
  atomic_init(&future->state, -1);
  
  return future;
}

static __yo_io_future_t* __yo_async_readdir_start(void* dir, void* entries, size_t max_entries) {
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  (void)entries;
  (void)max_entries;
  
  struct dirent* entry = readdir((DIR*)dir);
  if (entry) {
    future->result = 1;
  } else {
    future->result = 0;
  }
  atomic_init(&future->state, -1);
  
  return future;
}

static __yo_io_future_t* __yo_async_closedir_start(void* dir) {
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int result = closedir((DIR*)dir);
  future->result = (result < 0) ? -errno : 0;
  atomic_init(&future->state, -1);
  
  return future;
}

static size_t __yo_dirent_size(void) {
  return sizeof(struct dirent);
}

static uint16_t __yo_dirent_reclen(void* entry) {
  return (uint16_t)((struct dirent*)entry)->d_reclen;
}

static uint64_t __yo_dirent_ino(void* entry) {
  return (uint64_t)((struct dirent*)entry)->d_ino;
}


// macOS doesn't have getdents; emulate with readdir. The DIR* must PERSIST
// across calls for the same fd: readdir buffers ahead (advancing the offset
// the dup()'d fd SHARES with the caller's fd), so re-opening on the next
// call resumes from the already-consumed offset and every entry that did
// not fit the caller's first buffer is silently lost — read_dir truncated
// any directory larger than one buffer. Same per-fd-state design as the
// Windows FindFirstFile emulation (__yo_win_get_dir_state). Single-threaded
// event loop — no locking (see AGENTS.md, async threading model).
typedef struct __yo_getdents_stream {
  int fd;
  DIR* dir;
  struct __yo_getdents_stream* next;
} __yo_getdents_stream_t;
static _Thread_local __yo_getdents_stream_t* __yo_getdents_streams = NULL;

static __yo_io_future_t* __yo_async_getdents_start(int32_t fd, void* buf, uint32_t buf_size) {
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));

  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);

  __yo_getdents_stream_t* stream = __yo_getdents_streams;
  while (stream && stream->fd != fd) stream = stream->next;
  DIR* dir;
  if (stream) {
    dir = stream->dir;
  } else {
    int dup_fd = dup(fd);
    if (dup_fd < 0) {
      future->result = -errno;
      atomic_init(&future->state, -1);
      return future;
    }
    dir = fdopendir(dup_fd);
    if (!dir) {
      int err = errno;
      close(dup_fd);
      future->result = -err;
      atomic_init(&future->state, -1);
      return future;
    }
    stream = (__yo_getdents_stream_t*)__yo_rc_alloc(sizeof(__yo_getdents_stream_t));
    stream->fd = fd;
    stream->dir = dir;
    stream->next = __yo_getdents_streams;
    __yo_getdents_streams = stream;
  }

  int dir_fd = dirfd(dir);
  size_t total = 0;
  long last_pos = telldir(dir);
  struct dirent* entry = NULL;
  int reached_end = 1;

  while ((entry = readdir(dir)) != NULL) {
    size_t reclen = (size_t)entry->d_reclen;
    if (entry->d_type == DT_UNKNOWN) {
      struct stat st;
      if (dir_fd >= 0 && fstatat(dir_fd, entry->d_name, &st, AT_SYMLINK_NOFOLLOW) == 0) {
        if (S_ISDIR(st.st_mode)) {
          entry->d_type = DT_DIR;
        } else if (S_ISREG(st.st_mode)) {
          entry->d_type = DT_REG;
        } else if (S_ISLNK(st.st_mode)) {
          entry->d_type = DT_LNK;
        } else if (S_ISCHR(st.st_mode)) {
          entry->d_type = DT_CHR;
        } else if (S_ISBLK(st.st_mode)) {
          entry->d_type = DT_BLK;
        } else if (S_ISFIFO(st.st_mode)) {
          entry->d_type = DT_FIFO;
        } else if (S_ISSOCK(st.st_mode)) {
          entry->d_type = DT_SOCK;
        } else {
          entry->d_type = DT_UNKNOWN;
        }
      }
    }
    if (total + reclen > (size_t)buf_size) {
      seekdir(dir, last_pos);
      reached_end = 0;
      break;
    }
    memcpy((char*)buf + total, entry, reclen);
    total += reclen;
    last_pos = telldir(dir);
  }

  if (reached_end) {
    // Exhausted: drop the stream. A further call re-opens at the shared fd
    // offset, which readdir has consumed to the end, and returns 0.
    __yo_getdents_stream_t** link = &__yo_getdents_streams;
    while (*link && *link != stream) link = &(*link)->next;
    if (*link) *link = stream->next;
    closedir(dir);  // closes dup_fd
    __yo_free(stream);
  }
  future->result = (int32_t)total;
  atomic_init(&future->state, -1);

  return future;
}


// ============================================================================
// DNS Operations
// ============================================================================
#include <netdb.h>

// A resolver failure resolves to one stable negative code, the same on every
// platform: -(4096 + kind). EAI_* values differ per platform (Linux's are
// negative and collide with errno; macOS's are small positives; Windows's are
// WSA codes), so std could not classify the raw value it used to get. The
// range sits above every errno, so it never reads as one. Kinds: 1 not found,
// 2 try again, 3 permanent failure, 4 out of memory, 5 anything else.
// std/sys/dns.yo names them (DNS_ERR_*); std/net/dns maps them to DnsError
// (plans/archive/ASYNC_IO_API_AUDIT.md A4,
// issues/fixed/stddoc-io-dns-lookup-discards-the-gai-error-code.md).
static int32_t __yo_gai_to_result(int ret) {
  if (ret == 0) return 0;
  int kind = 5;
  if (ret == EAI_NONAME) kind = 1;
#ifdef EAI_NODATA
  else if (ret == EAI_NODATA) kind = 1;
#endif
#ifdef EAI_ADDRFAMILY
  else if (ret == EAI_ADDRFAMILY) kind = 1;
#endif
  else if (ret == EAI_AGAIN) kind = 2;
  else if (ret == EAI_FAIL) kind = 3;
  else if (ret == EAI_MEMORY) kind = 4;
  return -(4096 + kind);
}

static __yo_io_future_t* __yo_async_getaddrinfo_start(const uint8_t* node, const uint8_t* service,
                                                     const uint8_t* hints, uint8_t** result) {
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  struct addrinfo* res = NULL;
  int ret = getaddrinfo((const char*)node, (const char*)service, (const struct addrinfo*)hints, &res);
  
  if (ret == 0) {
    *result = (uint8_t*)res;
  }
  future->result = __yo_gai_to_result(ret);
  atomic_init(&future->state, -1);
  
  return future;
}

static __yo_io_future_t* __yo_async_getnameinfo_start(const uint8_t* addr, uint32_t addrlen,
                                                     uint8_t* host, size_t hostlen,
                                                     uint8_t* service, size_t servlen, int32_t flags) {
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));
  
  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);
  
  int ret = getnameinfo((const struct sockaddr*)addr, (socklen_t)addrlen,
                        (char*)host, (socklen_t)hostlen, (char*)service, (socklen_t)servlen, flags);
  future->result = __yo_gai_to_result(ret);
  atomic_init(&future->state, -1);
  
  return future;
}

static void __yo_freeaddrinfo(uint8_t* res) {
  if (res) freeaddrinfo((struct addrinfo*)res);
}

static size_t __yo_addrinfo_size(void) {
  return sizeof(struct addrinfo);
}

static int32_t __yo_addrinfo_flags(uint8_t* ai) {
  return ((struct addrinfo*)ai)->ai_flags;
}

static int32_t __yo_addrinfo_family(uint8_t* ai) {
  return ((struct addrinfo*)ai)->ai_family;
}

static int32_t __yo_addrinfo_socktype(uint8_t* ai) {
  return ((struct addrinfo*)ai)->ai_socktype;
}

static int32_t __yo_addrinfo_protocol(uint8_t* ai) {
  return ((struct addrinfo*)ai)->ai_protocol;
}

static uint32_t __yo_addrinfo_addrlen(uint8_t* ai) {
  return (uint32_t)((struct addrinfo*)ai)->ai_addrlen;
}

static uint8_t* __yo_addrinfo_addr(uint8_t* ai) {
  return (uint8_t*)((struct addrinfo*)ai)->ai_addr;
}

static uint8_t* __yo_addrinfo_canonname(uint8_t* ai) {
  return (uint8_t*)((struct addrinfo*)ai)->ai_canonname;
}

static uint8_t* __yo_addrinfo_next(uint8_t* ai) {
  return (uint8_t*)((struct addrinfo*)ai)->ai_next;
}


// ============================================================================
// Process Operations
// ============================================================================
#include <spawn.h>
#include <sys/wait.h>

// posix_spawn_file_actions_addchdir_np: macOS 10.15+, glibc 2.29+, musl 1.2.5+.
// Declared weak so a libc without it still links; the call site checks the
// address and reports ENOSYS instead of silently spawning in the wrong cwd.
#if !defined(__APPLE__)
extern int posix_spawn_file_actions_addchdir_np(posix_spawn_file_actions_t*, const char*) __attribute__((weak));
#endif

// The spawn shim, with a working directory for the child (NULL = inherit the
// parent's). std/sys/process's  spawn  and  spawn_cwd  both call it.
static __yo_io_future_t* __yo_async_spawn_start_cwd(const uint8_t* file, uint8_t** argv, uint8_t** envp,
                                                  int32_t stdin_fd, int32_t stdout_fd, int32_t stderr_fd,
                                                  const uint8_t* cwd) {
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));

  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);

  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);

  if (cwd) {
#if !defined(__APPLE__)
    if (!posix_spawn_file_actions_addchdir_np) {
      posix_spawn_file_actions_destroy(&actions);
      future->result = -ENOSYS;
      atomic_init(&future->state, -1);
      return future;
    }
#endif
    int cd = posix_spawn_file_actions_addchdir_np(&actions, (const char*)cwd);
    if (cd != 0) {
      posix_spawn_file_actions_destroy(&actions);
      future->result = -cd;
      atomic_init(&future->state, -1);
      return future;
    }
  }

  if (stdin_fd >= 0) {
    posix_spawn_file_actions_adddup2(&actions, stdin_fd, 0);
    if (stdin_fd != 0) posix_spawn_file_actions_addclose(&actions, stdin_fd);
  }
  if (stdout_fd >= 0) {
    posix_spawn_file_actions_adddup2(&actions, stdout_fd, 1);
    if (stdout_fd != 1) posix_spawn_file_actions_addclose(&actions, stdout_fd);
  }
  if (stderr_fd >= 0) {
    posix_spawn_file_actions_adddup2(&actions, stderr_fd, 2);
    if (stderr_fd != 2) posix_spawn_file_actions_addclose(&actions, stderr_fd);
  }

  pid_t pid = 0;
  char* const* envp_actual = envp ? (char* const*)envp : environ;
  int result = posix_spawnp(&pid, (const char*)file, &actions, NULL, (char* const*)argv, envp_actual);
  posix_spawn_file_actions_destroy(&actions);

  if (result != 0) {
    future->result = -result;
  } else {
    future->result = (int32_t)pid;
  }
  atomic_init(&future->state, -1);

  return future;
}

static __yo_io_future_t* __yo_async_waitpid_start(int32_t pid, int32_t options) {
  __yo_io_future_t* future = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(future, 0, sizeof(__yo_io_future_t));

  future->header.ref_count = 1;
  atomic_init(&future->continuation_fn, NULL);
  atomic_init(&future->continuation_sm, NULL);

  int status = 0;
  pid_t result = waitpid((pid_t)pid, &status, options);
  if (result < 0) {
    future->result = -errno;
  } else if (result == 0) {
    // WNOHANG and child still running
    future->result = 0;
  } else {
    future->result = status;
  }
  atomic_init(&future->state, -1);

  return future;
}

static int32_t __yo_process_exit_status(int32_t status) {
  if (WIFEXITED(status)) {
    return (int32_t)WEXITSTATUS(status);
  }
  return -1;
}

static int32_t __yo_process_term_signal(int32_t status) {
  if (WIFSIGNALED(status)) {
    return (int32_t)WTERMSIG(status);
  }
  return 0;
}


// ============================================================================
// FS Event Operations
// ============================================================================

#include <poll.h>

#include <sys/event.h>

typedef struct __yo_fs_event_entry_s {
  char* name;
  int64_t mtime_sec;
  int64_t mtime_nsec;
  int64_t size;
  struct __yo_fs_event_entry_s* next;
} __yo_fs_event_entry_t;

typedef struct __yo_fs_event_s {
  int fd;
  int watch_fd;
  void (*callback)(uint8_t*, int32_t, uint8_t*);
  void* user_data;
  int active;
  char* path;
  int is_dir;
  int exists;
  int64_t mtime_sec;
  int64_t mtime_nsec;
  int64_t size;
  __yo_fs_event_entry_t* entries;
  // Vnode flags the watch set reported since the last service, and when the
  // handle next needs servicing without one (UINT64_MAX: only on an event).
  uint32_t vnode_flags;
  uint64_t next_scan_ns;
  struct __yo_fs_event_s* next;
} __yo_fs_event_t;

static _Thread_local __yo_fs_event_t* __yo_active_fs_events = NULL;

static void __yo_fs_event_free_entries(__yo_fs_event_entry_t* head) {
  while (head) {
    __yo_fs_event_entry_t* next = head->next;
    if (head->name) __yo_free(head->name);
    __yo_free(head);
    head = next;
  }
}

static __yo_fs_event_entry_t* __yo_fs_event_find_entry(__yo_fs_event_entry_t* head, const char* name) {
  while (head) {
    if (strcmp(head->name, name) == 0) {
      return head;
    }
    head = head->next;
  }
  return NULL;
}

static __yo_fs_event_entry_t* __yo_fs_event_snapshot_dir(const char* path, int* err_out) {
  *err_out = 0;
  DIR* dir = opendir(path);
  if (!dir) {
    *err_out = errno;
    return NULL;
  }

  __yo_fs_event_entry_t* head = NULL;
  struct dirent* ent = NULL;
  while ((ent = readdir(dir)) != NULL) {
    if ((strcmp(ent->d_name, ".") == 0) || (strcmp(ent->d_name, "..") == 0)) {
      continue;
    }

    size_t path_len = strlen(path);
    size_t name_len = strlen(ent->d_name);
    char* full_path = (char*)__yo_rc_alloc(path_len + 1 + name_len + 1);
    memcpy(full_path, path, path_len);
    full_path[path_len] = '/';
    memcpy(full_path + path_len + 1, ent->d_name, name_len + 1);

    struct stat st;
    if (stat(full_path, &st) == 0) {
      __yo_fs_event_entry_t* node = (__yo_fs_event_entry_t*)__yo_rc_alloc(sizeof(__yo_fs_event_entry_t));
      memset(node, 0, sizeof(__yo_fs_event_entry_t));
      node->name = (char*)__yo_rc_alloc(name_len + 1);
      memcpy(node->name, ent->d_name, name_len + 1);
      node->mtime_sec = (int64_t)st.st_mtimespec.tv_sec;
      node->mtime_nsec = (int64_t)st.st_mtimespec.tv_nsec;
      node->size = (int64_t)st.st_size;
      node->next = head;
      head = node;
    }

    __yo_free(full_path);
  }

  closedir(dir);
  return head;
}

// Directory watches: diff the entry snapshot and report EACH changed entry
// by name — created/removed → 1 (rename class), modified → 2 (change class)
// — through the callback, the way inotify and ReadDirectoryChangesW name
// their entries. Returns the number of callbacks made (0 when nothing
// changed); the directory itself vanishing is one nameless rename event.
// File watches: returns the event mask for the caller to report (no
// callback here).
static int __yo_fs_event_detect_snapshot_changes(__yo_fs_event_t* handle) {
  int __yo_event = 0;

  if (handle->is_dir) {
    int snap_err = 0;
    int emitted = 0;
    __yo_fs_event_entry_t* next_entries = __yo_fs_event_snapshot_dir(handle->path, &snap_err);
    if (snap_err != 0) {
      // The directory vanished. Report the deletion ONCE — keyed on
      // handle->exists like the file branch below — not on every tick the
      // opendir keeps failing, which turned a deleted watch into a rename
      // event every ~10 ms forever. Release the stale snapshot so a
      // recreated directory starts a clean diff (its entries report as
      // creations).
      if (snap_err == ENOENT) {
        if (handle->exists) {
          handle->exists = 0;
          __yo_fs_event_free_entries(handle->entries);
          handle->entries = NULL;
          if (handle->callback && handle->active) {
            handle->callback((uint8_t*)"", 1, handle->user_data);
            emitted++;
          }
        }
      }
      return emitted;
    }
    if (!handle->exists) {
      // The directory came back between ticks: report the recreation (the
      // rename class, like the file branch's reappear) and re-arm the
      // snapshot — the entries below diff against a clean slate, so a
      // recreated non-empty directory also reports its entries as created.
      handle->exists = 1;
      if (handle->callback && handle->active) {
        handle->callback((uint8_t*)"", 1, handle->user_data);
        emitted++;
      }
    }

    __yo_fs_event_entry_t* ne = next_entries;
    while (ne) {
      __yo_fs_event_entry_t* oe = __yo_fs_event_find_entry(handle->entries, ne->name);
      int ev = 0;
      if (!oe) {
        ev = 1;
      } else if ((oe->mtime_sec != ne->mtime_sec) ||
                 (oe->mtime_nsec != ne->mtime_nsec) ||
                 (oe->size != ne->size)) {
        ev = 2;
      }
      if (ev != 0 && handle->callback && handle->active) {
        handle->callback((uint8_t*)ne->name, ev, handle->user_data);
        emitted++;
      }
      ne = ne->next;
    }

    __yo_fs_event_entry_t* oe = handle->entries;
    while (oe) {
      if (!__yo_fs_event_find_entry(next_entries, oe->name)) {
        if (handle->callback && handle->active) {
          handle->callback((uint8_t*)oe->name, 1, handle->user_data);
          emitted++;
        }
      }
      oe = oe->next;
    }

    __yo_fs_event_free_entries(handle->entries);
    handle->entries = next_entries;
    return emitted;
  }

  struct stat st;
  if (stat(handle->path, &st) < 0) {
    if (errno == ENOENT && handle->exists) {
      handle->exists = 0;
      return 1;
    }
    return 0;
  }

  if (!handle->exists) {
    handle->exists = 1;
    handle->mtime_sec = (int64_t)st.st_mtimespec.tv_sec;
    handle->mtime_nsec = (int64_t)st.st_mtimespec.tv_nsec;
    handle->size = (int64_t)st.st_size;
    return 1;
  }

  if ((handle->mtime_sec != (int64_t)st.st_mtimespec.tv_sec) ||
      (handle->mtime_nsec != (int64_t)st.st_mtimespec.tv_nsec) ||
      (handle->size != (int64_t)st.st_size)) {
    handle->mtime_sec = (int64_t)st.st_mtimespec.tv_sec;
    handle->mtime_nsec = (int64_t)st.st_mtimespec.tv_nsec;
    handle->size = (int64_t)st.st_size;
    return 2;
  }

  return 0;
}

// A directory's vnode reports entries created, removed and renamed (NOTE_WRITE
// on the directory) but not a write INTO an existing entry, which only the
// snapshot diff sees. So a directory watch rescans on every vnode event and,
// between events, at most once per rescan interval: 50 ms, stretched to 20x
// the last scan's cost so that a huge directory costs at most ~5% of a core.
// A path that does not exist (a deleted file or directory being waited for) is
// looked for at the same interval. It used to rescan on EVERY loop pass — an
// opendir, a readdir and a stat per entry each time the loop turned — and
// every wait was capped at 100 ms to keep those passes coming.
#define __YO_FS_RESCAN_NS (50ull * 1000000ull)

static const unsigned int __yo_fs_vnode_fflags =
    NOTE_WRITE | NOTE_DELETE | NOTE_RENAME | NOTE_ATTRIB | NOTE_EXTEND;

// (Re)open the handle's descriptor on its path and add it to the watch set.
static int __yo_fs_event_arm(__yo_fs_event_t* handle) {
  handle->fd = open(handle->path, O_EVTONLY | O_CLOEXEC);
  if (handle->fd < 0) return -errno;
  int32_t rc = __yo_io_watch_vnode(handle->fd, __yo_fs_vnode_fflags);
  if (rc < 0) {
    close(handle->fd);
    handle->fd = -1;
    return rc;
  }
  return 0;
}

static void __yo_fs_event_schedule(__yo_fs_event_t* handle, uint64_t now, uint64_t cost) {
  if (handle->is_dir || handle->fd < 0) {
    uint64_t span = cost * 20;
    if (span < __YO_FS_RESCAN_NS) span = __YO_FS_RESCAN_NS;
    handle->next_scan_ns = now + span;
  } else {
    handle->next_scan_ns = UINT64_MAX;
  }
}

// Service one fs-event handle: the vnode flags the watch set reported (0 for
// a scheduled rescan) plus the snapshot diff. Directory: the diff reports each
// changed entry by name; the vnode's flags then only add a nameless event when
// the diff saw nothing (e.g. an attribute change on the directory itself).
// File: the diff returns the mask and the event is reported under the file's
// own name. Returns the number of callbacks made.
static int __yo_fs_event_service(__yo_fs_event_t* fse, uint32_t fflags) {
  int count = 0;
  int __yo_event = 0;
  int named = 0;
  uint64_t t0 = __yo_mono_ns();
  if (fse->is_dir) {
    named = __yo_fs_event_detect_snapshot_changes(fse);
    count += named;
  } else {
    __yo_event = __yo_fs_event_detect_snapshot_changes(fse);
  }
  if (fflags & (NOTE_DELETE | NOTE_RENAME)) {
    __yo_event |= 1;
  }
  if (fflags & (NOTE_WRITE | NOTE_ATTRIB | NOTE_EXTEND)) {
    __yo_event |= 2;
  }
  if (__yo_event != 0 && named == 0 && fse->callback && fse->active) {
    const char* own = "";
    if (!fse->is_dir && fse->path) {
      const char* slash = strrchr(fse->path, '/');
      own = slash ? slash + 1 : fse->path;
    }
    fse->callback((uint8_t*)own, __yo_event, fse->user_data);
    count++;
  }
  if (!fse->active) return count;  // the callback stopped the watch
  // The watched vnode was deleted or renamed away: its descriptor no longer
  // names the path. Watch whatever the path names now, or look for it at the
  // rescan interval until it comes back.
  if ((fflags & (NOTE_DELETE | NOTE_RENAME)) && fse->fd >= 0) {
    close(fse->fd);
    fse->fd = -1;
  }
  if (fse->fd < 0 && fse->exists) {
    (void)__yo_fs_event_arm(fse);
  }
  uint64_t now = __yo_mono_ns();
  __yo_fs_event_schedule(fse, now, now - t0);
  return count;
}


static void* __yo_fs_event_init(void) {
  __yo_fs_event_t* handle = (__yo_fs_event_t*)__yo_rc_alloc(sizeof(__yo_fs_event_t));
  memset(handle, 0, sizeof(__yo_fs_event_t));
  handle->fd = -1;
  handle->watch_fd = -1;
  handle->path = NULL;
  handle->entries = NULL;
  handle->next_scan_ns = UINT64_MAX;
  return handle;
}

static int32_t __yo_fs_event_start(void* h, const char* path, uint32_t flags, void* callback, void* user_data) {
  __yo_fs_event_t* handle = (__yo_fs_event_t*)h;
  if (!handle || !path || !callback) return -EINVAL;

  handle->path = (char*)__yo_rc_alloc(strlen(path) + 1);
  strcpy(handle->path, path);

  struct stat path_st;
  if (stat(path, &path_st) < 0) {
    int err = errno;
    __yo_free(handle->path);
    handle->path = NULL;
    return -err;
  }
  handle->is_dir = S_ISDIR(path_st.st_mode) ? 1 : 0;
  handle->exists = 1;
  handle->mtime_sec = (int64_t)path_st.st_mtimespec.tv_sec;
  handle->mtime_nsec = (int64_t)path_st.st_mtimespec.tv_nsec;
  handle->size = (int64_t)path_st.st_size;

  if (handle->is_dir) {
    int snap_err = 0;
    handle->entries = __yo_fs_event_snapshot_dir(path, &snap_err);
    if (snap_err != 0) {
      __yo_free(handle->path);
      handle->path = NULL;
      return -snap_err;
    }
  }

  int32_t rc = __yo_fs_event_arm(handle);
  if (rc < 0) {
    if (handle->entries) {
      __yo_fs_event_free_entries(handle->entries);
      handle->entries = NULL;
    }
    __yo_free(handle->path);
    handle->path = NULL;
    return rc;
  }

  handle->callback = (void (*)(uint8_t*, int32_t, uint8_t*))callback;
  handle->user_data = user_data;
  handle->active = 1;
  handle->vnode_flags = 0;
  __yo_fs_event_schedule(handle, __yo_mono_ns(), 0);

  handle->next = __yo_active_fs_events;
  __yo_active_fs_events = handle;
  __yo_active_watch_count++;
  return 0;
}



static int32_t __yo_fs_event_stop(void* h) {
  __yo_fs_event_t* handle = (__yo_fs_event_t*)h;
  if (!handle) return -EINVAL;
  if (!handle->active) return 0;

  handle->active = 0;
  __yo_active_watch_count--;

  // Closing the descriptor removes its vnode knote from the watch set.
  if (handle->fd >= 0) {
    close(handle->fd);
    handle->fd = -1;
  }
  if (handle->entries) {
    __yo_fs_event_free_entries(handle->entries);
    handle->entries = NULL;
  }
  if (handle->path) {
    __yo_free(handle->path);
    handle->path = NULL;
  }

  __yo_fs_event_t** pp = &__yo_active_fs_events;
  while (*pp) {
    if (*pp == handle) {
      *pp = handle->next;
      break;
    }
    pp = &(*pp)->next;
  }
  handle->next = NULL;
  return 0;
}



static void __yo_fs_event_close(void* h) {
  __yo_fs_event_t* handle = (__yo_fs_event_t*)h;
  if (!handle) return;
  if (handle->active) __yo_fs_event_stop(h);
  __yo_free(handle);
}

// ============================================================================
// Poll Operations (POSIX poll())
// ============================================================================

typedef struct __yo_poll_s {
  int fd;
  int events;
  void (*callback)(int32_t, int32_t, uint8_t*);
  void* user_data;
  int active;
  // The backend's watch set refused this fd (Linux: epoll's EPERM for a
  // regular file; macOS: a regular file, which poll reports always ready but
  // kqueue only before EOF, or a directory or device kqueue refuses); the loop
  // keeps polling for it.
  int unpollable;
  // The watch set reported the fd since the last tick.
  int ready;
  struct __yo_poll_s* next;
} __yo_poll_t;

static _Thread_local __yo_poll_t* __yo_active_polls = NULL;

// The watch-set interest for fd: the union of every started poll handle on it
// (two handles may watch one fd). Called after a handle starts or stops.
static void __yo_poll_sync_watch(int fd) {
  int want_read = 0, want_write = 0, want_pri = 0, any = 0;
  for (__yo_poll_t* ph = __yo_active_polls; ph; ph = ph->next) {
    if (!ph->active || ph->fd != fd) continue;
    any = 1;
    if (ph->events & 1) want_read = 1;
    if (ph->events & 2) want_write = 1;
    if (ph->events & 8) want_pri = 1;
  }
  int unpollable = 0;
  if (any) {
    struct stat st;
    if (fstat(fd, &st) == 0 && (S_ISREG(st.st_mode) || S_ISDIR(st.st_mode))) unpollable = 1;
  }
  if (!unpollable) {
    if (__yo_io_watch_set(fd, EVFILT_READ, want_read && !unpollable) < 0) unpollable = 1;
    if (__yo_io_watch_set(fd, EVFILT_WRITE, want_write && !unpollable) < 0) unpollable = 1;
  }
  if (!unpollable && want_pri) {
    // POLLPRI is kqueue's EVFILT_EXCEPT/NOTE_OOB, which only sockets accept.
    struct kevent ev;
    EV_SET(&ev, fd, EVFILT_EXCEPT, EV_ADD, NOTE_OOB, 0, NULL);
    if (__yo_watch_kq_open() < 0 || kevent(__yo_watch_kq, &ev, 1, NULL, 0, NULL) < 0) unpollable = 1;
  } else if (__yo_watch_kq >= 0) {
    struct kevent ev;
    EV_SET(&ev, fd, EVFILT_EXCEPT, EV_DELETE, 0, 0, NULL);
    (void)kevent(__yo_watch_kq, &ev, 1, NULL, 0, NULL);
  }
  if (unpollable) {
    // Whatever was added before the refusal must not keep reporting.
    (void)__yo_io_watch_set(fd, EVFILT_READ, false);
    (void)__yo_io_watch_set(fd, EVFILT_WRITE, false);
  }
  for (__yo_poll_t* ph = __yo_active_polls; ph; ph = ph->next) {
    if (ph->fd == fd) ph->unpollable = unpollable;
  }
}

// When the loop's wait must end without an event (see the backend's
// __yo_io_wait): the earliest directory rescan or missing-path check, and
// "10 ms from now" while a poll handle watches a descriptor kqueue cannot.
static uint64_t __yo_watch_next_due_ns(void) {
  uint64_t due = UINT64_MAX;
  for (__yo_fs_event_t* fse = __yo_active_fs_events; fse; fse = fse->next) {
    if (fse->active && fse->next_scan_ns < due) due = fse->next_scan_ns;
  }
  for (__yo_poll_t* ph = __yo_active_polls; ph; ph = ph->next) {
    if (ph->active && ph->unpollable) {
      uint64_t soon = __yo_mono_ns() + 10ull * 1000000ull;
      if (soon < due) due = soon;
      break;
    }
  }
  return due;
}

static void* __yo_poll_init(int32_t fd) {
  __yo_poll_t* handle = (__yo_poll_t*)__yo_rc_alloc(sizeof(__yo_poll_t));
  memset(handle, 0, sizeof(__yo_poll_t));
  handle->fd = fd;
  return handle;
}

static int32_t __yo_poll_start(void* h, int32_t events, void* callback, void* user_data) {
  __yo_poll_t* handle = (__yo_poll_t*)h;
  if (!handle || !callback) return -EINVAL;

  handle->events = events;
  handle->callback = (void (*)(int32_t, int32_t, uint8_t*))callback;
  handle->user_data = user_data;
  handle->active = 1;
  // Serviced by the first tick, as when every tick polled every handle.
  handle->ready = 1;

  handle->next = __yo_active_polls;
  __yo_active_polls = handle;
  __yo_active_watch_count++;
  __yo_poll_sync_watch(handle->fd);
  return 0;
}

static int32_t __yo_poll_stop(void* h) {
  __yo_poll_t* handle = (__yo_poll_t*)h;
  if (!handle) return -EINVAL;
  if (!handle->active) return 0;

  handle->active = 0;
  __yo_active_watch_count--;

  __yo_poll_t** pp = &__yo_active_polls;
  while (*pp) {
    if (*pp == handle) {
      *pp = handle->next;
      break;
    }
    pp = &(*pp)->next;
  }
  handle->next = NULL;
  __yo_poll_sync_watch(handle->fd);
  return 0;
}

static void __yo_poll_close(void* h) {
  __yo_poll_t* handle = (__yo_poll_t*)h;
  if (!handle) return;
  if (handle->active) __yo_poll_stop(h);
  __yo_free(handle);
}


// ============================================================================
// Tick function: check all active poll and fs_event handles (non-blocking)
// ============================================================================

static int __yo_poll_and_fs_event_tick(void) {
  int count = 0;

  // --- Tick FS event handles ---

  // Nothing is watched: nothing to collect, service or poll.
  if (__yo_active_watch_count == 0) return 0;
  // --- Collect what the watch set reported ---
  if (__yo_watch_ready && __yo_watch_kq >= 0) {
    __yo_watch_ready = false;
    struct kevent evs[64];
    struct timespec zero = {0, 0};
    int n;
    do {
      n = kevent(__yo_watch_kq, NULL, 0, evs, 64, &zero);
      for (int i = 0; i < n; i++) {
        int fd = (int)evs[i].ident;
        if (evs[i].filter == EVFILT_VNODE) {
          for (__yo_fs_event_t* fse = __yo_active_fs_events; fse; fse = fse->next) {
            if (fse->active && fse->fd == fd) fse->vnode_flags |= (uint32_t)evs[i].fflags;
          }
        } else {
          for (__yo_poll_t* ph = __yo_active_polls; ph; ph = ph->next) {
            if (ph->active && ph->fd == fd) ph->ready = 1;
          }
        }
      }
    } while (n == 64);
  }

  // --- Service FS event handles: reported, or due ---
  {
    uint64_t now = UINT64_MAX;
    __yo_fs_event_t* fse = __yo_active_fs_events;
    while (fse) {
      __yo_fs_event_t* next = fse->next;
      if (fse->active) {
        uint32_t fflags = fse->vnode_flags;
        bool due = false;
        if (fflags == 0 && fse->next_scan_ns != UINT64_MAX) {
          if (now == UINT64_MAX) now = __yo_mono_ns();
          due = now >= fse->next_scan_ns;
        }
        if (fflags != 0 || due) {
          fse->vnode_flags = 0;
          count += __yo_fs_event_service(fse, fflags);
        }
      }
      fse = next;
    }
  }

  // --- Tick poll handles ---
  {
    __yo_poll_t* ph = __yo_active_polls;
    while (ph) {
      __yo_poll_t* next = ph->next;
      if (ph->active && (ph->ready || ph->unpollable)) {
        ph->ready = 0;
        struct pollfd pfd;
        pfd.fd = ph->fd;
        pfd.events = 0;
        if (ph->events & 1) pfd.events |= POLLIN;
        if (ph->events & 2) pfd.events |= POLLOUT;
        if (ph->events & 8) pfd.events |= POLLPRI;
        pfd.revents = 0;

        int ret = poll(&pfd, 1, 0);
        if (ret > 0) {
          int __yo_events = 0;
          if (pfd.revents & POLLIN)  __yo_events |= 1;
          if (pfd.revents & POLLOUT) __yo_events |= 2;
          if (pfd.revents & POLLHUP) __yo_events |= 4;
          if (pfd.revents & POLLPRI) __yo_events |= 8;
          if (ph->callback && ph->active) {
            ph->callback(__yo_events, 0, ph->user_data);
            count++;
          }
        } else if (ret < 0) {
          if (ph->callback && ph->active) {
            ph->callback(0, -errno, ph->user_data);
            count++;
          }
        }
      }
      ph = next;
    }
  }

  return count;
}

// ============================================================================
// The native Io: executor entries (IO_INTERFACE_AND_STD_RUNTIME.md §2, §3)
// ============================================================================
// An Io value is { ctx, vtable }. The native one's ctx is the calling
// thread's loop (__yo_async_loop_self_ptr) and is valid only on that thread;
// every entry below runs on it, so the per-thread runtime state the entries
// reach is the loop ctx names.

// IoFuture.completed(result): a future born completed. A Yo-written Io
// answers an operation it can answer at once with one; an await reads -1
// and takes the inline fast path, so nothing ever schedules it.
static __yo_io_future_t* __yo_io_future_completed(int32_t result) {
  __yo_io_future_t* f = (__yo_io_future_t*)__yo_io_cell_alloc(sizeof(__yo_io_future_t));
  memset(f, 0, sizeof(__yo_io_future_t));
  f->header.ref_count = 1;
  atomic_init(&f->state, -1);
  f->result = result;
  atomic_init(&f->continuation_fn, NULL);
  atomic_init(&f->continuation_sm, NULL);
  return f;
}

// IoVTable.spawn: start a cold future as a task on this loop. It runs
// inline to its first suspension; the reference taken here is the task's
// own, released when it finishes. A future that is not cold (already
// started, completed or aborted) is left as it is.
static void __yo_io_spawn_task(void* fut) {
  __yo_future_header_t* f = (__yo_future_header_t*)fut;
  if (f->state == 0 && f->vt && f->vt->resume) {
    __yo_incr_rc(fut);
    __YO_ASYNC_STAT(__YO_AS_CELL_STARTS);
    __YO_ASYNC_STAT(__YO_AS_SPAWNS);
    f->vt->resume(fut);
  }
}

// IoVTable.run_until: an await from a sync context (main, a plain
// function, JoinHandle.await). Cold-starts the future like spawn (the
// reference is the event loop's), then drives this loop until the future
// is terminal (-1 completed, -2 aborted).
static void __yo_io_run_until(void* fut) {
  __yo_future_header_t* f = (__yo_future_header_t*)fut;
  if (f->state == 0 && f->vt && f->vt->resume) {
    __yo_incr_rc(fut);
    __YO_ASYNC_STAT(__YO_AS_CELL_STARTS);
    __YO_ASYNC_STAT(__YO_AS_ROOTS);
    f->vt->resume(fut);
  }
  while (f->state != -1 && f->state != -2) {
    __yo_async_poll_step();
  }
}

// IoVTable.now: the loop's monotonic clock in nanoseconds (the clock
// Instant.now reads; a failed read is 0).
static uint64_t __yo_io_now_ns(void) {
  int64_t sec = 0;
  int64_t nsec = 0;
  if (__yo_sync_clock_gettime(6, &sec, &nsec) != 0) {
    return 0;
  }
  return ((uint64_t)sec * 1000000000ull) + (uint64_t)nsec;
}

// ============================================================================
// The native Io (plans/reference/IO_INTERFACE_AND_STD_RUNTIME.md §2)
// ============================================================================
static void __yo_io_vt_spawn(void* ctx, void* a1) {
  (void)ctx;
  __yo_io_spawn_task((void*)a1);
}
static void __yo_io_vt_run_until(void* ctx, void* a1) {
  (void)ctx;
  __yo_io_run_until((void*)a1);
}
static uint64_t __yo_io_vt_now(void* ctx) {
  (void)ctx;
  return __yo_io_now_ns();
}
static __yo_io_future_t* __yo_io_vt_sleep(void* ctx, uint64_t a1) {
  (void)ctx;
  return __yo_async_sleep_start(a1);
}
static __yo_io_future_t* __yo_io_vt_park(void* ctx) {
  (void)ctx;
  return __yo_async_park_start();
}
static __yo_io_future_t* __yo_io_vt_yield(void* ctx) {
  (void)ctx;
  return __yo_async_yield_start();
}
static __yo_io_future_t* __yo_io_vt_openat(void* ctx, int32_t a1, uint8_t* a2, int32_t a3, int32_t a4) {
  (void)ctx;
  return __yo_async_openat_start(a1, (void*)a2, a3, a4);
}
static __yo_io_future_t* __yo_io_vt_read(void* ctx, int32_t a1, uint8_t* a2, uint32_t a3, uint64_t a4) {
  (void)ctx;
  return __yo_async_read_start(a1, (void*)a2, a3, a4);
}
static __yo_io_future_t* __yo_io_vt_write(void* ctx, int32_t a1, uint8_t* a2, uint32_t a3, uint64_t a4) {
  (void)ctx;
  return __yo_async_write_start(a1, (void*)a2, a3, a4);
}
static __yo_io_future_t* __yo_io_vt_close(void* ctx, int32_t a1) {
  (void)ctx;
  return __yo_async_close_start(a1);
}
static __yo_io_future_t* __yo_io_vt_statx(void* ctx, int32_t a1, uint8_t* a2, int32_t a3, uint32_t a4, uint8_t* a5) {
  (void)ctx;
  return __yo_async_statx_start(a1, (void*)a2, a3, a4, (void*)a5);
}
static __yo_io_future_t* __yo_io_vt_fsync(void* ctx, int32_t a1) {
  (void)ctx;
  return __yo_async_fsync_start(a1);
}
static __yo_io_future_t* __yo_io_vt_fdatasync(void* ctx, int32_t a1) {
  (void)ctx;
  return __yo_async_fdatasync_start(a1);
}
static __yo_io_future_t* __yo_io_vt_ftruncate(void* ctx, int32_t a1, int64_t a2) {
  (void)ctx;
  return __yo_async_ftruncate_start(a1, a2);
}
static __yo_io_future_t* __yo_io_vt_mkdirat(void* ctx, int32_t a1, uint8_t* a2, int32_t a3) {
  (void)ctx;
  return __yo_async_mkdirat_start(a1, (void*)a2, a3);
}
static __yo_io_future_t* __yo_io_vt_unlinkat(void* ctx, int32_t a1, uint8_t* a2, int32_t a3) {
  (void)ctx;
  return __yo_async_unlinkat_start(a1, (void*)a2, a3);
}
static __yo_io_future_t* __yo_io_vt_renameat(void* ctx, int32_t a1, uint8_t* a2, int32_t a3, uint8_t* a4) {
  (void)ctx;
  return __yo_async_renameat_start(a1, (void*)a2, a3, (void*)a4);
}
static __yo_io_future_t* __yo_io_vt_symlinkat(void* ctx, uint8_t* a1, int32_t a2, uint8_t* a3) {
  (void)ctx;
  return __yo_async_symlinkat_start((void*)a1, a2, (void*)a3);
}
static __yo_io_future_t* __yo_io_vt_linkat(void* ctx, int32_t a1, uint8_t* a2, int32_t a3, uint8_t* a4, int32_t a5) {
  (void)ctx;
  return __yo_async_linkat_start(a1, (void*)a2, a3, (void*)a4, a5);
}
static __yo_io_future_t* __yo_io_vt_getdents(void* ctx, int32_t a1, uint8_t* a2, uint32_t a3) {
  (void)ctx;
  return __yo_async_getdents_start(a1, (void*)a2, a3);
}
static __yo_io_future_t* __yo_io_vt_scandir(void* ctx, int32_t a1, uint8_t* a2) {
  (void)ctx;
  return __yo_async_scandir_start(a1, (void*)a2);
}
static __yo_io_future_t* __yo_io_vt_opendir(void* ctx, uint8_t* a1) {
  (void)ctx;
  return __yo_async_opendir_start((void*)a1);
}
static __yo_io_future_t* __yo_io_vt_readdir(void* ctx, uint8_t* a1, uint8_t* a2, size_t a3) {
  (void)ctx;
  return __yo_async_readdir_start((void*)a1, (void*)a2, a3);
}
static __yo_io_future_t* __yo_io_vt_closedir(void* ctx, uint8_t* a1) {
  (void)ctx;
  return __yo_async_closedir_start((void*)a1);
}
static __yo_io_future_t* __yo_io_vt_socket(void* ctx, int32_t a1, int32_t a2, int32_t a3) {
  (void)ctx;
  return __yo_async_socket_start(a1, a2, a3);
}
static __yo_io_future_t* __yo_io_vt_bind(void* ctx, int32_t a1, uint8_t* a2, uint32_t a3) {
  (void)ctx;
  return __yo_async_bind_start(a1, (void*)a2, a3);
}
static __yo_io_future_t* __yo_io_vt_listen(void* ctx, int32_t a1, int32_t a2) {
  (void)ctx;
  return __yo_async_listen_start(a1, a2);
}
static __yo_io_future_t* __yo_io_vt_accept(void* ctx, int32_t a1, uint8_t* a2, uint32_t* a3) {
  (void)ctx;
  return __yo_async_accept_start(a1, (void*)a2, (void*)a3);
}
static __yo_io_future_t* __yo_io_vt_connect(void* ctx, int32_t a1, uint8_t* a2, uint32_t a3) {
  (void)ctx;
  return __yo_async_connect_start(a1, (void*)a2, a3);
}
static __yo_io_future_t* __yo_io_vt_send(void* ctx, int32_t a1, uint8_t* a2, size_t a3, int32_t a4) {
  (void)ctx;
  return __yo_async_send_start(a1, (void*)a2, a3, a4);
}
static __yo_io_future_t* __yo_io_vt_stream_write(void* ctx, int32_t a1, uint8_t* a2, size_t a3) {
  (void)ctx;
  return __yo_async_stream_write_start(a1, (void*)a2, a3);
}
static __yo_io_future_t* __yo_io_vt_recv(void* ctx, int32_t a1, uint8_t* a2, size_t a3, int32_t a4) {
  (void)ctx;
  return __yo_async_recv_start(a1, (void*)a2, a3, a4);
}
static __yo_io_future_t* __yo_io_vt_sendto(void* ctx, int32_t a1, uint8_t* a2, size_t a3, int32_t a4, uint8_t* a5, uint32_t a6) {
  (void)ctx;
  return __yo_async_sendto_start(a1, (void*)a2, a3, a4, (void*)a5, a6);
}
static __yo_io_future_t* __yo_io_vt_recvfrom(void* ctx, int32_t a1, uint8_t* a2, size_t a3, int32_t a4, uint8_t* a5, uint32_t* a6) {
  (void)ctx;
  return __yo_async_recvfrom_start(a1, (void*)a2, a3, a4, (void*)a5, (void*)a6);
}
static __yo_io_future_t* __yo_io_vt_shutdown(void* ctx, int32_t a1, int32_t a2) {
  (void)ctx;
  return __yo_async_shutdown_start(a1, a2);
}
static __yo_io_future_t* __yo_io_vt_setsockopt(void* ctx, int32_t a1, int32_t a2, int32_t a3, uint8_t* a4, uint32_t a5) {
  (void)ctx;
  return __yo_async_setsockopt_start(a1, a2, a3, (void*)a4, a5);
}
static __yo_io_future_t* __yo_io_vt_getsockopt(void* ctx, int32_t a1, int32_t a2, int32_t a3, uint8_t* a4, uint32_t* a5) {
  (void)ctx;
  return __yo_async_getsockopt_start(a1, a2, a3, (void*)a4, (void*)a5);
}
static __yo_io_future_t* __yo_io_vt_spawn_cwd(void* ctx, uint8_t* a1, uint8_t** a2, uint8_t** a3, int32_t a4, int32_t a5, int32_t a6, uint8_t* a7) {
  (void)ctx;
  return __yo_async_spawn_start_cwd((void*)a1, (void*)a2, (void*)a3, a4, a5, a6, (void*)a7);
}
static __yo_io_future_t* __yo_io_vt_waitpid(void* ctx, int32_t a1, int32_t a2) {
  (void)ctx;
  return __yo_async_waitpid_start(a1, a2);
}
static __yo_io_future_t* __yo_io_vt_getaddrinfo(void* ctx, uint8_t* a1, uint8_t* a2, uint8_t* a3, uint8_t** a4) {
  (void)ctx;
  return __yo_async_getaddrinfo_start((void*)a1, (void*)a2, (void*)a3, (void*)a4);
}
static __yo_io_future_t* __yo_io_vt_getnameinfo(void* ctx, uint8_t* a1, uint32_t a2, uint8_t* a3, size_t a4, uint8_t* a5, size_t a6, int32_t a7) {
  (void)ctx;
  return __yo_async_getnameinfo_start((void*)a1, a2, (void*)a3, a4, (void*)a5, a6, a7);
}
static uint8_t* __yo_io_vt_poll_init(void* ctx, int32_t a1) {
  (void)ctx;
  return __yo_poll_init(a1);
}
static int32_t __yo_io_vt_poll_start(void* ctx, uint8_t* a1, int32_t a2, uint8_t* a3, uint8_t* a4) {
  (void)ctx;
  return __yo_poll_start((void*)a1, a2, (void*)a3, (void*)a4);
}
static int32_t __yo_io_vt_poll_stop(void* ctx, uint8_t* a1) {
  (void)ctx;
  return __yo_poll_stop((void*)a1);
}
static void __yo_io_vt_poll_close(void* ctx, uint8_t* a1) {
  (void)ctx;
  __yo_poll_close((void*)a1);
}
static uint8_t* __yo_io_vt_fs_event_init(void* ctx) {
  (void)ctx;
  return __yo_fs_event_init();
}
static int32_t __yo_io_vt_fs_event_start(void* ctx, uint8_t* a1, uint8_t* a2, uint32_t a3, uint8_t* a4, uint8_t* a5) {
  (void)ctx;
  return __yo_fs_event_start((void*)a1, (void*)a2, a3, (void*)a4, (void*)a5);
}
static int32_t __yo_io_vt_fs_event_stop(void* ctx, uint8_t* a1) {
  (void)ctx;
  return __yo_fs_event_stop((void*)a1);
}
static void __yo_io_vt_fs_event_close(void* ctx, uint8_t* a1) {
  (void)ctx;
  __yo_fs_event_close((void*)a1);
}
static __yo_t_16121931052171159454 __yo_io_native_vtable = {
  .__yo_v_spawn = (void*)__yo_io_vt_spawn,
  .__yo_v_run_until = (void*)__yo_io_vt_run_until,
  .__yo_v_now = (void*)__yo_io_vt_now,
  .__yo_v_sleep = (void*)__yo_io_vt_sleep,
  .__yo_v_park = (void*)__yo_io_vt_park,
  .__yo_v_yield = (void*)__yo_io_vt_yield,
  .__yo_v_openat = (void*)__yo_io_vt_openat,
  .__yo_v_read = (void*)__yo_io_vt_read,
  .__yo_v_write = (void*)__yo_io_vt_write,
  .__yo_v_close = (void*)__yo_io_vt_close,
  .__yo_v_statx = (void*)__yo_io_vt_statx,
  .__yo_v_fsync = (void*)__yo_io_vt_fsync,
  .__yo_v_fdatasync = (void*)__yo_io_vt_fdatasync,
  .__yo_v_ftruncate = (void*)__yo_io_vt_ftruncate,
  .__yo_v_mkdirat = (void*)__yo_io_vt_mkdirat,
  .__yo_v_unlinkat = (void*)__yo_io_vt_unlinkat,
  .__yo_v_renameat = (void*)__yo_io_vt_renameat,
  .__yo_v_symlinkat = (void*)__yo_io_vt_symlinkat,
  .__yo_v_linkat = (void*)__yo_io_vt_linkat,
  .__yo_v_getdents = (void*)__yo_io_vt_getdents,
  .__yo_v_scandir = (void*)__yo_io_vt_scandir,
  .__yo_v_opendir = (void*)__yo_io_vt_opendir,
  .__yo_v_readdir = (void*)__yo_io_vt_readdir,
  .__yo_v_closedir = (void*)__yo_io_vt_closedir,
  .__yo_v_socket = (void*)__yo_io_vt_socket,
  .__yo_v_bind = (void*)__yo_io_vt_bind,
  .__yo_v_listen = (void*)__yo_io_vt_listen,
  .__yo_v_accept = (void*)__yo_io_vt_accept,
  .__yo_v_connect = (void*)__yo_io_vt_connect,
  .__yo_v_send = (void*)__yo_io_vt_send,
  .__yo_v_stream_write = (void*)__yo_io_vt_stream_write,
  .__yo_v_recv = (void*)__yo_io_vt_recv,
  .__yo_v_sendto = (void*)__yo_io_vt_sendto,
  .__yo_v_recvfrom = (void*)__yo_io_vt_recvfrom,
  .__yo_v_shutdown = (void*)__yo_io_vt_shutdown,
  .__yo_v_setsockopt = (void*)__yo_io_vt_setsockopt,
  .__yo_v_getsockopt = (void*)__yo_io_vt_getsockopt,
  .__yo_v_spawn_cwd = (void*)__yo_io_vt_spawn_cwd,
  .__yo_v_waitpid = (void*)__yo_io_vt_waitpid,
  .__yo_v_getaddrinfo = (void*)__yo_io_vt_getaddrinfo,
  .__yo_v_getnameinfo = (void*)__yo_io_vt_getnameinfo,
  .__yo_v_poll_init = (void*)__yo_io_vt_poll_init,
  .__yo_v_poll_start = (void*)__yo_io_vt_poll_start,
  .__yo_v_poll_stop = (void*)__yo_io_vt_poll_stop,
  .__yo_v_poll_close = (void*)__yo_io_vt_poll_close,
  .__yo_v_fs_event_init = (void*)__yo_io_vt_fs_event_init,
  .__yo_v_fs_event_start = (void*)__yo_io_vt_fs_event_start,
  .__yo_v_fs_event_stop = (void*)__yo_io_vt_fs_event_stop,
  .__yo_v_fs_event_close = (void*)__yo_io_vt_fs_event_close,
};
static __yo_t_3940545482790035999 __yo_io_native(void) {
  __yo_t_3940545482790035999 io;
  memset(&io, 0, sizeof(io));
  io.__yo_v_ctx = (void*)__yo_async_loop_self_ptr();
  io.__yo_v_vtable = &__yo_io_native_vtable;
  return io;
}
// Weak(T) and ArcWeak(T) (plans/archive/WEAK_AND_UNCOLLECTED_RC.md §3.2-§3.4).
// A counted cell's weak count is the 16-bit `borrow_count` word of its
// header; nothing else uses that word. Bits 0-14 count the Weak handles and saturate at
// __YO_WEAK_COUNT: a saturated cell is never freed (a leak, never a dangle).
// Bit 15, __YO_WEAK_DEAD, says the payload is dropped and the strong side has
// handed the allocation to the Weak handles: the last one frees it. Exactly
// one side frees: the strong side sets the bit and frees when the count it
// read back is 0; a Weak release frees when the word it left is the bit alone.
#define __YO_WEAK_DEAD 0x8000u
#define __YO_WEAK_COUNT 0x7fffu
static inline void __yo_rc_weak_retain(void* ptr) {
  __yo_rc_prefix_t* h = (__yo_rc_prefix_t*)ptr;
  if ((h->borrow_count & __YO_WEAK_COUNT) != __YO_WEAK_COUNT) h->borrow_count++;
}
static inline void __yo_rc_weak_release(void* ptr) {
  __yo_rc_prefix_t* h = (__yo_rc_prefix_t*)ptr;
  uint16_t w = h->borrow_count;
  if ((w & __YO_WEAK_COUNT) == __YO_WEAK_COUNT) return;
  w = (uint16_t)(w - 1u);
  h->borrow_count = w;
  if (w == __YO_WEAK_DEAD) __yo_rc_free(ptr);
}
// The payload is alive while the strong count is non-zero and the cell is not
// dead. The collector runs user code (a Drop in its dispose pass) only after
// every live cell's count is restored, and a cell it is freeing has a strong
// count of 0 then, so the count answers during a collection too.
static inline bool __yo_rc_weak_upgrade(void* ptr) {
  __yo_rc_prefix_t* h = (__yo_rc_prefix_t*)ptr;
  if ((h->borrow_count & __YO_WEAK_DEAD) || (h->ref_count & __YO_RC_COUNT) == 0) return false;
  h->ref_count++;
  return true;
}
static inline size_t __yo_rc_weak_strong_count(void* ptr) {
  __yo_rc_prefix_t* h = (__yo_rc_prefix_t*)ptr;
  if (h->borrow_count & __YO_WEAK_DEAD) return 0;
  return (size_t)(h->ref_count & __YO_RC_COUNT);
}
static inline size_t __yo_rc_weak_weak_count(void* ptr) {
  __yo_rc_prefix_t* h = (__yo_rc_prefix_t*)ptr;
  uint16_t w = h->borrow_count;
  if ((w & __YO_WEAK_DEAD) || (h->ref_count & __YO_RC_COUNT) == 0) return 0;
  if ((w & __YO_WEAK_COUNT) == __YO_WEAK_COUNT) return SIZE_MAX;
  return (size_t)(w & __YO_WEAK_COUNT);
}
// ArcWeak(T): the same word on an Arc cell, which other threads update at the
// same time, read and written atomically. An upgrade takes a strong count
// only while it is non-zero (an Arc cell is never collected, so a zero
// strong count is the payload gone); the strong side, after the payload's
// drop, sets the dead bit with one RMW, and a release frees when its RMW
// turned the word into the bit alone, so the two sides agree on one free.
static inline void __yo_arc_weak_retain(void* ptr) {
  _Atomic uint16_t* w = (_Atomic uint16_t*)&((__yo_rc_prefix_t*)ptr)->borrow_count;
  uint16_t cur = atomic_load_explicit(w, memory_order_relaxed);
  do {
    if ((cur & __YO_WEAK_COUNT) == __YO_WEAK_COUNT) return;
  } while (!atomic_compare_exchange_weak_explicit(w, &cur, (uint16_t)(cur + 1u), memory_order_relaxed, memory_order_relaxed));
}
static inline void __yo_arc_weak_release(void* ptr) {
  _Atomic uint16_t* w = (_Atomic uint16_t*)&((__yo_rc_prefix_t*)ptr)->borrow_count;
  uint16_t cur = atomic_load_explicit(w, memory_order_relaxed);
  do {
    if ((cur & __YO_WEAK_COUNT) == __YO_WEAK_COUNT) return;
  } while (!atomic_compare_exchange_weak_explicit(w, &cur, (uint16_t)(cur - 1u), memory_order_acq_rel, memory_order_relaxed));
  if (cur == (uint16_t)(__YO_WEAK_DEAD | 1u)) __yo_rc_free(ptr);
}
static inline bool __yo_arc_weak_upgrade(void* ptr) {
  _Atomic uint32_t* rc = (_Atomic uint32_t*)&((__yo_rc_prefix_t*)ptr)->ref_count;
  uint32_t cur = atomic_load_explicit(rc, memory_order_relaxed);
  do {
    if ((cur & __YO_RC_COUNT) == 0) return false;
  } while (!atomic_compare_exchange_weak_explicit(rc, &cur, cur + 1u, memory_order_acquire, memory_order_relaxed));
  return true;
}
static inline size_t __yo_arc_weak_strong_count(void* ptr) {
  return (size_t)(atomic_load_explicit((_Atomic uint32_t*)&((__yo_rc_prefix_t*)ptr)->ref_count, memory_order_acquire) & __YO_RC_COUNT);
}
static inline size_t __yo_arc_weak_weak_count(void* ptr) {
  if (__yo_arc_weak_strong_count(ptr) == 0) return 0;
  uint16_t w = atomic_load_explicit((_Atomic uint16_t*)&((__yo_rc_prefix_t*)ptr)->borrow_count, memory_order_acquire);
  if ((w & __YO_WEAK_COUNT) == __YO_WEAK_COUNT) return SIZE_MAX;
  return (size_t)(w & __YO_WEAK_COUNT);
}
// The uniqueness lock behind Arc.make_mut and Arc.try_unwrap: Rust's CAS of
// the strong count from 1 to 0
// (issues/fixed/2026-10-28-arc-make-mut-and-try-unwrap-race-an-arcweak-upgrade-on-another-thread.md).
// Two plain loads (strong == 1, then weak == 0) leave a window in which an
// ArcWeak.upgrade on another thread takes a strong count; one CAS closes it.
// While the count is 0 the caller's handle is the cell's only strong handle
// and no other can appear: an upgrade refuses a zero count, and every other
// way to a strong handle copies one. Acquire on success, so the holder sees
// every write the other handles made before they went. The tag bit survives
// both transitions.
static inline bool __yo_arc_lock_unique(void* ptr) {
  _Atomic uint32_t* rc = (_Atomic uint32_t*)&((__yo_rc_prefix_t*)ptr)->ref_count;
  uint32_t cur = atomic_load_explicit(rc, memory_order_relaxed);
  do {
    if ((cur & __YO_RC_COUNT) != 1u) return false;
  } while (!atomic_compare_exchange_weak_explicit(rc, &cur, cur & __YO_RC_TAG, memory_order_acquire, memory_order_relaxed));
  return true;
}
// Gives the strong count of 1 back. Release, so an upgrade that follows sees
// what the holder wrote under the lock.
static inline void __yo_arc_unlock_unique(void* ptr) {
  atomic_fetch_add_explicit((_Atomic uint32_t*)&((__yo_rc_prefix_t*)ptr)->ref_count, 1u, memory_order_release);
}
// The ArcWeak count of a cell the caller has locked. __yo_arc_weak_weak_count
// answers 0 for the zero strong count the lock leaves; this reads the word
// itself (SIZE_MAX when it saturated). An ArcWeak may still go on another
// thread but none can come: making one takes a strong handle or an ArcWeak.
static inline size_t __yo_arc_weak_count_raw(void* ptr) {
  uint16_t w = atomic_load_explicit((_Atomic uint16_t*)&((__yo_rc_prefix_t*)ptr)->borrow_count, memory_order_acquire);
  if ((w & __YO_WEAK_COUNT) == __YO_WEAK_COUNT) return SIZE_MAX;
  return (size_t)(w & __YO_WEAK_COUNT);
}
// The strong side's end of a locked cell whose payload the holder moved out.
// slot is the address of the holder's handle (an Arc variable), not the cell:
// the count stays 0, so no upgrade succeeds, and one RMW hands the allocation
// to the ArcWeak handles as dead (as __yo_arc_release_weak_held does after a
// drop), freeing it here when no ArcWeak is left. The handle owns no count
// afterwards; an Arc is a copyable handle with no way to forget it, so the
// slot is cleared, and the handle's own release of NULL is a no-op.
static inline void __yo_arc_release_locked(void* slot) {
  void* ptr = *(void**)slot;
  *(void**)slot = NULL;
  uint16_t old = atomic_fetch_or_explicit((_Atomic uint16_t*)&((__yo_rc_prefix_t*)ptr)->borrow_count, (uint16_t)__YO_WEAK_DEAD, memory_order_acq_rel);
  if ((old & __YO_WEAK_COUNT) == 0) __yo_rc_free(ptr);
}
// Lightweight reference counting — no cycle detection needed
// Uses type_id dispatch instead of function pointer for dispose
// (WASM: br_table ~2 cycles vs call_indirect ~20+ cycles)
// The last strong handle of a cell some Weak still names: the payload is
// dropped with the strong count at 0 (an upgrade from the payload's own Drop
// finds no strong handle), then the allocation goes to the Weak handles, and
// it is freed here only if the drop released the last of them.
static inline void __yo_rc_release_weak_held(void* ptr) {
  __yo_ref_header_t* h = (__yo_ref_header_t*)ptr;
  h->ref_count &= __YO_RC_TAG;
  if (h->type_id) {
    // A pooled state machine keeps its memory; no Weak names one.
    if (__yo_dispose_dispatch(ptr)) return;
    h->type_id = 0;
  }
  uint16_t w = (uint16_t)(h->borrow_count | __YO_WEAK_DEAD);
  h->borrow_count = w;
  if ((w & __YO_WEAK_COUNT) == 0) __yo_rc_free(ptr);
}

static inline void __yo_decr_rc(void* ptr) {
  if (ptr == NULL) return;
  __yo_ref_header_t* header = (__yo_ref_header_t*)ptr;
  if ((header->ref_count & __YO_RC_COUNT) == 1) {
    if (header->borrow_count) {
      __yo_rc_release_weak_held(ptr);
      return;
    }
    // A pooled state machine's memory goes back to its pool, not to free.
    if (header->type_id && __yo_dispose_dispatch(ptr)) {
      return;
    }
    __yo_rc_free(ptr);
  } else {
    header->ref_count--;
  }
}

static inline void* __yo_incr_rc(void* ptr) {
  if (ptr == NULL) return NULL;
  __yo_ref_header_t* header = (__yo_ref_header_t*)ptr;
  header->ref_count++;
  return ptr;
}

// Rc.try_unwrap / Arc.try_unwrap: the payload was moved out bitwise of a cell
// the caller holds the ONLY reference to. Clearing the type tag makes the
// last release free the cell without dispatching the payload's dispose.
static inline void __yo_rc_forget_payload(void* ptr) {
  ((__yo_rc_prefix_t*)ptr)->type_id = 0;
}

// Atomic reference counting functions for atomic ref objects (Arc; thread-safe)
// Memory ordering follows the standard Arc pattern (Rust, Swift, C++ shared_ptr):
//   - Increment: relaxed (no ordering needed for new reference creation)
//   - Decrement: acq_rel (acquire on last drop to see all prior writes; release to publish our writes)
//   - the count read: acquire (see all prior writes before acting on uniqueness)
static void* __yo_incr_rc_atomic(void* ptr) {
  if (ptr == NULL) return NULL;
  __yo_rc_prefix_t* header = (__yo_rc_prefix_t*)ptr;
  atomic_fetch_add_explicit((_Atomic uint32_t*)&header->ref_count, 1, memory_order_relaxed);
  return ptr;
}

// The last strong handle of an Arc cell some ArcWeak still names: the
// strong count is already 0, so no upgrade on another thread succeeds while
// the payload is dropped; then one RMW sets the dead bit and reads the weak
// count it found, and the cell is freed here only if no ArcWeak was left.
static void __yo_arc_release_weak_held(void* ptr) {
  __yo_rc_prefix_t* h = (__yo_rc_prefix_t*)ptr;
  if (h->type_id && __yo_dispose_dispatch(ptr)) return;
  uint16_t old = atomic_fetch_or_explicit((_Atomic uint16_t*)&h->borrow_count, (uint16_t)__YO_WEAK_DEAD, memory_order_acq_rel);
  if ((old & __YO_WEAK_COUNT) == 0) __yo_rc_free(ptr);
}

static void __yo_decr_rc_atomic(void* ptr) {
  if (ptr == NULL) return;
  __yo_rc_prefix_t* header = (__yo_rc_prefix_t*)ptr;
  uint32_t old_count = atomic_fetch_sub_explicit((_Atomic uint32_t*)&header->ref_count, 1, memory_order_acq_rel);
  if ((old_count & __YO_RC_COUNT) == 1) {
    // No ArcWeak can appear now: making one takes a strong or a weak handle.
    if (atomic_load_explicit((_Atomic uint16_t*)&header->borrow_count, memory_order_acquire)) {
      __yo_arc_release_weak_held(ptr);
      return;
    }
    if (header->type_id && __yo_dispose_dispatch(ptr)) {
      return;
    }
    __yo_rc_free(ptr);
  }
}

// A Dyn's data word is dropped, measured, cloned and released through its
// VTABLE. The prefix is { type_id, size, align, drop_in_place, clone_into,
// payload_of, retain, release, clone } (plans/reference/VALUES_AND_OWNERSHIP.md decision
// 49). size and align are the payload's own; drop_in_place(data) drops the
// payload and frees nothing; clone_into(data, dst) writes an independent copy
// of it at dst (NULL without Clone); payload_of(data) is the payload's address
// (a legacy Dyn's data word is its cell, a reference-kind Dyn's is the
// payload). retain, release and clone are the legacy cell's and go with it:
// the RC functions are the concrete payload's own, atomic for an atomically
// counted payload (a Dyn(..., Send) boxes with arc), plain otherwise. The
// static Dyn type cannot choose: a
// Dyn(Fn, Send) upcast to Dyn(Fn) still shares its box with other threads
// (issues/fixed/a-send-dyn-shares-a-non-atomic-box-across-threads.md).
// __yo_clone makes an independent payload for d.clone() on a
// Dyn(..., Clone) (plans/reference/VALUES_AND_OWNERSHIP.md decision 7): NULL in the
// vtable of a Dyn without Clone.
typedef struct {
  uintptr_t __yo_type_id;
  size_t __yo_size;
  size_t __yo_align;
  void (*__yo_drop_in_place)(void*);
  void (*__yo_clone_into)(void*, void*);
  void* (*__yo_payload_of)(void*);
  void* (*__yo_retain)(void*);
  void (*__yo_release)(void*);
  void* (*__yo_clone)(void*);
} __yo_vtable_prefix_t;

static inline void* __yo_dyn_retain(void* data, const void* vtable) {
  if (data == NULL) return NULL;
  return ((const __yo_vtable_prefix_t*)vtable)->__yo_retain(data);
}

static inline void __yo_dyn_release(void* data, const void* vtable) {
  if (data == NULL) return;
  ((const __yo_vtable_prefix_t*)vtable)->__yo_release(data);
}

static inline void* __yo_dyn_clone(void* data, const void* vtable) {
  if (data == NULL) return NULL;
  return ((const __yo_vtable_prefix_t*)vtable)->__yo_clone(data);
}
static void __yo_cleanup_thread(void) { if (__yo_async_thread_exit_hook) __yo_async_thread_exit_hook(); }
static __yo_t_13849170604114177508* __yo_new___yo_t_13849170604114177508(__yo_alloc_scope_t __yo_sc, __yo_t_428665952938070504 _u42_) {
  __yo_t_13849170604114177508* obj = (__yo_t_13849170604114177508*)__yo_rc_alloc_in(__yo_sc, sizeof(__yo_t_13849170604114177508), _Alignof(__yo_t_13849170604114177508));
  obj->header.ref_count = 1u | __yo_rc_tag_of(__yo_sc);  // One reference; the tag marks an explicit allocator's block
  obj->header.borrow_count = 0;  // no Weak handles yet
  obj->header.type_id = 1;
  obj->_u42_ = _u42_;
  return obj;
}

static __yo_t_12967118972364768789* __yo_new___yo_t_12967118972364768789(__yo_alloc_scope_t __yo_sc, __yo_t_5147803409499135521 _u42_) {
  __yo_t_12967118972364768789* obj = (__yo_t_12967118972364768789*)__yo_rc_alloc_in(__yo_sc, sizeof(__yo_t_12967118972364768789), _Alignof(__yo_t_12967118972364768789));
  obj->header.ref_count = 1u | __yo_rc_tag_of(__yo_sc);  // One reference; the tag marks an explicit allocator's block
  obj->header.borrow_count = 0;  // no Weak handles yet
  obj->header.type_id = 2;
  obj->_u42_ = _u42_;
  return obj;
}

static __yo_t_6348912140544136584* __yo_new___yo_t_6348912140544136584(__yo_alloc_scope_t __yo_sc, __yo_t_14628988833698074628 _u42_) {
  __yo_t_6348912140544136584* obj = (__yo_t_6348912140544136584*)__yo_rc_alloc_in(__yo_sc, sizeof(__yo_t_6348912140544136584), _Alignof(__yo_t_6348912140544136584));
  obj->header.ref_count = 1u | __yo_rc_tag_of(__yo_sc);  // One reference; the tag marks an explicit allocator's block
  obj->header.borrow_count = 0;  // no Weak handles yet
  obj->header.type_id = 3;
  obj->_u42_ = _u42_;
  return obj;
}

void __yo_user_main(__yo_t_3940545482790035999 __yo_v_io) {
  __yo_t_3940545482790035999 _yo_batch_io = __yo_v_io;
  __yo_t_6212934898367896954 _file____User_temp_91123017775887702221 = __yo_fs_3667626032721684636((__yo_str){ .ptr = (const uint8_t*)"YO_TEST_INDEX", .len = 13 });
  {
    if (!((_file____User_temp_91123017775887702221).tag == __YO_T_6212934898367896954_OK)) goto __yo_m134295_0_a0;
    __yo_t_14092231191552492466 _yo_test_idx = _file____User_temp_91123017775887702221.data.__yo_v_Ok.__yo_v_value;
    __yo_t_14092231191552492466 _file____User_temp_175137847886175034261 = yo_id_12746342897124908213000000((__yo_str){ .ptr = (const uint8_t*)"0", .len = 1 });
    bool _file____User_temp_175166017374084123331 = yo_id_14755184238843551141000000(_yo_test_idx, _file____User_temp_175137847886175034261);
yo_id_4683339436075136311000012(&(_file____User_temp_175137847886175034261));
    if (_file____User_temp_175166017374084123331) {
      { // begin block
        __yo_t_11525270084776537618 _file____User_temp_163333315126999389750 = yo_id_17129515862386735968000000((int64_t)(10LL));
        __yo_t_11525270084776537618 __yo_v_c = _file____User_temp_163333315126999389750;
        int64_t _file____User_temp_143957930126941953340 = yo_id_11414368364768024594000000(__yo_v_c);
        bool _file____User_temp_138586936770884384300 = ((_file____User_temp_143957930126941953340) == (10LL));
        yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_138586936770884384300), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"initial", .len = 7 }));
        yo_id_866004978471109708000000(__yo_v_c, (int64_t)(20LL));
        int64_t _file____User_temp_23150952834545660010 = yo_id_11414368364768024594000000(__yo_v_c);
        bool _file____User_temp_29670364095809984330 = ((_file____User_temp_23150952834545660010) == (20LL));
        yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_29670364095809984330), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"written", .len = 7 }));
        __yo_t_11525270084776537618 _file____User_temp_139889147993862069130 = __yo_fs_11880253359316621459(__yo_v_c);
        __yo_t_11525270084776537618 __yo_v_other = _file____User_temp_139889147993862069130;
        yo_id_866004978471109708000000(__yo_v_other, (int64_t)(30LL));
        int64_t _file____User_temp_27755267336155576760 = yo_id_11414368364768024594000000(__yo_v_c);
        bool _file____User_temp_21273767235824398720 = ((_file____User_temp_27755267336155576760) == (30LL));
        yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_21273767235824398720), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"both handles see the write", .len = 26 }));
yo_id_4683339436075136311000004(&(__yo_v_other));
yo_id_4683339436075136311000004(&(__yo_v_c));
      } // end begin block
    }
    else {
      __yo_t_14092231191552492466 _file____User_temp_58976466631205109051 = yo_id_12746342897124908213000000((__yo_str){ .ptr = (const uint8_t*)"1", .len = 1 });
      bool _file____User_temp_58948297143296019981 = yo_id_14755184238843551141000000(_yo_test_idx, _file____User_temp_58976466631205109051);
yo_id_4683339436075136311000012(&(_file____User_temp_58976466631205109051));
      if (_file____User_temp_58948297143296019981) {
        { // begin block
          __yo_t_13022183722425026888 _file____User_temp_96732090647055563990 = yo_id_3489702156576812726000000((int64_t)(100LL));
          __yo_t_13022183722425026888 __yo_v_acct = _file____User_temp_96732090647055563990;
          __yo_t_17850616293117848762 _file____User_temp_127901958870008688620 = (__yo_t_17850616293117848762){ .tag = __YO_T_17850616293117848762_WITHDRAW, .data = { .__yo_v_Withdraw = { .__yo_v_amount = 50LL } } };
          int64_t _file____User_temp_90385786496502719010 = closure_yo_id_6617565083742340608000000(&(__yo_v_acct), _file____User_temp_127901958870008688620);
          bool _file____User_temp_42753136090666679340 = ((_file____User_temp_90385786496502719010) == (50LL));
          yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_42753136090666679340), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"100 - 50", .len = 8 }));
          __yo_t_17850616293117848762 _file____User_temp_67710532718426310410 = (__yo_t_17850616293117848762){ .tag = __YO_T_17850616293117848762_WITHDRAW, .data = { .__yo_v_Withdraw = { .__yo_v_amount = 60LL } } };
          int64_t _file____User_temp_48114387773700191170 = closure_yo_id_6617565083742340608000000(&(__yo_v_acct), _file____User_temp_67710532718426310410);
          bool _file____User_temp_158323210096402576560 = ((_file____User_temp_48114387773700191170) == (-10LL));
          yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_158323210096402576560), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"50 - 60", .len = 7 }));
          __yo_t_17850616293117848762 _file____User_temp_32581970684979975570 = (__yo_t_17850616293117848762){ .tag = __YO_T_17850616293117848762_DEPOSIT, .data = { .__yo_v_Deposit = { .__yo_v_amount = 40LL } } };
          int64_t _file____User_temp_26004769092548234590 = closure_yo_id_6617565083742340608000000(&(__yo_v_acct), _file____User_temp_32581970684979975570);
          bool _file____User_temp_50684978838890747810 = ((_file____User_temp_26004769092548234590) == (30LL));
          yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_50684978838890747810), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"-10 + 40", .len = 8 }));
yo_id_4683339436075136311000004(&((__yo_v_acct).__yo_v_cell));
        } // end begin block
      }
      else {
        __yo_t_14092231191552492466 _file____User_temp_141590868822008186561 = yo_id_12746342897124908213000000((__yo_str){ .ptr = (const uint8_t*)"2", .len = 1 });
        bool _file____User_temp_141581127148984129351 = yo_id_14755184238843551141000000(_yo_test_idx, _file____User_temp_141590868822008186561);
yo_id_4683339436075136311000012(&(_file____User_temp_141590868822008186561));
        if (_file____User_temp_141581127148984129351) {
          { // begin block
            __yo_t_13022183722425026888 _file____User_temp_103863590215927334450 = yo_id_3489702156576812726000000((int64_t)(100LL));
            __yo_t_13022183722425026888 __yo_v_a = _file____User_temp_103863590215927334450;
            __yo_t_13022183722425026888 _file____User_temp_110363298228817902150 = yo_id_3489702156576812726000000((int64_t)(100LL));
            __yo_t_13022183722425026888 __yo_v_b = _file____User_temp_110363298228817902150;
            __yo_t_17850616293117848762 _file____User_temp_38606634602019443850 = (__yo_t_17850616293117848762){ .tag = __YO_T_17850616293117848762_WITHDRAW, .data = { .__yo_v_Withdraw = { .__yo_v_amount = 40LL } } };
            int64_t _file____User_temp_72607674212967447210 = closure_yo_id_6617565083742340608000000(&(__yo_v_a), _file____User_temp_38606634602019443850);
            int64_t _file____User_temp_13697198671472915350 = closure_yo_id_6617565083742340608000000(&(__yo_v_b), (__yo_t_17850616293117848762){ .tag = __YO_T_17850616293117848762_BALANCE });
            bool _file____User_temp_25462236972970789740 = ((_file____User_temp_13697198671472915350) == (100LL));
            yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_25462236972970789740), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"b is untouched", .len = 14 }));
            int64_t _file____User_temp_60648677298514798120 = closure_yo_id_6617565083742340608000000(&(__yo_v_a), (__yo_t_17850616293117848762){ .tag = __YO_T_17850616293117848762_BALANCE });
            bool _file____User_temp_73773283718259438730 = ((_file____User_temp_60648677298514798120) == (60LL));
            yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_73773283718259438730), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"a changed", .len = 9 }));
yo_id_4683339436075136311000004(&((__yo_v_b).__yo_v_cell));
yo_id_4683339436075136311000004(&((__yo_v_a).__yo_v_cell));
          } // end begin block
        }
        else {
          __yo_t_14092231191552492466 _file____User_temp_178491706703998347431 = yo_id_12746342897124908213000000((__yo_str){ .ptr = (const uint8_t*)"3", .len = 1 });
          bool _file____User_temp_178501448377022404641 = yo_id_14755184238843551141000000(_yo_test_idx, _file____User_temp_178491706703998347431);
yo_id_4683339436075136311000012(&(_file____User_temp_178491706703998347431));
          if (_file____User_temp_178501448377022404641) {
            { // begin block
              __yo_t_309526594765573312 _file____User_temp_6813895174062937370 = yo_id_17052300613295564722000000((int64_t)(100LL));
              __yo_t_309526594765573312 __yo_v_acct = _file____User_temp_6813895174062937370;
              __yo_t_17850616293117848762 _file____User_temp_122392479399799295480 = (__yo_t_17850616293117848762){ .tag = __YO_T_17850616293117848762_WITHDRAW, .data = { .__yo_v_Withdraw = { .__yo_v_amount = 150LL } } };
              int64_t _file____User_temp_117060804579558982800 = closure_yo_id_11595957916349958241000000(&(__yo_v_acct), _file____User_temp_122392479399799295480);
              bool _file____User_temp_178043750035994945820 = ((_file____User_temp_117060804579558982800) == (100LL));
              yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_178043750035994945820), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"refused", .len = 7 }));
              __yo_t_17850616293117848762 _file____User_temp_18207194953609858670 = (__yo_t_17850616293117848762){ .tag = __YO_T_17850616293117848762_DEPOSIT, .data = { .__yo_v_Deposit = { .__yo_v_amount = 30LL } } };
              int64_t _file____User_temp_24764693297667843030 = closure_yo_id_11595957916349958241000000(&(__yo_v_acct), _file____User_temp_18207194953609858670);
              bool _file____User_temp_82432165301813698240 = ((_file____User_temp_24764693297667843030) == (130LL));
              yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_82432165301813698240), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"still usable", .len = 12 }));
yo_id_4683339436075136311000004(&((__yo_v_acct).__yo_v_cell));
            } // end begin block
          }
          else {
            __yo_t_14092231191552492466 _file____User_temp_12746793251159249901 = yo_id_12746342897124908213000000((__yo_str){ .ptr = (const uint8_t*)"4", .len = 1 });
            bool _file____User_temp_12776370113952449051 = yo_id_14755184238843551141000000(_yo_test_idx, _file____User_temp_12746793251159249901);
yo_id_4683339436075136311000012(&(_file____User_temp_12746793251159249901));
            if (_file____User_temp_12776370113952449051) {
              { // begin block
                __yo_t_2616391141423248807 _file____User_temp_50493907047009243950 = yo_id_6508998963523541086000000((int64_t)(100LL));
                __yo_t_2616391141423248807 __yo_v_w = _file____User_temp_50493907047009243950;
                int64_t _file____User_temp_31174992964165371000 = closure_yo_id_12521173948429746662000000(&(__yo_v_w), 30LL);
                bool _file____User_temp_75240153461728864080 = ((_file____User_temp_31174992964165371000) == (70LL));
                yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_75240153461728864080), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"70", .len = 2 }));
                int64_t _file____User_temp_179969694239816248080 = closure_yo_id_12521173948429746662000000(&(__yo_v_w), 30LL);
                bool _file____User_temp_160584567566734754460 = ((_file____User_temp_179969694239816248080) == (40LL));
                yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_160584567566734754460), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"40", .len = 2 }));
                int64_t _file____User_temp_154075029919889872670 = closure_yo_id_12521173948429746662000000(&(__yo_v_w), 30LL);
                bool _file____User_temp_135665214041303654990 = ((_file____User_temp_154075029919889872670) == (10LL));
                yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_135665214041303654990), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"10", .len = 2 }));
                int64_t _file____User_temp_38600745367184795270 = closure_yo_id_12521173948429746662000000(&(__yo_v_w), 30LL);
                bool _file____User_temp_45042751009838203190 = ((_file____User_temp_38600745367184795270) == (10LL));
                yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_45042751009838203190), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"Insufficient funds", .len = 18 }));
yo_id_4683339436075136311000004(&((__yo_v_w).__yo_v_cell));
              } // end begin block
            }
            else {
              __yo_t_14092231191552492466 _file____User_temp_96012368162433624051 = yo_id_12746342897124908213000000((__yo_str){ .ptr = (const uint8_t*)"5", .len = 1 });
              bool _file____User_temp_95984198674524534981 = yo_id_14755184238843551141000000(_yo_test_idx, _file____User_temp_96012368162433624051);
yo_id_4683339436075136311000012(&(_file____User_temp_96012368162433624051));
              if (_file____User_temp_95984198674524534981) {
                { // begin block
                  __yo_t_16058403129057660583 _file____User_temp_84075498183712995080 = yo_id_6595288814116174880000000((int64_t)(42LL));
                  __yo_t_16058403129057660583 __yo_v_t = _file____User_temp_84075498183712995080;
                  int64_t _file____User_temp_77556086922448670760 = yo_id_1347265329810622308000000(__yo_v_t);
                  bool _file____User_temp_158391643046482771870 = ((_file____User_temp_77556086922448670760) == (42LL));
                  yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_158391643046482771870), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"forced", .len = 6 }));
                  int64_t _file____User_temp_167067290531762205650 = yo_id_1347265329810622308000000(__yo_v_t);
                  bool _file____User_temp_1861017526808274220 = ((_file____User_temp_167067290531762205650) == (42LL));
                  yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_1861017526808274220), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"memoized", .len = 8 }));
yo_id_4683339436075136311000002(&((__yo_v_t).__yo_v_cell));
yo_id_4683339436075136311000014(&((__yo_v_t).__yo_v_run));
                } // end begin block
              }
              else {
                __yo_t_14092231191552492466 _file____User_temp_59490621648360313891 = yo_id_12746342897124908213000000((__yo_str){ .ptr = (const uint8_t*)"6", .len = 1 });
                bool _file____User_temp_59461044785567114741 = yo_id_14755184238843551141000000(_yo_test_idx, _file____User_temp_59490621648360313891);
yo_id_4683339436075136311000012(&(_file____User_temp_59490621648360313891));
                if (_file____User_temp_59461044785567114741) {
                  { // begin block
                    __yo_t_9565944292266311575 _file____User_temp_46633328495613348600 = yo_id_11376071952501771688000000();
                    __yo_t_9565944292266311575 __yo_v_q = _file____User_temp_46633328495613348600;
                    yo_id_1479501348953641980000000(__yo_v_q, (int64_t)(7LL));
                    int64_t _file____User_temp_28253089479820330070 = yo_id_7879141541338941990000000(__yo_v_q);
                    bool _file____User_temp_137393104384696443340 = ((_file____User_temp_28253089479820330070) == (7LL));
                    yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit((bool)(_file____User_temp_137393104384696443340), (__yo_str)((__yo_str){ .ptr = (const uint8_t*)"front", .len = 5 }));
yo_id_4683339436075136311000004(&((__yo_v_q).__yo_v_front));
yo_id_4683339436075136311000004(&((__yo_v_q).__yo_v_rear));
                  } // end begin block
                }
                else {
                  fflush(stdout); fprintf(stderr, "%s\n", "yo test: YO_TEST_INDEX names no test in this batch (at ./tests/chapter-03/.yo_selftest_batch_26860_1_0.yo:17:15)");
                  __yo_abort();
                }
              }
            }
          }
        }
      }
    }
yo_id_4683339436075136311000012(&(_yo_test_idx));
    goto __yo_m134295_0_end;
  }
  __yo_m134295_0_a0: ;
  {
    fflush(stdout); fprintf(stderr, "%s\n", "yo test: YO_TEST_INDEX is not set (this runtime did not forward the environment), so no test ran (at ./tests/chapter-03/.yo_selftest_batch_26860_1_0.yo:19:16)");
    __yo_abort();
    goto __yo_m134295_0_end;
  }
  __yo_m134295_0_end: ;
}
static inline __yo_t_6212934898367896954 __yo_fs_3667626032721684636(__yo_str __yo_v_name) {
  __yo_t_13116959552353239573 _file____User_temp_65864908802797752961;
  __yo_t_14092231191552492466 _file____User_temp_59317372034089468011 = yo_id_12746342897124908213000000(__yo_v_name);
  __yo_t_13368308610582751627 _file____User_temp_96996997806213116633 = yo_id_6358122206287746918000000(_file____User_temp_59317372034089468011);
yo_id_4683339436075136311000012(&(_file____User_temp_59317372034089468011));
  {
    if (!((_file____User_temp_96996997806213116633).tag == __YO_T_13368308610582751627_OK)) goto __yo_m414380_0_a0;
    __yo_t_13116959552353239573 __yo_v_b = _file____User_temp_96996997806213116633.data.__yo_v_Ok.__yo_v_value;
    _file____User_temp_65864908802797752961 = __yo_v_b;
    goto __yo_m414380_0_end;
  }
  __yo_m414380_0_a0: ;
  {
    __yo_t_6212934898367896954 _file____User_temp_115425109558288980851 = (__yo_t_6212934898367896954){ .tag = __YO_T_6212934898367896954_ERR, .data = { .__yo_v_Err = { .__yo_v_error = __YO_T_1758938953183718355_NOTPRESENT } } };
    __yo_t_6212934898367896954 _file____User_temp_121695415465115019511 = _file____User_temp_115425109558288980851;
    return _file____User_temp_121695415465115019511;
    goto __yo_m414380_0_end;
  }
  __yo_m414380_0_end: ;
  __yo_t_13116959552353239573 __yo_v_name_bytes = _file____User_temp_65864908802797752961;
  uint8_t* _file____User_temp_175651791758929278191 = yo_id_1003819649108506885000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_enum_std__prelude_Call_s2_r7934c2_n215_value___u8_(__yo_v_name_bytes);
  uint8_t* _file____User_temp_182257118858804979801 = yo_id_11981414230504287334000000_rtparam0_enum_std__prelude_Call_s2_r7934c2_n215_value___u8__ret___u8_(_file____User_temp_175651791758929278191);
  uint8_t* __yo_v_name_cstr = _file____User_temp_182257118858804979801;
  char* _file____User_temp_77737228356995837411 = ((char*)(char const*){ getenv(((char*)(__yo_v_name_cstr))) });
  char* __yo_v_val_ptr = _file____User_temp_77737228356995837411;
  __yo_t_6212934898367896954 _file____User_temp_60806756828705906561;
  if (__yo_v_val_ptr != NULL) {
    char* __yo_v_ptr = __yo_v_val_ptr;
    size_t _file____User_temp_58050297277306788251 = strlen(__yo_v_ptr);
    size_t __yo_v_len = _file____User_temp_58050297277306788251;
    if (((__yo_v_len) == (0ULL))) {
      __yo_t_14092231191552492466 _file____User_temp_145141493100298696621 = yo_id_6647195077593841679000000();
      __yo_t_6212934898367896954 _file____User_temp_150560447153569368231 = (__yo_t_6212934898367896954){ .tag = __YO_T_6212934898367896954_OK, .data = { .__yo_v_Ok = { .__yo_v_value = _file____User_temp_145141493100298696621 } } };
      // Drop local variables before early return
yo_id_4683339436075136311000012(&(__yo_v_name_bytes));
      return _file____User_temp_150560447153569368231;
    }
    else {
    }
    __yo_t_13116959552353239573 _file____User_temp_103898735284077322451 = __yo_fs_9921231120074935527(__yo_v_len, (__yo_t_17410843469008233236){ .tag = __YO_T_17410843469008233236_NONE });
    __yo_t_13116959552353239573 __yo_v_bytes = _file____User_temp_103898735284077322451;
    yo_id_9251735934721745642000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1___u8__rtparam2_usize_ret_unit((&(__yo_v_bytes)), ((uint8_t*)(__yo_v_ptr)), __yo_v_len);
    __yo_t_6212934898367896954 _file____User_temp_73029513041531684331;
    __yo_t_13128077964239371372 _file____User_temp_166061126999031726013 = yo_id_4003908230781749092000000(__yo_v_bytes);
    {
      if (!((_file____User_temp_166061126999031726013).tag == __YO_T_13128077964239371372_OK)) goto __yo_m414518_0_a0;
      __yo_t_14092231191552492466 __yo_pat___yo_v_v = _file____User_temp_166061126999031726013.data.__yo_v_Ok.__yo_v_value;
      __yo_t_14092231191552492466 __yo_v_v = __yo_pat___yo_v_v;
      __yo_t_6212934898367896954 _file____User_temp_19416842281978138663 = (__yo_t_6212934898367896954){ .tag = __YO_T_6212934898367896954_OK, .data = { .__yo_v_Ok = { .__yo_v_value = __yo_v_v } } };
      _file____User_temp_73029513041531684331 = _file____User_temp_19416842281978138663;
      goto __yo_m414518_0_end;
    }
    __yo_m414518_0_a0: ;
    {
      _file____User_temp_73029513041531684331 = (__yo_t_6212934898367896954){ .tag = __YO_T_6212934898367896954_ERR, .data = { .__yo_v_Err = { .__yo_v_error = __YO_T_1758938953183718355_NOTUNICODE } } };
      goto __yo_m414518_0_end;
    }
    __yo_m414518_0_end: ;
    _file____User_temp_60806756828705906561 = _file____User_temp_73029513041531684331;
  } else {
    _file____User_temp_60806756828705906561 = (__yo_t_6212934898367896954){ .tag = __YO_T_6212934898367896954_ERR, .data = { .__yo_v_Err = { .__yo_v_error = __YO_T_1758938953183718355_NOTPRESENT } } };
  }
  __yo_t_6212934898367896954 __yo_scope_ret = _file____User_temp_60806756828705906561;
yo_id_4683339436075136311000012(&(__yo_v_name_bytes));
  return __yo_scope_ret;
}
static inline __yo_t_13368308610582751627 yo_id_6358122206287746918000000(__yo_t_14092231191552492466 __yo_v_self) {
  size_t _file____User_temp_95656664293831777540 = yo_id_14675770019511749956000000(__yo_v_self);
  size_t __yo_v_n = _file____User_temp_95656664293831777540;
  size_t __yo_v_i = 0ULL;
  while (true) {
    if (!(((__yo_v_i) < (__yo_v_n)))) {
      break;
    }
    { // begin block (loop body)
    uint8_t _file____User_temp_21367478999638990210 = yo_id_14860696990459683709000000(__yo_v_self, __yo_v_i);
    if (((_file____User_temp_21367478999638990210) == (0))) {
      __yo_t_12552553272877905887 _file____User_temp_138962695810025817440 = (__yo_t_12552553272877905887){ .tag = __YO_T_12552553272877905887_INTERIORNUL, .data = { .__yo_v_InteriorNul = { .__yo_v_index = __yo_v_i } } };
      __yo_t_13368308610582751627 _file____User_temp_132443284548761493120 = (__yo_t_13368308610582751627){ .tag = __YO_T_13368308610582751627_ERR, .data = { .__yo_v_Err = { .__yo_v_error = _file____User_temp_138962695810025817440 } } };
      return _file____User_temp_132443284548761493120;
    }
    else {
    }
    size_t _file____User_temp_170334887481645302720; memcpy(&_file____User_temp_170334887481645302720, &(__yo_v_i), sizeof(_file____User_temp_170334887481645302720)); // Save old value by bytes
    __yo_v_i = (__yo_add_chk_u64((__yo_v_i), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/string/string.yo", 502, 14));
    } // end begin block (loop body)
  }
  loop_impl_String_r85c4_n0:;
  __yo_t_13116959552353239573 _file____User_temp_1286882725584547360 = yo_id_9728679674106214903000000(__yo_v_self);
  __yo_t_13368308610582751627 _file____User_temp_176144493989504421070 = (__yo_t_13368308610582751627){ .tag = __YO_T_13368308610582751627_OK, .data = { .__yo_v_Ok = { .__yo_v_value = _file____User_temp_1286882725584547360 } } };
  return _file____User_temp_176144493989504421070;
}
static inline size_t yo_id_14675770019511749956000000(__yo_t_14092231191552492466 __yo_v_self) {
  size_t _file____User_temp_170574592505852377351 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_v_self);
  return _file____User_temp_170574592505852377351;
}
static inline size_t yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_t_13116959552353239573 __yo_v_self) {
  size_t _file____User_temp_127785135387920041860 = __yo_v_self._length;
  return _file____User_temp_127785135387920041860;
  __yo_abort();  // unreachable: a statement before the tail diverges on every path
}
static inline uint8_t yo_id_14860696990459683709000000(__yo_t_14092231191552492466 __yo_v_self, size_t __yo_v_index) {
  __yo_t_13116959552353239573* __yo_v_b = (&(__yo_v_self));
  uint8_t _file____User_temp_39299216311319397580;
  __yo_t_17153786837810894995 _file____User_temp_84890620923225253820 = yo_id_4318159412009959034000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_enum_std__prelude_Call_s2_r7934c2_n224_value__u8(__yo_v_b, __yo_v_index);
  __yo_t_9291305847780690954 _file____User_temp_93513015952477757161 = yo_id_16408561670303475659000000_rtparam0_enum_std__prelude_Call_s2_r7934c2_n224_value__u8_ret_enum_std__prelude_Call_s2_r7934c2_n177_value_u8(_file____User_temp_84890620923225253820);
  switch ((_file____User_temp_93513015952477757161).tag) {
  case __YO_T_9291305847780690954_SOME: {
    uint8_t __yo_pat___yo_v_v = _file____User_temp_93513015952477757161.data.__yo_v_Some.__yo_v_value;
    uint8_t __yo_v_v = __yo_pat___yo_v_v;
    _file____User_temp_39299216311319397580 = __yo_v_v;
    break;
    break;
  }
  case __YO_T_9291305847780690954_NONE: {
    fflush(stdout); fprintf(stderr, "%s\n", "String.byte_at: index out of bounds (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/string/string.yo:699:16)");
    __yo_abort();
    _file____User_temp_39299216311319397580 = (*((uint8_t*)NULL));
    break;
    break;
  }
  }
  return _file____User_temp_39299216311319397580;
}
static inline __yo_t_9291305847780690954 yo_id_16408561670303475659000000_rtparam0_enum_std__prelude_Call_s2_r7934c2_n224_value__u8_ret_enum_std__prelude_Call_s2_r7934c2_n177_value_u8(__yo_t_17153786837810894995 __yo_v_self) {
  __yo_t_9291305847780690954 _file____User_temp_167434998503964760730;
  switch ((__yo_v_self).tag) {
  case __YO_T_17153786837810894995_SOME: {
    uint8_t* __yo_v_r = ((uint8_t*)(__yo_v_self.data.__yo_v_Some.__yo_v_value));
    __yo_t_9291305847780690954 _file____User_temp_76432179124658458601 = (__yo_t_9291305847780690954){ .tag = __YO_T_9291305847780690954_SOME, .data = { .__yo_v_Some = { .__yo_v_value = (*__yo_v_r) } } };
    _file____User_temp_167434998503964760730 = _file____User_temp_76432179124658458601;
    break;
    break;
  }
  case __YO_T_17153786837810894995_NONE: {
    _file____User_temp_167434998503964760730 = (__yo_t_9291305847780690954){ .tag = __YO_T_9291305847780690954_NONE };
    break;
    break;
  }
  }
  return _file____User_temp_167434998503964760730;
}
static inline __yo_t_17153786837810894995 yo_id_4318159412009959034000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_enum_std__prelude_Call_s2_r7934c2_n224_value__u8(__yo_t_13116959552353239573* __yo_v_self, size_t __yo_v_index) {
  __yo_t_17153786837810894995 _file____User_temp_71192093114547332930;
  if (((__yo_v_index) >= ((*__yo_v_self)._length))) {
    _file____User_temp_71192093114547332930 = (__yo_t_17153786837810894995){ .tag = __YO_T_17153786837810894995_NONE };
  }
  else {
    __yo_t_17153786837810894995 _file____User_temp_71874010431301594381;
    uint8_t* _file____User_temp_163185376182315145600 = (*__yo_v_self)._ptr;
    if (_file____User_temp_163185376182315145600 != NULL) {
      uint8_t* _ptr = _file____User_temp_163185376182315145600;
      __yo_t_17153786837810894995 _file____User_temp_143896628823978218181 = (__yo_t_17153786837810894995){ .tag = __YO_T_17153786837810894995_SOME, .data = { .__yo_v_Some = { .__yo_v_value = (&((*(_ptr + __yo_v_index)))) } } };
      _file____User_temp_71874010431301594381 = _file____User_temp_143896628823978218181;
    } else {
      _file____User_temp_71874010431301594381 = (__yo_t_17153786837810894995){ .tag = __YO_T_17153786837810894995_NONE };
    }
    _file____User_temp_71192093114547332930 = _file____User_temp_71874010431301594381;
  }
  return _file____User_temp_71192093114547332930;
}
static inline __yo_t_13116959552353239573 yo_id_9728679674106214903000000(__yo_t_14092231191552492466 __yo_v_self) {
  size_t _file____User_temp_124384182948119561721 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_v_self);
  size_t __yo_v_bytes_len = _file____User_temp_124384182948119561721;
  __yo_t_13116959552353239573 _file____User_temp_89297230804743660590 = __yo_fs_9921231120074935527((__yo_add_chk_u64((__yo_v_bytes_len), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/string/string.yo", 513, 67)), (__yo_t_17410843469008233236){ .tag = __YO_T_17410843469008233236_NONE });
  __yo_t_13116959552353239573 __yo_v_bytes_with_null = _file____User_temp_89297230804743660590;
  uint8_t* _file____User_temp_148942577794944751272 = yo_id_1003819649108506885000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_enum_std__prelude_Call_s2_r7934c2_n215_value___u8_(__yo_v_self);
  if (_file____User_temp_148942577794944751272 != NULL) {
    uint8_t* __yo_v_src = _file____User_temp_148942577794944751272;
    yo_id_9251735934721745642000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1___u8__rtparam2_usize_ret_unit((&(__yo_v_bytes_with_null)), __yo_v_src, __yo_v_bytes_len);
  } else {
  }
  yo_id_9429812422874690190000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_u8_ret_unit((&(__yo_v_bytes_with_null)), 0);
  return __yo_v_bytes_with_null;
  __yo_abort();  // unreachable: a statement before the tail diverges on every path
}
static inline __yo_t_13116959552353239573 __yo_fs_9921231120074935527(size_t __yo_v_cap, __yo_t_17410843469008233236 __yo_v_alloc) {
  __yo_t_13116959552353239573 _file____User_temp_55679590578616528410;
  switch ((__yo_v_alloc).tag) {
  case __YO_T_17410843469008233236_SOME: {
    __yo_t_7699511410006160807 __yo_pat___yo_v_a = __yo_v_alloc.data.__yo_v_Some.__yo_v_value;
    __yo_t_7699511410006160807 __yo_v_a = __yo_pat___yo_v_a;
    __yo_t_13116959552353239573 _file____User_temp_126421791869369916321 = __yo_fs_6037396210698305352(__yo_v_a, __yo_v_cap);
    _file____User_temp_55679590578616528410 = _file____User_temp_126421791869369916321;
    break;
    break;
  }
  case __YO_T_17410843469008233236_NONE: {
    __yo_t_13116959552353239573 _file____User_temp_49712351907734544891;
    if (((__yo_v_cap) == (0ULL))) {
      __yo_t_13116959552353239573 _file____User_temp_174470879974204291061 = __yo_fs_12543311846635217515((__yo_t_17410843469008233236){ .tag = __YO_T_17410843469008233236_NONE });
      _file____User_temp_49712351907734544891 = _file____User_temp_174470879974204291061;
    }
    else {
      bool __yo_sc_impl_ArrayList_r190c37_n0 = true;
      bool _file____User_temp_98801448773963860060 = yo_id_12036870946230516009000000_u8_id_u8_rtparam0_Type_rtparam1_usize_ret_bool((size_t)(__yo_v_cap));
      if (!(_file____User_temp_98801448773963860060)) {
        __yo_sc_impl_ArrayList_r190c37_n0 = ((__yo_v_cap) > (9223372036854775807ULL));
      }
      if (__yo_sc_impl_ArrayList_r190c37_n0) {
        fflush(stdout); fprintf(stderr, "%s\n", "ArrayList.with_capacity: capacity overflow (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:254:11)");
        __yo_abort();
        _file____User_temp_49712351907734544891 = (*((__yo_t_13116959552353239573*)NULL));
      }
      else {
        size_t _file____User_temp_152628511655202262090 = (__yo_mul_chk_u64((1ULL), (__yo_v_cap), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 259, 43));
        void* _file____User_temp_165667334177730910730 = __yo_malloc(_file____User_temp_152628511655202262090);
        void* __yo_v_ptr_result = _file____User_temp_165667334177730910730;
        __yo_t_13116959552353239573 _file____User_temp_83477530729613067790;
        if (__yo_v_ptr_result != NULL) {
          void* __yo_pat__ptr = __yo_v_ptr_result;
          void* _ptr = __yo_pat__ptr;
          uint8_t* _file____User_temp_74785349406817660190 = ((uint8_t*)(_ptr));
          __yo_t_13116959552353239573 _file____User_temp_172751712510334228981 = (__yo_t_13116959552353239573){ ._ptr = _file____User_temp_74785349406817660190, ._length = 0ULL, ._capacity = __yo_v_cap };
          _file____User_temp_83477530729613067790 = _file____User_temp_172751712510334228981;
        } else {
          fflush(stdout); fprintf(stderr, "%s\n", "malloc returned None (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:268:22)");
          __yo_abort();
          _file____User_temp_83477530729613067790 = (*((__yo_t_13116959552353239573*)NULL));
        }
        _file____User_temp_49712351907734544891 = _file____User_temp_83477530729613067790;
      }
    }
    _file____User_temp_55679590578616528410 = _file____User_temp_49712351907734544891;
    break;
    break;
  }
  }
  __yo_t_13116959552353239573 __yo_contract_ret_2 = _file____User_temp_55679590578616528410;
  bool _file____User_temp_16176218057978473511;
  { // begin block
    size_t _file____User_temp_16108554112391614320 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_contract_ret_2);
    _file____User_temp_16176218057978473511 = ((_file____User_temp_16108554112391614320) == (0ULL));
  } // end begin block
  if (_file____User_temp_16176218057978473511) {
  }
  else {
    fflush(stdout); fprintf(stderr, "%s\n", "ensures failed: (r.len)() == usize(0) (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:240:90)");
    __yo_abort();
  }
  return __yo_contract_ret_2;
}
static inline __yo_t_13116959552353239573 __yo_fs_6037396210698305352(__yo_t_7699511410006160807 __yo_v_a, size_t __yo_v_cap) {
  __yo_t_13116959552353239573 _file____User_temp_147575310849925920000;
  bool __yo_sc_impl_ArrayList_r215c35_n0 = true;
  bool _file____User_temp_68578853241819420140 = yo_id_12036870946230516009000000_u8_id_u8_rtparam0_Type_rtparam1_usize_ret_bool((size_t)(__yo_v_cap));
  if (!(_file____User_temp_68578853241819420140)) {
    __yo_sc_impl_ArrayList_r215c35_n0 = ((__yo_v_cap) > (9223372036854775807ULL));
  }
  if (__yo_sc_impl_ArrayList_r215c35_n0) {
    fflush(stdout); fprintf(stderr, "%s\n", "ArrayList.with_capacity: capacity overflow (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:279:9)");
    __yo_abort();
    _file____User_temp_147575310849925920000 = (*((__yo_t_13116959552353239573*)NULL));
  }
  else {
    size_t _file____User_temp_45128035022250401631 = (__yo_mul_chk_u64((1ULL), (__yo_v_cap), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 282, 81));
    size_t __yo_v_bytes = _file____User_temp_45128035022250401631;
    size_t _file____User_temp_150069278243117412140 = __yo_v_cap;
    size_t __yo_v_tagged_cap = _file____User_temp_150069278243117412140;
    __yo_t_13116959552353239573 _file____User_temp_151241779919391099440;
    void* _file____User_temp_79470514684920268031 = yo_id_9902328070510561671000000(__yo_v_a, __yo_v_bytes, 1ULL);
    if (_file____User_temp_79470514684920268031 != NULL) {
      void* __yo_v_p = _file____User_temp_79470514684920268031;
      uint8_t* _file____User_temp_66623218355172919630 = ((uint8_t*)(__yo_v_p));
      __yo_t_13116959552353239573 _file____User_temp_4892777168734445821 = (__yo_t_13116959552353239573){ ._ptr = _file____User_temp_66623218355172919630, ._length = 0ULL, ._capacity = ((__yo_v_tagged_cap) | (-9223372036854775808ULL)) };
      _file____User_temp_151241779919391099440 = _file____User_temp_4892777168734445821;
    } else {
      fflush(stdout); fprintf(stderr, "%s\n", "ArrayList.with_capacity: allocation failed (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:292:20)");
      __yo_abort();
      _file____User_temp_151241779919391099440 = (*((__yo_t_13116959552353239573*)NULL));
    }
    _file____User_temp_147575310849925920000 = _file____User_temp_151241779919391099440;
  }
  return _file____User_temp_147575310849925920000;
}
static inline bool yo_id_12036870946230516009000000_u8_id_u8_rtparam0_Type_rtparam1_usize_ret_bool(size_t __yo_v_count) {
  bool _file____User_temp_71840980795848350811 = ((__yo_v_count) > ((__yo_div_guard_u((unsigned long long)(1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 73, 34), ((SIZE_MAX) / (1ULL)))));
  return _file____User_temp_71840980795848350811;
}
static inline void* yo_id_9902328070510561671000000(__yo_t_7699511410006160807 __yo_v_self, size_t __yo_v_size, size_t __yo_v_align) {
  void* _file____User_temp_130698862118597110750;
  bool _file____User_temp_22859354262464713592 = yo_id_15433023658911284712000000((size_t)(__yo_v_align));
  if ((!(_file____User_temp_22859354262464713592))) {
    _file____User_temp_130698862118597110750 = NULL;
  }
  else {
    size_t _file____User_temp_50481670032772742673 = yo_id_7750638085373670505000000((size_t)(__yo_v_align));
    if (((__yo_v_size) > ((__yo_sub_chk_u64((SIZE_MAX), (_file____User_temp_50481670032772742673), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 336, 25))))) {
      _file____User_temp_130698862118597110750 = NULL;
    }
    else {
      void* _file____User_temp_71619309059002359051;
      void* _file____User_temp_141567949772141683620 = __yo_v_self.__yo_v_ctx;
      size_t _file____User_temp_160875670826612260841 = yo_id_7750638085373670505000000((size_t)(__yo_v_align));
      size_t _file____User_temp_160895374074986017460 = (__yo_add_chk_u64((__yo_v_size), (_file____User_temp_160875670826612260841), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 338, 44));
      size_t _file____User_temp_154461834671867941990 = yo_id_7750638085373670505000000((size_t)(__yo_v_align));
      void* _file____User_temp_129735247525056950044 = (((void* (*)(void*, size_t, size_t))(*__yo_v_self.__yo_v_vtable).__yo_v_alloc)((void*)(_file____User_temp_141567949772141683620), (size_t)(_file____User_temp_160895374074986017460), (size_t)(_file____User_temp_154461834671867941990)));
      if (_file____User_temp_129735247525056950044 != NULL) {
        void* __yo_v_raw = _file____User_temp_129735247525056950044;
        size_t _file____User_temp_87887525947973030010 = yo_id_7750638085373670505000000((size_t)(__yo_v_align));
        void* _file____User_temp_81397647569036776401 = yo_id_11155718705068854588000000((void*)(__yo_v_raw), (size_t)(_file____User_temp_87887525947973030010), __yo_v_self);
        _file____User_temp_71619309059002359051 = _file____User_temp_81397647569036776401;
      } else {
        _file____User_temp_71619309059002359051 = NULL;
      }
      _file____User_temp_130698862118597110750 = _file____User_temp_71619309059002359051;
    }
  }
  return _file____User_temp_130698862118597110750;
}
static inline bool yo_id_14445606791218719323000000_bool_id_bool_rtparam0_bool_ret_bool(bool __yo_v_self) {
  return (!(__yo_v_self));
}
static inline bool yo_id_15433023658911284712000000(size_t __yo_v_align) {
  bool __yo_sc_aligned_free_s2_r11c64_n0 = false;
  if (((__yo_v_align) != (0ULL))) {
    size_t __yo_seq_0 = __yo_v_align;
    __yo_sc_aligned_free_s2_r11c64_n0 = ((((__yo_seq_0) & ((__yo_sub_chk_u64((__yo_v_align), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 194, 85))))) == (0ULL));
  }
  return __yo_sc_aligned_free_s2_r11c64_n0;
}
static inline size_t yo_id_7750638085373670505000000(size_t __yo_v_align) {
  size_t _file____User_temp_110917502982024400740;
  if (((__yo_v_align) > (16ULL))) {
    _file____User_temp_110917502982024400740 = __yo_v_align;
  }
  else {
    _file____User_temp_110917502982024400740 = 16ULL;
  }
  return _file____User_temp_110917502982024400740;
}
static inline void* yo_id_11155718705068854588000000(void* __yo_v_raw, size_t __yo_v_span, __yo_t_7699511410006160807 __yo_v_owner) {
  void* __yo_v_p = ((void*)((((uint8_t*)(__yo_v_raw)) + __yo_v_span)));
  __yo_t_12859176404312516099* _file____User_temp_59822074845723822580 = yo_id_15089353719853882373000000((void*)(__yo_v_p));
  void* __yo_seq_0 = __yo_v_owner.__yo_v_ctx;
  __yo_t_12859176404312516099 _file____User_temp_11576870905625325400 = (__yo_t_12859176404312516099){ .__yo_v_ctx = __yo_seq_0, .__yo_v_vtable = __yo_v_owner.__yo_v_vtable };
  __yo_t_12859176404312516099* __yo_place_ptr_167053 = &((*_file____User_temp_59822074845723822580)); // Evaluate the place once
  __yo_t_12859176404312516099 _file____User_temp_11558487071205421980; memcpy(&_file____User_temp_11558487071205421980, __yo_place_ptr_167053, sizeof(_file____User_temp_11558487071205421980)); // Save old value by bytes through the place pointer
  (*__yo_place_ptr_167053) = _file____User_temp_11576870905625325400;
  void* _file____User_temp_14269988769635222700 = __yo_v_p;
  return _file____User_temp_14269988769635222700;
}
static inline __yo_t_12859176404312516099* yo_id_15089353719853882373000000(void* __yo_v_ptr) {
  return ((__yo_t_12859176404312516099*)((((uint8_t*)(__yo_v_ptr)) - 16ULL)));
}
static inline __yo_t_13116959552353239573 __yo_fs_12543311846635217515(__yo_t_17410843469008233236 __yo_v_alloc) {
  __yo_t_13116959552353239573 _file____User_temp_95586939873027038740;
  switch ((__yo_v_alloc).tag) {
  case __YO_T_17410843469008233236_NONE: {
    _file____User_temp_95586939873027038740 = (__yo_t_13116959552353239573){ ._ptr = NULL, ._length = 0ULL, ._capacity = 0ULL };
    break;
    break;
  }
  case __YO_T_17410843469008233236_SOME: {
    __yo_t_7699511410006160807 __yo_pat___yo_v_a = __yo_v_alloc.data.__yo_v_Some.__yo_v_value;
    __yo_t_7699511410006160807 __yo_v_a = __yo_pat___yo_v_a;
    __yo_t_13116959552353239573 _file____User_temp_47298350994468653231 = __yo_fs_6037396210698305352(__yo_v_a, 0ULL);
    _file____User_temp_95586939873027038740 = _file____User_temp_47298350994468653231;
    break;
    break;
  }
  }
  __yo_t_13116959552353239573 __yo_contract_ret_1 = _file____User_temp_95586939873027038740;
  bool _file____User_temp_154291290011327061971;
  { // begin block
    size_t _file____User_temp_135901089420184344030 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_contract_ret_1);
    _file____User_temp_154291290011327061971 = ((_file____User_temp_135901089420184344030) == (0ULL));
  } // end begin block
  if (_file____User_temp_154291290011327061971) {
  }
  else {
    fflush(stdout); fprintf(stderr, "%s\n", "ensures failed: (r.len)() == usize(0) (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:199:67)");
    __yo_abort();
  }
  return __yo_contract_ret_1;
}
static inline uint8_t* yo_id_1003819649108506885000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_enum_std__prelude_Call_s2_r7934c2_n215_value___u8_(__yo_t_13116959552353239573 __yo_v_self) {
  return __yo_v_self._ptr;
}
static inline void yo_id_9251735934721745642000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1___u8__rtparam2_usize_ret_unit(__yo_t_13116959552353239573* __yo_v_self, uint8_t* __yo_v_src, size_t __yo_v_count) {
  if (((__yo_v_count) == (0ULL))) {
  }
  else {
    yo_id_11835613590974686798000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_unit(__yo_v_self, (__yo_add_chk_u64(((*__yo_v_self)._length), (__yo_v_count), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 861, 49)));
    uint8_t* _file____User_temp_164890593102352041700 = (*__yo_v_self)._ptr;
    if (_file____User_temp_164890593102352041700 != NULL) {
      uint8_t* __yo_v_dst_base = _file____User_temp_164890593102352041700;
      void* __yo_v_dst = ((void*)((__yo_v_dst_base + (*__yo_v_self)._length)));
      void* __yo_seq_0 = ((void*)(__yo_v_src));
      size_t _file____User_temp_109977374850644750920 = (__yo_mul_chk_u64((__yo_v_count), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 866, 54));
      ((void*)(void const*){ memcpy(__yo_v_dst, __yo_seq_0, _file____User_temp_109977374850644750920) });
      size_t _file____User_temp_50817835621614836220; memcpy(&_file____User_temp_50817835621614836220, &((*__yo_v_self)._length), sizeof(_file____User_temp_50817835621614836220)); // Save old value by bytes
      (*__yo_v_self)._length = (__yo_add_chk_u64(((*__yo_v_self)._length), (__yo_v_count), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 867, 42));
    } else {
      fflush(stdout); fprintf(stderr, "%s\n", "ArrayList.extend_from_ptr: no ptr after ensure_total_capacity (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:869:20)");
      __yo_abort();
    }
  }
}
static inline void yo_id_11835613590974686798000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_unit(__yo_t_13116959552353239573* __yo_v_self, size_t __yo_v_min_cap) {
  size_t _file____User_temp_121444052768652322741 = yo_id_13001746359699424110000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize((*__yo_v_self));
  if (((__yo_v_min_cap) <= (_file____User_temp_121444052768652322741))) {
  }
  else {
    bool __yo_sc_impl_ArrayList_r755c39_n0 = true;
    bool _file____User_temp_156927211484123022370 = yo_id_12036870946230516009000000_u8_id_u8_rtparam0_Type_rtparam1_usize_ret_bool((size_t)(__yo_v_min_cap));
    if (!(_file____User_temp_156927211484123022370)) {
      __yo_sc_impl_ArrayList_r755c39_n0 = ((__yo_v_min_cap) > (9223372036854775807ULL));
    }
    if (__yo_sc_impl_ArrayList_r755c39_n0) {
      fflush(stdout); fprintf(stderr, "%s\n", "ArrayList.ensure_total_capacity: capacity overflow (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:819:9)");
      __yo_abort();
    }
    else {
      size_t _file____User_temp_71308876648185952790;
      size_t _file____User_temp_117231817922013519960 = yo_id_13001746359699424110000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize((*__yo_v_self));
      if (((_file____User_temp_117231817922013519960) == (0ULL))) {
        _file____User_temp_71308876648185952790 = __yo_v_min_cap;
      }
      else {
        size_t _file____User_temp_142700691241570240230 = yo_id_13001746359699424110000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize((*__yo_v_self));
        size_t __yo_v_cap = _file____User_temp_142700691241570240230;
        while (true) {
          if (!(((__yo_v_cap) < (__yo_v_min_cap)))) {
            break;
          }
          { // begin block (loop body)
          size_t _file____User_temp_5446796623652355360; memcpy(&_file____User_temp_5446796623652355360, &(__yo_v_cap), sizeof(_file____User_temp_5446796623652355360)); // Save old value by bytes
          size_t _file____User_temp_46270385266715610;
          if (((__yo_v_cap) > (4611686018427387903ULL))) {
            _file____User_temp_46270385266715610 = __yo_v_min_cap;
          }
          else {
            _file____User_temp_46270385266715610 = (__yo_mul_chk_u64((__yo_v_cap), (2ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 832, 30));
          }
          __yo_v_cap = _file____User_temp_46270385266715610;
          } // end begin block (loop body)
        }
        loop_impl_ArrayList_r766c12_n0:;
        _file____User_temp_71308876648185952790 = __yo_v_cap;
      }
      size_t __yo_v_new_capacity = _file____User_temp_71308876648185952790;
      void* _file____User_temp_139586056953106975100 = yo_id_17897212736921192361000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_enum_std__prelude_cast_s2_r8420c2_n0_value___void_(__yo_v_self, (__yo_mul_chk_u64((1ULL), (__yo_v_new_capacity), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 838, 53)));
      void* __yo_v_new_some_ptr = _file____User_temp_139586056953106975100;
      if (__yo_v_new_some_ptr != NULL) {
        void* __yo_v_new_ptr = __yo_v_new_some_ptr;
        uint8_t* _file____User_temp_176565575528052183520; memcpy(&_file____User_temp_176565575528052183520, &((*__yo_v_self)._ptr), sizeof(_file____User_temp_176565575528052183520)); // Save old value by bytes
        uint8_t* _file____User_temp_176507873157815023740 = ((uint8_t*)(__yo_v_new_ptr));
        (*__yo_v_self)._ptr = _file____User_temp_176507873157815023740;
        yo_id_13742367354651633181000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_unit(__yo_v_self, __yo_v_new_capacity);
      } else {
        fflush(stdout); fprintf(stderr, "%s\n", "ArrayList.ensure_total_capacity: allocation failed (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:845:20)");
        __yo_abort();
      }
    }
  }
}
static inline size_t yo_id_13001746359699424110000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_t_13116959552353239573 __yo_v_self) {
  return ((__yo_v_self._capacity) & (9223372036854775807ULL));
}
static inline void* yo_id_17897212736921192361000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_enum_std__prelude_cast_s2_r8420c2_n0_value___void_(__yo_t_13116959552353239573* __yo_v_self, size_t __yo_v_bytes) {
  void* _file____User_temp_120782052765527112090;
  uint8_t* _file____User_temp_113059856104568792270 = (*__yo_v_self)._ptr;
  if (_file____User_temp_113059856104568792270 != NULL) {
    uint8_t* __yo_v_old_ptr = _file____User_temp_113059856104568792270;
    void* _file____User_temp_179421924630887981121;
    bool _file____User_temp_151367432358068095861 = yo_id_13656648252763140550000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_bool((*__yo_v_self));
    if (_file____User_temp_151367432358068095861) {
      void* __yo_seq_0 = ((void*)(__yo_v_old_ptr));
      size_t _file____User_temp_169757544988280556920 = yo_id_17528026761024568453000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize((*__yo_v_self));
      void* _file____User_temp_139554433359357118901 = yo_id_16178049791213541497000000(__yo_seq_0, _file____User_temp_169757544988280556920, __yo_v_bytes, 1ULL);
      _file____User_temp_179421924630887981121 = _file____User_temp_139554433359357118901;
    }
    else {
      void* _file____User_temp_42846614257061908060 = ((void*)(__yo_v_old_ptr));
      _file____User_temp_179421924630887981121 = __yo_realloc(_file____User_temp_42846614257061908060, __yo_v_bytes);
    }
    _file____User_temp_120782052765527112090 = _file____User_temp_179421924630887981121;
  } else {
    _file____User_temp_120782052765527112090 = __yo_malloc(__yo_v_bytes);
  }
  return _file____User_temp_120782052765527112090;
}
static inline bool yo_id_13656648252763140550000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_bool(__yo_t_13116959552353239573 __yo_v_self) {
  return ((((__yo_v_self._capacity) & (-9223372036854775808ULL))) != (0ULL));
}
static inline void* yo_id_16178049791213541497000000(void* __yo_v_ptr, size_t __yo_v_old_size, size_t __yo_v_new_size, size_t __yo_v_align) {
  void* _file____User_temp_112706408233624544260;
  size_t _file____User_temp_158314689005842770423 = yo_id_7750638085373670505000000((size_t)(__yo_v_align));
  if (((__yo_v_new_size) > ((__yo_sub_chk_u64((SIZE_MAX), (_file____User_temp_158314689005842770423), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 349, 29))))) {
    _file____User_temp_112706408233624544260 = NULL;
  }
  else {
    __yo_t_12859176404312516099* _file____User_temp_96892394278122257760 = yo_id_15089353719853882373000000((void*)(__yo_v_ptr));
    __yo_t_12859176404312516099 _file____User_temp_103316192008216276020 = (*_file____User_temp_96892394278122257760);
    __yo_t_12859176404312516099 __yo_v_owner = _file____User_temp_103316192008216276020;
    size_t _file____User_temp_82869281315592750250 = yo_id_7750638085373670505000000((size_t)(__yo_v_align));
    size_t __yo_v_span = _file____User_temp_82869281315592750250;
    void* _file____User_temp_101720966584662062970;
    void* _file____User_temp_7246478111364578150 = __yo_v_owner.__yo_v_ctx;
    void* _file____User_temp_153882296588882833050 = yo_id_11880072960447340710000000((void*)(__yo_v_ptr), (size_t)(__yo_v_align));
    void* _file____User_temp_147372802922503079700 = _file____User_temp_153882296588882833050;
    size_t _file____User_temp_38388308787803999030 = (__yo_add_chk_u64((__yo_v_old_size), (__yo_v_span), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 355, 82));
    size_t _file____User_temp_45003421541168886290 = (__yo_add_chk_u64((__yo_v_new_size), (__yo_v_span), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 355, 99));
    void* _file____User_temp_178800330700360079324 = (((void* (*)(void*, void*, size_t, size_t, size_t))(*__yo_v_owner.__yo_v_vtable).__yo_v_realloc)((void*)(_file____User_temp_7246478111364578150), (void*)(_file____User_temp_147372802922503079700), (size_t)(_file____User_temp_38388308787803999030), (size_t)(_file____User_temp_45003421541168886290), (size_t)(__yo_v_span)));
    if (_file____User_temp_178800330700360079324 != NULL) {
      void* __yo_v_raw = _file____User_temp_178800330700360079324;
      void* __yo_seq_0 = __yo_v_owner.__yo_v_ctx;
      __yo_t_7699511410006160807 _file____User_temp_144690388425243489110 = (__yo_t_7699511410006160807){ .__yo_v_ctx = __yo_seq_0, .__yo_v_vtable = __yo_v_owner.__yo_v_vtable };
      void* _file____User_temp_132877389426532512151 = yo_id_11155718705068854588000000((void*)(__yo_v_raw), (size_t)(__yo_v_span), _file____User_temp_144690388425243489110);
      _file____User_temp_101720966584662062970 = _file____User_temp_132877389426532512151;
    } else {
      _file____User_temp_101720966584662062970 = NULL;
    }
    _file____User_temp_112706408233624544260 = _file____User_temp_101720966584662062970;
  }
  return _file____User_temp_112706408233624544260;
}
static inline void* yo_id_11880072960447340710000000(void* __yo_v_ptr, size_t __yo_v_align) {
  uint8_t* __yo_seq_0 = ((uint8_t*)(__yo_v_ptr));
  size_t _file____User_temp_23120026784693469862 = yo_id_7750638085373670505000000((size_t)(__yo_v_align));
  return ((void*)((__yo_seq_0 - _file____User_temp_23120026784693469862)));
}
static inline size_t yo_id_17528026761024568453000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_t_13116959552353239573 __yo_v_self) {
  size_t _file____User_temp_116739329010865201390 = yo_id_13001746359699424110000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_v_self);
  size_t _file____User_temp_136191987688138168881 = (__yo_mul_chk_u64((_file____User_temp_116739329010865201390), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 98, 28));
  return _file____User_temp_136191987688138168881;
}
static inline void yo_id_13742367354651633181000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_unit(__yo_t_13116959552353239573* __yo_v_self, size_t __yo_v_cap) {
  size_t _file____User_temp_60272119332224950530; memcpy(&_file____User_temp_60272119332224950530, &((*__yo_v_self)._capacity), sizeof(_file____User_temp_60272119332224950530)); // Save old value by bytes
  (*__yo_v_self)._capacity = ((__yo_v_cap) | ((((*__yo_v_self)._capacity) & (-9223372036854775808ULL))));
}
static inline void yo_id_9429812422874690190000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_u8_ret_unit(__yo_t_13116959552353239573* __yo_v_self, uint8_t __yo_v_value) {
  size_t _file____User_temp_12768079580700347910 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize((*__yo_v_self));
  size_t __yo_contract_old_1 = _file____User_temp_12768079580700347910;
  __yo_t_16705560159289962136 _file____User_temp_127339895090714692491 = __yo_fs_12901972502866940406(__yo_v_self, __yo_v_value);
  switch ((_file____User_temp_127339895090714692491).tag) {
  case __YO_T_16705560159289962136_OK: {
    break;
    break;
  }
  case __YO_T_16705560159289962136_ERR: {
    fflush(stdout); fprintf(stderr, "%s\n", "ArrayList.push: allocation failed (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:404:18)");
    __yo_abort();
    break;
    break;
  }
  }
  bool _file____User_temp_25633707031587260331;
  { // begin block
    size_t _file____User_temp_25528131925067254860 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize((*__yo_v_self));
    _file____User_temp_25633707031587260331 = ((_file____User_temp_25528131925067254860) == ((__yo_add_chk_u64((__yo_contract_old_1), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 395, 40))));
  } // end begin block
  if (_file____User_temp_25633707031587260331) {
  }
  else {
    fflush(stdout); fprintf(stderr, "%s\n", "ensures failed: (self.len)() == (old((self.len)()) + usize(1)) (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:395:20)");
    __yo_abort();
  }
}
static inline __yo_t_16705560159289962136 __yo_fs_12901972502866940406(__yo_t_13116959552353239573* __yo_v_self, uint8_t __yo_v_value) {
  __yo_t_16705560159289962136 _file____User_temp_40873248255925547830;
  size_t __yo_seq_0 = (*__yo_v_self)._length;
  size_t _file____User_temp_6225168535723569771 = yo_id_13001746359699424110000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize((*__yo_v_self));
  if (((__yo_seq_0) >= (_file____User_temp_6225168535723569771))) {
    size_t _file____User_temp_75781168164204416380 = yo_id_13001746359699424110000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize((*__yo_v_self));
    size_t __yo_v_cap = _file____User_temp_75781168164204416380;
    size_t _file____User_temp_159824460492372769450;
    if (((__yo_v_cap) == (0ULL))) {
      _file____User_temp_159824460492372769450 = 4ULL;
    }
    else {
      _file____User_temp_159824460492372769450 = (__yo_mul_chk_u64((__yo_v_cap), (2ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 343, 24));
    }
    size_t __yo_v_new_capacity = _file____User_temp_159824460492372769450;
    size_t _file____User_temp_51608446922531352891 = (__yo_mul_chk_u64((1ULL), (__yo_v_new_capacity), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 346, 105));
    void* _file____User_temp_82933830532328681060 = yo_id_17897212736921192361000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_enum_std__prelude_cast_s2_r8420c2_n0_value___void_(__yo_v_self, _file____User_temp_51608446922531352891);
    void* __yo_v_new_some_ptr = _file____User_temp_82933830532328681060;
    __yo_t_16705560159289962136 _file____User_temp_51689495732678323830;
    if (__yo_v_new_some_ptr != NULL) {
      void* __yo_v_new_ptr = __yo_v_new_some_ptr;
      uint8_t* __yo_v_typed_ptr = ((uint8_t*)(__yo_v_new_ptr));
      uint8_t* _file____User_temp_38080219823551018570; memcpy(&_file____User_temp_38080219823551018570, &((*__yo_v_self)._ptr), sizeof(_file____User_temp_38080219823551018570)); // Save old value by bytes
      uint8_t* _file____User_temp_38100011032855032070 = __yo_v_typed_ptr;
      (*__yo_v_self)._ptr = _file____User_temp_38100011032855032070;
      yo_id_13742367354651633181000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_unit(__yo_v_self, __yo_v_new_capacity);
      uint8_t* _file____User_temp_107780000791820947910 = (__yo_v_typed_ptr + (*__yo_v_self)._length);
      uint8_t* __yo_v_target_ptr = _file____User_temp_107780000791820947910;
      uint8_t _file____User_temp_137973274053974860880; memcpy(&_file____User_temp_137973274053974860880, &((*__yo_v_target_ptr)), sizeof(_file____User_temp_137973274053974860880)); // Save old value by bytes
      (*__yo_v_target_ptr) = __yo_v_value;
      size_t _file____User_temp_81112741097688459220; memcpy(&_file____User_temp_81112741097688459220, &((*__yo_v_self)._length), sizeof(_file____User_temp_81112741097688459220)); // Save old value by bytes
      (*__yo_v_self)._length = (__yo_add_chk_u64(((*__yo_v_self)._length), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 356, 42));
      __yo_t_16705560159289962136 _file____User_temp_68562334897731985290 = (__yo_t_16705560159289962136){ .tag = __YO_T_16705560159289962136_OK };
      _file____User_temp_51689495732678323830 = _file____User_temp_68562334897731985290;
    } else {
      _file____User_temp_51689495732678323830 = (__yo_t_16705560159289962136){ .tag = __YO_T_16705560159289962136_ERR, .data = { .__yo_v_Err = { .__yo_v_error = (__yo_t_15659052238039787489){ .tag = __YO_T_15659052238039787489_ALLOCERROR, .data = { .__yo_v_AllocError = { .__yo_v_error = __YO_T_1855856456859241303_OUTOFMEMORY } } } } } };
    }
    _file____User_temp_40873248255925547830 = _file____User_temp_51689495732678323830;
  }
  else {
    __yo_t_16705560159289962136 _file____User_temp_151131555802501689391;
    uint8_t* _file____User_temp_88596595742024179710 = (*__yo_v_self)._ptr;
    if (_file____User_temp_88596595742024179710 != NULL) {
      uint8_t* _ptr = _file____User_temp_88596595742024179710;
      uint8_t* _file____User_temp_47728209292661749870 = (_ptr + (*__yo_v_self)._length);
      uint8_t* __yo_v_target_ptr = _file____User_temp_47728209292661749870;
      uint8_t _file____User_temp_182477057433163038430; memcpy(&_file____User_temp_182477057433163038430, &((*__yo_v_target_ptr)), sizeof(_file____User_temp_182477057433163038430)); // Save old value by bytes
      (*__yo_v_target_ptr) = __yo_v_value;
      size_t _file____User_temp_106448279093861905910; memcpy(&_file____User_temp_106448279093861905910, &((*__yo_v_self)._length), sizeof(_file____User_temp_106448279093861905910)); // Save old value by bytes
      (*__yo_v_self)._length = (__yo_add_chk_u64(((*__yo_v_self)._length), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo", 369, 42));
      __yo_t_16705560159289962136 _file____User_temp_44681158199513882140 = (__yo_t_16705560159289962136){ .tag = __YO_T_16705560159289962136_OK };
      _file____User_temp_151131555802501689391 = _file____User_temp_44681158199513882140;
    } else {
      fflush(stdout); fprintf(stderr, "%s\n", "ArrayList has capacity but no ptr (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:372:20)");
      __yo_abort();
      _file____User_temp_151131555802501689391 = (*((__yo_t_16705560159289962136*)NULL));
    }
    _file____User_temp_40873248255925547830 = _file____User_temp_151131555802501689391;
  }
  return _file____User_temp_40873248255925547830;
}
static inline __yo_t_14092231191552492466 yo_id_12746342897124908213000000(__yo_str __yo_v_self) {
  __yo_t_14092231191552492466 _file____User_temp_114059247323058629820 = yo_id_17531001936356039358000000(__yo_v_self);
  return _file____User_temp_114059247323058629820;
}
static inline __yo_t_14092231191552492466 yo_id_17531001936356039358000000(__yo_str __yo_v_slice) {
  size_t _file____User_temp_99740876057642086620 = (__yo_v_slice.len);
  size_t __yo_v_slen = _file____User_temp_99740876057642086620;
  if (((__yo_v_slen) == (0ULL))) {
    __yo_t_13116959552353239573 _file____User_temp_86181245504871416440 = __yo_fs_12543311846635217515((__yo_t_17410843469008233236){ .tag = __YO_T_17410843469008233236_NONE });
    __yo_t_14092231191552492466 _file____User_temp_67772837001169308840 = ((__yo_t_14092231191552492466)(_file____User_temp_86181245504871416440));
    return _file____User_temp_67772837001169308840;
  }
  else {
  }
  __yo_t_13116959552353239573 _file____User_temp_99604039150348317810 = __yo_fs_9921231120074935527(__yo_v_slen, (__yo_t_17410843469008233236){ .tag = __YO_T_17410843469008233236_NONE });
  __yo_t_13116959552353239573 __yo_v_bytes = _file____User_temp_99604039150348317810;
  yo_id_9251735934721745642000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1___u8__rtparam2_usize_ret_unit((&(__yo_v_bytes)), ((uint8_t*)__yo_v_slice.ptr), __yo_v_slen);
  __yo_t_14092231191552492466 _file____User_temp_24104203858138805010 = ((__yo_t_14092231191552492466)(__yo_v_bytes));
  return _file____User_temp_24104203858138805010;
  __yo_abort();  // unreachable: a statement before the tail diverges on every path
}
static inline uint8_t* yo_id_11981414230504287334000000_rtparam0_enum_std__prelude_Call_s2_r7934c2_n215_value___u8__ret___u8_(uint8_t* __yo_v_self) {
  uint8_t* _file____User_temp_38186930829302243110;
  if (__yo_v_self != NULL) {
    uint8_t* __yo_v_value = __yo_v_self;
    _file____User_temp_38186930829302243110 = __yo_v_value;
  } else {
    fflush(stdout); fprintf(stderr, "%s\n", "Called unwrap on a None value (at /Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo:8664:16)");
    __yo_abort();
    _file____User_temp_38186930829302243110 = (*((uint8_t**)NULL));
  }
  return _file____User_temp_38186930829302243110;
}
static inline __yo_t_14092231191552492466 yo_id_6647195077593841679000000() {
  __yo_t_13116959552353239573 _file____User_temp_137635229966332927210 = __yo_fs_12543311846635217515((__yo_t_17410843469008233236){ .tag = __YO_T_17410843469008233236_NONE });
  __yo_t_14092231191552492466 _file____User_temp_152978689634486714110 = ((__yo_t_14092231191552492466)(_file____User_temp_137635229966332927210));
  return _file____User_temp_152978689634486714110;
}
static inline __yo_t_13128077964239371372 yo_id_4003908230781749092000000(__yo_t_13116959552353239573 __yo_v_bytes) {
  __yo_t_13128077964239371372 _file____User_temp_91123477199701832240;
  __yo_t_11405409689311449724 _file____User_temp_1084150470914223801 = yo_id_8910825389262713409000000(__yo_v_bytes);
  switch ((_file____User_temp_1084150470914223801).tag) {
  case __YO_T_11405409689311449724_OK: {
    __yo_t_14092231191552492466 _file____User_temp_182300166906422479960 = yo_id_3973015197218798840000000(__yo_v_bytes);
    __yo_t_13128077964239371372 _file____User_temp_175810332507951354791 = (__yo_t_13128077964239371372){ .tag = __YO_T_13128077964239371372_OK, .data = { .__yo_v_Ok = { .__yo_v_value = _file____User_temp_182300166906422479960 } } };
    _file____User_temp_91123477199701832240 = _file____User_temp_175810332507951354791;
    break;
    break;
  }
  case __YO_T_11405409689311449724_ERR: {
    __yo_t_2524735037293432189 __yo_v_cause = _file____User_temp_1084150470914223801.data.__yo_v_Err.__yo_v_error;
    yo_id_527570578913105727000000(__yo_v_bytes);
    __yo_t_12552553272877905887 _file____User_temp_23152202274854008470 = (__yo_t_12552553272877905887){ .tag = __YO_T_12552553272877905887_INVALIDUTF8, .data = { .__yo_v_InvalidUtf8 = { .__yo_v_cause = __yo_v_cause } } };
    __yo_t_13128077964239371372 _file____User_temp_89178618839046635050 = (__yo_t_13128077964239371372){ .tag = __YO_T_13128077964239371372_ERR, .data = { .__yo_v_Err = { .__yo_v_error = _file____User_temp_23152202274854008470 } } };
    _file____User_temp_91123477199701832240 = _file____User_temp_89178618839046635050;
    break;
    break;
  }
  }
  return _file____User_temp_91123477199701832240;
}
static inline __yo_t_11405409689311449724 yo_id_8910825389262713409000000(__yo_t_13116959552353239573 __yo_v_bytes) {
  __yo_t_13116959552353239573 __yo_seq_0 = __yo_v_bytes;
  size_t _file____User_temp_117236064849070208420 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_v_bytes);
  __yo_t_11405409689311449724 _file____User_temp_141855364885285316720 = yo_id_1018996524670042958000000(__yo_seq_0, (size_t)(0ULL), (size_t)(_file____User_temp_117236064849070208420));
  return _file____User_temp_141855364885285316720;
}
static inline __yo_t_11405409689311449724 yo_id_1018996524670042958000000(__yo_t_13116959552353239573 __yo_v_bytes, size_t __yo_v_from, size_t __yo_v_to) {
  size_t _file____User_temp_142927044609965675730 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_v_bytes);
  size_t __yo_v_n = _file____User_temp_142927044609965675730;
  size_t _file____User_temp_173445682394327534860;
  if (((__yo_v_to) > (__yo_v_n))) {
    _file____User_temp_173445682394327534860 = __yo_v_n;
  }
  else {
    _file____User_temp_173445682394327534860 = __yo_v_to;
  }
  size_t __yo_v_end = _file____User_temp_173445682394327534860;
  size_t __yo_v_i = __yo_v_from;
  while (true) {
    if (!(((__yo_v_i) < (__yo_v_end)))) {
      break;
    }
    { // begin block (loop body)
    uint8_t _file____User_temp_121049994047671706800 = yo_id_83967124991463000000(__yo_v_bytes, (size_t)(__yo_v_i));
    uint8_t __yo_v_b0 = _file____User_temp_121049994047671706800;
    if (((__yo_v_b0) < (128))) {
      size_t _file____User_temp_103110557256453143260; memcpy(&_file____User_temp_103110557256453143260, &(__yo_v_i), sizeof(_file____User_temp_103110557256453143260)); // Save old value by bytes
      __yo_v_i = (__yo_add_chk_u64((__yo_v_i), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/encoding/utf8.yo", 447, 16));
    }
    else {
      size_t __yo_v_rest = (__yo_sub_chk_u64((__yo_v_end), (__yo_v_i), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/encoding/utf8.yo", 450, 31));
      size_t _file____User_temp_167043707543644803160;
      if (((__yo_v_rest) > (4ULL))) {
        _file____User_temp_167043707543644803160 = 4ULL;
      }
      else {
        _file____User_temp_167043707543644803160 = __yo_v_rest;
      }
      size_t __yo_v_available = _file____User_temp_167043707543644803160;
      uint8_t _file____User_temp_4042952084702605580;
      if (((__yo_v_available) > (1ULL))) {
        size_t _file____User_temp_125035805602057831840 = (__yo_add_chk_u64((__yo_v_i), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/encoding/utf8.yo", 459, 54));
        uint8_t _file____User_temp_119702899328793922841 = yo_id_83967124991463000000(__yo_v_bytes, (size_t)(_file____User_temp_125035805602057831840));
        _file____User_temp_4042952084702605580 = _file____User_temp_119702899328793922841;
      }
      else {
        _file____User_temp_4042952084702605580 = 0;
      }
      uint8_t _file____User_temp_126513681266585822180;
      if (((__yo_v_available) > (2ULL))) {
        size_t _file____User_temp_11186435388943878120 = (__yo_add_chk_u64((__yo_v_i), (2ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/encoding/utf8.yo", 463, 54));
        uint8_t _file____User_temp_4935744769561339201 = yo_id_83967124991463000000(__yo_v_bytes, (size_t)(_file____User_temp_11186435388943878120));
        _file____User_temp_126513681266585822180 = _file____User_temp_4935744769561339201;
      }
      else {
        _file____User_temp_126513681266585822180 = 0;
      }
      uint8_t _file____User_temp_65214043483916550890;
      if (((__yo_v_available) > (3ULL))) {
        size_t _file____User_temp_144872474320808928710 = (__yo_add_chk_u64((__yo_v_i), (3ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/encoding/utf8.yo", 467, 54));
        uint8_t _file____User_temp_151124396393215063951 = yo_id_83967124991463000000(__yo_v_bytes, (size_t)(_file____User_temp_144872474320808928710));
        _file____User_temp_65214043483916550890 = _file____User_temp_151124396393215063951;
      }
      else {
        _file____User_temp_65214043483916550890 = 0;
      }
      __yo_t_9887586458109597911 _file____User_temp_79835232135402546861 = yo_id_12857974651437011951000000((uint8_t)(__yo_v_b0), (uint8_t)(_file____User_temp_4042952084702605580), (uint8_t)(_file____User_temp_126513681266585822180), (uint8_t)(_file____User_temp_65214043483916550890), (size_t)(__yo_v_available), (size_t)(__yo_v_i));
      switch ((_file____User_temp_79835232135402546861).tag) {
      case __YO_T_9887586458109597911_OK: {
        __yo_t_9975630033709538725 __yo_v_d = _file____User_temp_79835232135402546861.data.__yo_v_Ok.__yo_v_value;
        size_t _file____User_temp_86758178002001320700; memcpy(&_file____User_temp_86758178002001320700, &(__yo_v_i), sizeof(_file____User_temp_86758178002001320700)); // Save old value by bytes
        __yo_v_i = (__yo_add_chk_u64((__yo_v_i), (__yo_v_d.__yo_v_width), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/encoding/utf8.yo", 474, 20));
        break;
        break;
      }
      case __YO_T_9887586458109597911_ERR: {
        __yo_t_2524735037293432189 __yo_pat___yo_v_e = _file____User_temp_79835232135402546861.data.__yo_v_Err.__yo_v_error;
        __yo_t_2524735037293432189 __yo_v_e = __yo_pat___yo_v_e;
        __yo_t_11405409689311449724 _file____User_temp_55943881540872183420 = (__yo_t_11405409689311449724){ .tag = __YO_T_11405409689311449724_ERR, .data = { .__yo_v_Err = { .__yo_v_error = __yo_v_e } } };
        return _file____User_temp_55943881540872183420;
        break;
        break;
      }
      }
    }
    } // end begin block (loop body)
  }
  loop_validate_range_r7c2_n0:;
  __yo_t_11405409689311449724 _file____User_temp_73186157371731614200 = (__yo_t_11405409689311449724){ .tag = __YO_T_11405409689311449724_OK };
  return _file____User_temp_73186157371731614200;
}
static inline uint8_t yo_id_83967124991463000000(__yo_t_13116959552353239573 __yo_v_bytes, size_t __yo_v_i) {
  uint8_t _file____User_temp_78600297613991218480;
  __yo_t_17153786837810894995 _file____User_temp_93925982451973255940 = yo_id_4318159412009959034000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_enum_std__prelude_Call_s2_r7934c2_n224_value__u8((&(__yo_v_bytes)), __yo_v_i);
  __yo_t_9291305847780690954 _file____User_temp_100196288358799294601 = yo_id_16408561670303475659000000_rtparam0_enum_std__prelude_Call_s2_r7934c2_n224_value__u8_ret_enum_std__prelude_Call_s2_r7934c2_n177_value_u8(_file____User_temp_93925982451973255940);
  switch ((_file____User_temp_100196288358799294601).tag) {
  case __YO_T_9291305847780690954_SOME: {
    uint8_t __yo_v_b = _file____User_temp_100196288358799294601.data.__yo_v_Some.__yo_v_value;
    _file____User_temp_78600297613991218480 = __yo_v_b;
    break;
    break;
  }
  case __YO_T_9291305847780690954_NONE: {
    _file____User_temp_78600297613991218480 = 0;
    break;
    break;
  }
  }
  return _file____User_temp_78600297613991218480;
}
static inline __yo_t_9887586458109597911 yo_id_12857974651437011951000000(uint8_t __yo_v_b0, uint8_t __yo_v_b1, uint8_t __yo_v_b2, uint8_t __yo_v_b3, size_t __yo_v_available, size_t __yo_v_index) {
  size_t _file____User_temp_27120001775583590670 = yo_id_18199491516079422025000000((uint8_t)(__yo_v_b0));
  size_t __yo_v_width = _file____User_temp_27120001775583590670;
  if (((__yo_v_width) == (0ULL))) {
    __yo_t_2524735037293432189 _file____User_temp_135823375930353383060 = (__yo_t_2524735037293432189){ .tag = __YO_T_2524735037293432189_INVALIDSTART, .data = { .__yo_v_InvalidStart = { .__yo_v_index = __yo_v_index, .__yo_v_byte = __yo_v_b0 } } };
    __yo_t_9887586458109597911 _file____User_temp_135813458335468812090 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_ERR, .data = { .__yo_v_Err = { .__yo_v_error = _file____User_temp_135823375930353383060 } } };
    return _file____User_temp_135813458335468812090;
  }
  else {
  }
  if (((__yo_v_available) < (__yo_v_width))) {
    __yo_t_2524735037293432189 _file____User_temp_167867784945140723210 = (__yo_t_2524735037293432189){ .tag = __YO_T_2524735037293432189_UNEXPECTEDEND, .data = { .__yo_v_UnexpectedEnd = { .__yo_v_index = __yo_v_index, .__yo_v_expected = __yo_v_width, .__yo_v_available = __yo_v_available } } };
    __yo_t_9887586458109597911 _file____User_temp_167876295165141184100 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_ERR, .data = { .__yo_v_Err = { .__yo_v_error = _file____User_temp_167867784945140723210 } } };
    return _file____User_temp_167876295165141184100;
  }
  else {
  }
  if (((__yo_v_width) == (1ULL))) {
    __yo_t_6091267229823052527 _file____User_temp_175941985508100070630 = ((__yo_t_6091267229823052527)(((uint32_t)(__yo_v_b0))));
    __yo_t_9975630033709538725 _file____User_temp_162798995253935526600 = (__yo_t_9975630033709538725){ .__yo_v_code = _file____User_temp_175941985508100070630, .__yo_v_width = 1ULL };
    __yo_t_9887586458109597911 _file____User_temp_162836906414868672880 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_OK, .data = { .__yo_v_Ok = { .__yo_v_value = _file____User_temp_162798995253935526600 } } };
    return _file____User_temp_162836906414868672880;
  }
  else {
  }
  bool _file____User_temp_152689368488066225102 = yo_id_18155493528242994595000000((uint8_t)(__yo_v_b1));
  if ((!(_file____User_temp_152689368488066225102))) {
    __yo_t_2524735037293432189 _file____User_temp_74134509039012161560 = (__yo_t_2524735037293432189){ .tag = __YO_T_2524735037293432189_INVALIDCONTINUATION, .data = { .__yo_v_InvalidContinuation = { .__yo_v_index = __yo_v_index, .__yo_v_offset = 1ULL, .__yo_v_byte = __yo_v_b1 } } };
    __yo_t_9887586458109597911 _file____User_temp_74162678526921250630 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_ERR, .data = { .__yo_v_Err = { .__yo_v_error = _file____User_temp_74134509039012161560 } } };
    return _file____User_temp_74162678526921250630;
  }
  else {
  }
  if (((__yo_v_width) == (2ULL))) {
    uint32_t __yo_seq_0 = ((__yo_sh_chk((long long)(6U), 32, "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/encoding/utf8.yo", 245, 38)), ((((((uint32_t)(__yo_v_b0))) & (31U))) << (6U)));
    uint32_t _file____User_temp_44536217968549358140 = ((__yo_seq_0) | (((((uint32_t)(__yo_v_b1))) & (63U))));
    uint32_t __yo_v_code2 = _file____User_temp_44536217968549358140;
    __yo_t_6091267229823052527 _file____User_temp_19461331570148063390 = ((__yo_t_6091267229823052527)(__yo_v_code2));
    __yo_t_9975630033709538725 _file____User_temp_7618755708643887280 = (__yo_t_9975630033709538725){ .__yo_v_code = _file____User_temp_19461331570148063390, .__yo_v_width = 2ULL };
    __yo_t_9887586458109597911 _file____User_temp_7580844547710741000 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_OK, .data = { .__yo_v_Ok = { .__yo_v_value = _file____User_temp_7618755708643887280 } } };
    return _file____User_temp_7580844547710741000;
  }
  else {
  }
  bool _file____User_temp_8941286162019367622 = yo_id_18155493528242994595000000((uint8_t)(__yo_v_b2));
  if ((!(_file____User_temp_8941286162019367622))) {
    __yo_t_2524735037293432189 _file____User_temp_139551226394127287060 = (__yo_t_2524735037293432189){ .tag = __YO_T_2524735037293432189_INVALIDCONTINUATION, .data = { .__yo_v_InvalidContinuation = { .__yo_v_index = __yo_v_index, .__yo_v_offset = 2ULL, .__yo_v_byte = __yo_v_b2 } } };
    __yo_t_9887586458109597911 _file____User_temp_139541308799242716090 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_ERR, .data = { .__yo_v_Err = { .__yo_v_error = _file____User_temp_139551226394127287060 } } };
    return _file____User_temp_139541308799242716090;
  }
  else {
  }
  if (((__yo_v_width) == (3ULL))) {
    uint32_t __yo_seq_1 = ((__yo_sh_chk((long long)(12U), 32, "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/encoding/utf8.yo", 252, 38)), ((((((uint32_t)(__yo_v_b0))) & (15U))) << (12U)));
    uint32_t __yo_seq_2 = ((__yo_seq_1) | (((__yo_sh_chk((long long)(6U), 32, "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/encoding/utf8.yo", 252, 75)), ((((((uint32_t)(__yo_v_b1))) & (63U))) << (6U)))));
    uint32_t _file____User_temp_104413350312424146610 = ((__yo_seq_2) | (((((uint32_t)(__yo_v_b2))) & (63U))));
    uint32_t __yo_v_code3 = _file____User_temp_104413350312424146610;
    if (((__yo_v_code3) < (2048U))) {
      __yo_t_2524735037293432189 _file____User_temp_119761443808719145370 = (__yo_t_2524735037293432189){ .tag = __YO_T_2524735037293432189_OVERLONG, .data = { .__yo_v_Overlong = { .__yo_v_index = __yo_v_index, .__yo_v_code = __yo_v_code3 } } };
      __yo_t_9887586458109597911 _file____User_temp_119809272564536862620 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_ERR, .data = { .__yo_v_Err = { .__yo_v_error = _file____User_temp_119761443808719145370 } } };
      return _file____User_temp_119809272564536862620;
    }
    else {
    }
    bool __yo_sc_decode_parts_r30c30_n0 = false;
    if (((__yo_v_code3) >= (55296U))) {
      __yo_sc_decode_parts_r30c30_n0 = ((__yo_v_code3) <= (57343U));
    }
    if (__yo_sc_decode_parts_r30c30_n0) {
      __yo_t_2524735037293432189 _file____User_temp_80362441557282090390 = (__yo_t_2524735037293432189){ .tag = __YO_T_2524735037293432189_SURROGATE, .data = { .__yo_v_Surrogate = { .__yo_v_index = __yo_v_index, .__yo_v_code = __yo_v_code3 } } };
      __yo_t_9887586458109597911 _file____User_temp_80448181474032953920 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_ERR, .data = { .__yo_v_Err = { .__yo_v_error = _file____User_temp_80362441557282090390 } } };
      return _file____User_temp_80448181474032953920;
    }
    else {
    }
    __yo_t_6091267229823052527 _file____User_temp_4721254518634014870 = ((__yo_t_6091267229823052527)(__yo_v_code3));
    __yo_t_9975630033709538725 _file____User_temp_176351105351356322360 = (__yo_t_9975630033709538725){ .__yo_v_code = _file____User_temp_4721254518634014870, .__yo_v_width = 3ULL };
    __yo_t_9887586458109597911 _file____User_temp_176389016512289468640 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_OK, .data = { .__yo_v_Ok = { .__yo_v_value = _file____User_temp_176351105351356322360 } } };
    return _file____User_temp_176389016512289468640;
  }
  else {
  }
  bool _file____User_temp_157114280530670723382 = yo_id_18155493528242994595000000((uint8_t)(__yo_v_b3));
  if ((!(_file____User_temp_157114280530670723382))) {
    __yo_t_2524735037293432189 _file____User_temp_102033750569254445960 = (__yo_t_2524735037293432189){ .tag = __YO_T_2524735037293432189_INVALIDCONTINUATION, .data = { .__yo_v_InvalidContinuation = { .__yo_v_index = __yo_v_index, .__yo_v_offset = 3ULL, .__yo_v_byte = __yo_v_b3 } } };
    __yo_t_9887586458109597911 _file____User_temp_102061920057163535030 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_ERR, .data = { .__yo_v_Err = { .__yo_v_error = _file____User_temp_102033750569254445960 } } };
    return _file____User_temp_102061920057163535030;
  }
  else {
  }
  uint32_t __yo_seq_3 = ((__yo_sh_chk((long long)(18U), 32, "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/encoding/utf8.yo", 264, 36)), ((((((uint32_t)(__yo_v_b0))) & (7U))) << (18U)));
  uint32_t __yo_seq_4 = ((__yo_seq_3) | (((__yo_sh_chk((long long)(12U), 32, "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/encoding/utf8.yo", 264, 73)), ((((((uint32_t)(__yo_v_b1))) & (63U))) << (12U)))));
  uint32_t __yo_seq_5 = ((__yo_seq_4) | (((__yo_sh_chk((long long)(6U), 32, "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/encoding/utf8.yo", 264, 110)), ((((((uint32_t)(__yo_v_b2))) & (63U))) << (6U)))));
  uint32_t _file____User_temp_85647227652104778340 = ((__yo_seq_5) | (((((uint32_t)(__yo_v_b3))) & (63U))));
  uint32_t __yo_v_code4 = _file____User_temp_85647227652104778340;
  if (((__yo_v_code4) < (65536U))) {
    __yo_t_2524735037293432189 _file____User_temp_127681211124535443250 = (__yo_t_2524735037293432189){ .tag = __YO_T_2524735037293432189_OVERLONG, .data = { .__yo_v_Overlong = { .__yo_v_index = __yo_v_index, .__yo_v_code = __yo_v_code4 } } };
    __yo_t_9887586458109597911 _file____User_temp_127613547178948584060 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_ERR, .data = { .__yo_v_Err = { .__yo_v_error = _file____User_temp_127681211124535443250 } } };
    return _file____User_temp_127613547178948584060;
  }
  else {
  }
  if (((__yo_v_code4) > (1114111U))) {
    __yo_t_2524735037293432189 _file____User_temp_172175567165505717480 = (__yo_t_2524735037293432189){ .tag = __YO_T_2524735037293432189_OUTOFRANGE, .data = { .__yo_v_OutOfRange = { .__yo_v_index = __yo_v_index, .__yo_v_code = __yo_v_code4 } } };
    __yo_t_9887586458109597911 _file____User_temp_172205144028298916630 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_ERR, .data = { .__yo_v_Err = { .__yo_v_error = _file____User_temp_172175567165505717480 } } };
    return _file____User_temp_172205144028298916630;
  }
  else {
  }
  __yo_t_6091267229823052527 _file____User_temp_173352031709185981080 = ((__yo_t_6091267229823052527)(__yo_v_code4));
  __yo_t_9975630033709538725 _file____User_temp_70963718290351878950 = (__yo_t_9975630033709538725){ .__yo_v_code = _file____User_temp_173352031709185981080, .__yo_v_width = 4ULL };
  __yo_t_9887586458109597911 _file____User_temp_70925631207558218910 = (__yo_t_9887586458109597911){ .tag = __YO_T_9887586458109597911_OK, .data = { .__yo_v_Ok = { .__yo_v_value = _file____User_temp_70963718290351878950 } } };
  return _file____User_temp_70925631207558218910;
}
static inline size_t yo_id_18199491516079422025000000(uint8_t __yo_v_first) {
  size_t _file____User_temp_3500249800818408650;
  if (((__yo_v_first) < (128))) {
    _file____User_temp_3500249800818408650 = 1ULL;
  }
  else {
    if (((__yo_v_first) < (194))) {
      _file____User_temp_3500249800818408650 = 0ULL;
    }
    else {
      if (((__yo_v_first) < (224))) {
        _file____User_temp_3500249800818408650 = 2ULL;
      }
      else {
        if (((__yo_v_first) < (240))) {
          _file____User_temp_3500249800818408650 = 3ULL;
        }
        else {
          if (((__yo_v_first) < (245))) {
            _file____User_temp_3500249800818408650 = 4ULL;
          }
          else {
            _file____User_temp_3500249800818408650 = 0ULL;
          }
        }
      }
    }
  }
  return _file____User_temp_3500249800818408650;
}
static inline bool yo_id_18155493528242994595000000(uint8_t __yo_v_b) {
  return ((((__yo_v_b) & (192))) == (128));
}
static inline __yo_t_14092231191552492466 yo_id_3973015197218798840000000(__yo_t_13116959552353239573 __yo_v_bytes) {
  __yo_t_14092231191552492466 _file____User_temp_183896045890960845290 = ((__yo_t_14092231191552492466)(__yo_v_bytes));
  return _file____User_temp_183896045890960845290;
}
static inline void yo_id_527570578913105727000000(__yo_t_13116959552353239573 _b) {
yo_id_4683339436075136311000012(&(_b));
}
static inline bool yo_id_14755184238843551141000000(__yo_t_14092231191552492466 __yo_v_self, __yo_t_14092231191552492466 __yo_v_other) {
  size_t _file____User_temp_94110481678042392691 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_v_self);
  size_t __yo_v_self_len = _file____User_temp_94110481678042392691;
  size_t _file____User_temp_36971217400902059281 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_v_other);
  size_t __yo_v_other_len = _file____User_temp_36971217400902059281;
  bool _file____User_temp_38921056401497141830;
  if (((__yo_v_self_len) != (__yo_v_other_len))) {
    _file____User_temp_38921056401497141830 = false;
  }
  else {
    if (((__yo_v_self_len) == (0ULL))) {
      _file____User_temp_38921056401497141830 = true;
    }
    else {
      __yo_t_13116959552353239573* __yo_v_self_al = (&(__yo_v_self));
      bool _file____User_temp_156388444963371825000;
      { // begin block
        __yo_t_13116959552353239573* __yo_v_other_al = (&(__yo_v_other));
        bool _file____User_temp_131083394873293346610;
        uint8_t* _file____User_temp_38396074677173552481 = yo_id_1003819649108506885000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_enum_std__prelude_Call_s2_r7934c2_n215_value___u8_((*__yo_v_self_al));
        if (_file____User_temp_38396074677173552481 != NULL) {
          uint8_t* __yo_v_self_ptr = _file____User_temp_38396074677173552481;
          bool _file____User_temp_78442761754230967881;
          uint8_t* _file____User_temp_100633117193566776601 = yo_id_1003819649108506885000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_enum_std__prelude_Call_s2_r7934c2_n215_value___u8_((*__yo_v_other_al));
          if (_file____User_temp_100633117193566776601 != NULL) {
            uint8_t* __yo_v_other_ptr = _file____User_temp_100633117193566776601;
            bool __yo_sc_impl_String_d6_r35c66_n0 = true;
            if (!((__yo_v_self_ptr == __yo_v_other_ptr))) {
              void* __yo_seq_0 = ((void*)(__yo_v_self_ptr));
              int __yo_seq_1 = memcmp(__yo_seq_0, ((void*)(__yo_v_other_ptr)), __yo_v_self_len);
              __yo_sc_impl_String_d6_r35c66_n0 = ((__yo_seq_1) == (((int)(0))));
            }
            _file____User_temp_78442761754230967881 = __yo_sc_impl_String_d6_r35c66_n0;
          } else {
            _file____User_temp_78442761754230967881 = false;
          }
          _file____User_temp_131083394873293346610 = _file____User_temp_78442761754230967881;
        } else {
          _file____User_temp_131083394873293346610 = false;
        }
        _file____User_temp_156388444963371825000 = _file____User_temp_131083394873293346610;
      } // end begin block
      _file____User_temp_38921056401497141830 = _file____User_temp_156388444963371825000;
    }
  }
  return _file____User_temp_38921056401497141830;
}
static inline __yo_t_11525270084776537618 yo_id_17129515862386735968000000(int64_t __yo_v_v) {
  __yo_t_14628988833698074628 _file____User_temp_5696983086797072770 = yo_id_10003021830438557407000000_rtparam0_i64_ret_gs_yo_id_5825571129262566254000000_i64_self_gs_yo_id_5825571129262566254000000_i64(__yo_v_v);
  __yo_t_11525270084776537618 _file____User_temp_177288746836725720220 = __yo_fs_4961265743590912751(_file____User_temp_5696983086797072770, (__yo_t_17410843469008233236){ .tag = __YO_T_17410843469008233236_NONE });
  return _file____User_temp_177288746836725720220;
}
static inline __yo_t_11525270084776537618 __yo_fs_4961265743590912751(__yo_t_14628988833698074628 __yo_v_value, __yo_t_17410843469008233236 __yo_v_alloc) {
  __yo_t_14628988833698074628 __yo_cell_payload_358235 = __yo_v_value;
  __yo_t_17410843469008233236 __yo_cell_alloc_358235 = __yo_v_alloc;
  __yo_t_6348912140544136584* _file____User_temp_138486470325589908960 = __yo_new___yo_t_6348912140544136584(((__yo_cell_alloc_358235.tag == __YO_T_17410843469008233236_SOME) ? (__yo_alloc_scope_t){ (void*)__yo_cell_alloc_358235.data.__yo_v_Some.__yo_v_value.__yo_v_ctx, (const void*)__yo_cell_alloc_358235.data.__yo_v_Some.__yo_v_value.__yo_v_vtable } : (__yo_alloc_scope_t){ 0, 0 }), __yo_cell_payload_358235);
  __yo_t_11525270084776537618 _file____User_temp_138390856794419602900 = ((__yo_t_11525270084776537618)(_file____User_temp_138486470325589908960));
  __yo_t_11525270084776537618 __yo_v_cell = _file____User_temp_138390856794419602900;
  return __yo_v_cell;
}
static inline __yo_t_14628988833698074628 yo_id_10003021830438557407000000_rtparam0_i64_ret_gs_yo_id_5825571129262566254000000_i64_self_gs_yo_id_5825571129262566254000000_i64(int64_t __yo_v_value) {
  __yo_t_17273221453342353905 _file____User_temp_86337419624880829730 = (__yo_t_17273221453342353905){ ._borrow = 0LL, ._value = __yo_v_value };
  __yo_t_14055258122462295291 _file____User_temp_86289546888597984040 = __yo_fs_15222335070900817425(_file____User_temp_86337419624880829730, (__yo_t_17410843469008233236){ .tag = __YO_T_17410843469008233236_NONE });
  __yo_t_14628988833698074628 _file____User_temp_23431610773171210220 = (__yo_t_14628988833698074628){ ._slot = _file____User_temp_86289546888597984040 };
  return _file____User_temp_23431610773171210220;
}
static inline __yo_t_14055258122462295291 __yo_fs_15222335070900817425(__yo_t_17273221453342353905 __yo_v_value, __yo_t_17410843469008233236 __yo_v_alloc) {
  size_t _file____User_temp_12821937388707269590 = yo_id_8214573905335600973000000__ret_usize_self_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64();
  size_t __yo_v_al = _file____User_temp_12821937388707269590;
  bool _file____User_temp_121048241600962666960 = __yo_fs_10537380539352591547(__yo_v_alloc);
  bool __yo_v_placed = _file____User_temp_121048241600962666960;
  size_t _file____User_temp_51079985600379842650;
  switch ((__yo_v_alloc).tag) {
  case __YO_T_17410843469008233236_SOME: {
    __yo_t_7699511410006160807 __yo_pat___yo_v_a = __yo_v_alloc.data.__yo_v_Some.__yo_v_value;
    __yo_t_7699511410006160807 __yo_v_a = __yo_pat___yo_v_a;
    size_t _file____User_temp_32764623580719842170 = yo_id_10473572337989389263000000((size_t)(__yo_v_al));
    size_t __yo_v_span = _file____User_temp_32764623580719842170;
    void* _file____User_temp_121224732935663723770;
    void* _file____User_temp_95886960956647032560 = __yo_v_a.__yo_v_ctx;
    size_t _file____User_temp_102272671603947390780 = (__yo_add_chk_u64((__yo_v_span), (16ULL), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10285, 40));
    void* _file____User_temp_90631460301994039964 = (((void* (*)(void*, size_t, size_t))(*__yo_v_a.__yo_v_vtable).__yo_v_alloc)((void*)(_file____User_temp_95886960956647032560), (size_t)(_file____User_temp_102272671603947390780), (size_t)(__yo_v_span)));
    if (_file____User_temp_90631460301994039964 != NULL) {
      void* __yo_v_b = _file____User_temp_90631460301994039964;
      _file____User_temp_121224732935663723770 = __yo_v_b;
    } else {
      fflush(stdout); fprintf(stderr, "%s\n", "Box.new: out of memory (at /Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo:10287:20)");
      __yo_abort();
      _file____User_temp_121224732935663723770 = (*((void**)NULL));
    }
    void* __yo_v_raw = _file____User_temp_121224732935663723770;
    uint8_t* _file____User_temp_95587788113693333500 = (((uint8_t*)(__yo_v_raw)) + __yo_v_span);
    uint8_t* __yo_v_payload = _file____User_temp_95587788113693333500;
    void* __yo_seq_0 = __yo_v_a.__yo_v_ctx;
    __yo_t_7130000636917690199 _file____User_temp_121127819394847385920 = (__yo_t_7130000636917690199){ .__yo_v_ctx = __yo_seq_0, .__yo_v_vtable = __yo_v_a.__yo_v_vtable };
    __yo_t_7130000636917690199* __yo_place_ptr_357914 = &((*((__yo_t_7130000636917690199*)((__yo_v_payload - 16ULL))))); // Evaluate the place once
    __yo_t_7130000636917690199 _file____User_temp_127445998037956270270; memcpy(&_file____User_temp_127445998037956270270, __yo_place_ptr_357914, sizeof(_file____User_temp_127445998037956270270)); // Save old value by bytes through the place pointer
    (*__yo_place_ptr_357914) = _file____User_temp_121127819394847385920;
    uint8_t** _file____User_temp_4740958377114597790 = (&__yo_v_payload);
    _file____User_temp_51079985600379842650 = (*((size_t*)(_file____User_temp_4740958377114597790)));
    break;
    break;
  }
  case __YO_T_17410843469008233236_NONE: {
    size_t _file____User_temp_35252655379584406260;
    { // begin block
      void* _file____User_temp_89689031027995006900;
      void* _file____User_temp_162169896754035484161;
      if (((__yo_v_al) > (16ULL))) {
        size_t __yo_seq_1 = __yo_v_al;
        size_t _file____User_temp_65225417919763172260 = (__yo_mul_chk_u64(((__yo_div_guard_u((unsigned long long)(__yo_v_al), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10301, 98), (((__yo_sub_chk_u64(((__yo_add_chk_u64((16ULL), (__yo_v_al), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10301, 80))), (1ULL), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10301, 86))) / (__yo_v_al)))), (__yo_v_al), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10301, 104));
        _file____User_temp_162169896754035484161 = __yo_aligned_alloc(__yo_seq_1, _file____User_temp_65225417919763172260);
      }
      else {
        _file____User_temp_162169896754035484161 = __yo_malloc(16ULL);
      }
      if (_file____User_temp_162169896754035484161 != NULL) {
        void* __yo_v_b = _file____User_temp_162169896754035484161;
        _file____User_temp_89689031027995006900 = __yo_v_b;
      } else {
        fflush(stdout); fprintf(stderr, "%s\n", "Box.new: out of memory (at /Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo:10305:22)");
        __yo_abort();
        _file____User_temp_89689031027995006900 = (*((void**)NULL));
      }
      void* __yo_v_raw = _file____User_temp_89689031027995006900;
      void** _file____User_temp_181970167343041954670 = (&__yo_v_raw);
      _file____User_temp_35252655379584406260 = (*((size_t*)(_file____User_temp_181970167343041954670)));
    } // end begin block
    size_t _file____User_temp_126028315387580635340 = _file____User_temp_35252655379584406260;
    _file____User_temp_51079985600379842650 = _file____User_temp_126028315387580635340;
    break;
    break;
  }
  }
  size_t __yo_v_addr = _file____User_temp_51079985600379842650;
  __yo_t_17273221453342353905* __yo_v_cell = ((__yo_t_17273221453342353905*)(__yo_v_addr));
  (*(__yo_v_cell) = (__yo_v_value));
  __yo_t_14055258122462295291 _file____User_temp_80101994452745618800 = ((__yo_t_14055258122462295291)(__yo_v_cell));
  __yo_t_14055258122462295291 __yo_v_b = _file____User_temp_80101994452745618800;
  if (__yo_v_placed) {
    __yo_t_14055258122462295291* _file____User_temp_125537310307654172480 = (&__yo_v_b);
    size_t* __yo_place_ptr_358094 = &((*((size_t*)(_file____User_temp_125537310307654172480)))); // Evaluate the place once
    size_t _file____User_temp_87800070126223620960; memcpy(&_file____User_temp_87800070126223620960, __yo_place_ptr_358094, sizeof(_file____User_temp_87800070126223620960)); // Save old value by bytes through the place pointer
    (*__yo_place_ptr_358094) = ((__yo_v_addr) | (1ULL));
  }
  else {
  }
  return __yo_v_b;
}
static inline size_t yo_id_8214573905335600973000000__ret_usize_self_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64() {
  return 8ULL;
}
__attribute__((error("yo: the body of yo_id_8214573905335600973000000 failed to transpile — its definition-time evaluation failed and was swallowed (run yo check with YO_DEBUG_SWALLOW=1); this call would abort at runtime")))
static inline size_t yo_id_8214573905335600973000000() {
  fflush(stdout); fprintf(stderr, "yo: FATAL: reached yo_id_8214573905335600973000000, whose body failed to transpile - its definition-time evaluation failed and was swallowed. Re-run `yo check` with YO_DEBUG_SWALLOW=1 to see the original error.\n");
  __yo_abort(); /* superseded generic original: all call sites dispatch a specialization */
}
static inline bool __yo_fs_10537380539352591547(__yo_t_17410843469008233236 __yo_v_self) {
  bool __Users_yiyiw_temp_54470477425429870711;
  switch ((__yo_v_self).tag) {
  case __YO_T_17410843469008233236_SOME: {
    __Users_yiyiw_temp_54470477425429870711 = true;
    break;
    break;
  }
  case __YO_T_17410843469008233236_NONE: {
    __Users_yiyiw_temp_54470477425429870711 = false;
    break;
    break;
  }
  }
  return __Users_yiyiw_temp_54470477425429870711;
}
static inline size_t yo_id_10473572337989389263000000(size_t __yo_v_align) {
  size_t __Users_yiyiw_temp_98880707619845486090;
  if (((__yo_v_align) > (16ULL))) {
    __Users_yiyiw_temp_98880707619845486090 = __yo_v_align;
  }
  else {
    __Users_yiyiw_temp_98880707619845486090 = 16ULL;
  }
  return __Users_yiyiw_temp_98880707619845486090;
}
static inline void yo_id_15123360756507590381000000_str_id_str_rtparam0_bool_rtparam1_comptime_str_ret_unit(bool __yo_v_flag, __yo_str __yo_v_msg) {
  if (__yo_v_flag) {
  }
  else {
    yo_id_8642422075013260660000000_str_id_str_rtparam0_str_ret_never((__yo_str)(__yo_v_msg));
  }
}
static inline void yo_id_8642422075013260660000000_str_id_str_rtparam0_str_ret_never(__yo_str __yo_v_msg) {
  __yo_t_14092231191552492466 _file____User_temp_135206620582534982770 = yo_id_12746342897124908213000000(__yo_v_msg);
  __yo_t_13116959552353239573 _file____User_temp_116730548133246015980 = yo_id_9728679674106214903000000(_file____User_temp_135206620582534982770);
  __yo_t_13116959552353239573 __yo_v_buf = _file____User_temp_116730548133246015980;
yo_id_4683339436075136311000012(&(_file____User_temp_135206620582534982770));
  uint8_t* _file____User_temp_15101951290390283611 = yo_id_1003819649108506885000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_enum_std__prelude_Call_s2_r7934c2_n215_value___u8_(__yo_v_buf);
  if (_file____User_temp_15101951290390283611 != NULL) {
    uint8_t* __yo_v_p = _file____User_temp_15101951290390283611;
    fflush(stdout); fprintf(stderr, "%s (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/assert.yo:39:17)\n", (const char*)__yo_v_p);
    __yo_abort();
  } else {
    fflush(stdout); fprintf(stderr, "%s\n", "panic: <empty message> (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/assert.yo:40:14)");
    __yo_abort();
  }
yo_id_4683339436075136311000012(&(__yo_v_buf));
  __yo_abort();  // unreachable: every path through the tail diverges
}
static inline int64_t yo_id_11414368364768024594000000(__yo_t_11525270084776537618 __yo_v_c) {
  __yo_t_14628988833698074628 __yo_seq_0 = __yo_v_c->_u42_;
  __yo_t_15457189750574387727 __yo_ref_spill_0 = (__yo_t_15457189750574387727){};
  int64_t _file____User_temp_120734622141618704261 = __yo_fs_10320920881545732440(__yo_seq_0, (&(__yo_ref_spill_0)));
  return _file____User_temp_120734622141618704261;
}
static inline int64_t __yo_fs_10320920881545732440(__yo_t_14628988833698074628 __yo_v_self, __yo_t_15457189750574387727* __yo_v_body) {
  __yo_t_17273221453342353905* _file____User_temp_184103240526309593560 = (&(*((__yo_t_14055258122462295291)((uintptr_t)(__yo_v_self._slot) & ~(uintptr_t)1))));
  __yo_t_17273221453342353905* __yo_v_slot = _file____User_temp_184103240526309593560;
  if ((((*__yo_v_slot)._borrow) < (0LL))) {
    fflush(stdout); fprintf(stderr, "%s\n", "RefCell.with: the value is mutably borrowed (a with_mut or replace_with body is running) (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/sync/refcell.yo:115:7)");
    __yo_abort();
  }
  else {
  }
  intptr_t _file____User_temp_96402172023867855500; memcpy(&_file____User_temp_96402172023867855500, &((*__yo_v_slot)._borrow), sizeof(_file____User_temp_96402172023867855500)); // Save old value by bytes
  (*__yo_v_slot)._borrow = (__yo_add_chk_s64(((*__yo_v_slot)._borrow), (1LL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/sync/refcell.yo", 117, 53));
  __yo_t_3481900617378444705 _file____User_temp_151778985302256921710 = (__yo_t_3481900617378444705){ ._mark = (&(*__yo_v_slot)._borrow), ._taken = 1LL };
  __yo_t_3481900617378444705 _release = _file____User_temp_151778985302256921710;
  int64_t _file____User_temp_90264837178765676120 = (*__yo_v_slot)._value;
  int64_t _file____User_temp_71846511080178997550 = closure_yo_id_10290271166824290559000000(&((*__yo_v_body)), _file____User_temp_90264837178765676120);
  int64_t __yo_scope_ret = _file____User_temp_71846511080178997550;
yo_id_4683339436075136311000008(&(_release));
  return __yo_scope_ret;
}
static inline int64_t closure_yo_id_10290271166824290559000000(void* closure_context, int64_t __yo_v_v) {
  return __yo_v_v;
}
static inline void yo_id_866004978471109708000000(__yo_t_11525270084776537618 __yo_v_c, int64_t __yo_v_v) {
  __yo_t_14628988833698074628 __yo_seq_0 = __yo_v_c->_u42_;
  __yo_t_3853329087625634136 __capture_closure_yo_id_13018260091200808102000000_0 = (__yo_t_3853329087625634136){ .__yo_v_v = __yo_v_v };
  __yo_fs_15091979668306348434(__yo_seq_0, __capture_closure_yo_id_13018260091200808102000000_0);
}
static inline void __yo_fs_15091979668306348434(__yo_t_14628988833698074628 __yo_v_self, __yo_t_3853329087625634136 __yo_v_body) {
  __yo_t_17273221453342353905* _file____User_temp_145256457492428165600 = (&(*((__yo_t_14055258122462295291)((uintptr_t)(__yo_v_self._slot) & ~(uintptr_t)1))));
  __yo_t_17273221453342353905* __yo_v_slot = _file____User_temp_145256457492428165600;
  if ((((*__yo_v_slot)._borrow) != (0LL))) {
    fflush(stdout); fprintf(stderr, "%s\n", "RefCell.with_mut: the value is already borrowed (a with, with_mut or replace_with body is running) (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/sync/refcell.yo:136:7)");
    __yo_abort();
  }
  else {
  }
  intptr_t _file____User_temp_14388142928204151330; memcpy(&_file____User_temp_14388142928204151330, &((*__yo_v_slot)._borrow), sizeof(_file____User_temp_14388142928204151330)); // Save old value by bytes
  (*__yo_v_slot)._borrow = -1LL;
  __yo_t_3481900617378444705 _file____User_temp_130587435344107222820 = (__yo_t_3481900617378444705){ ._mark = (&(*__yo_v_slot)._borrow), ._taken = -1LL };
  __yo_t_3481900617378444705 _release = _file____User_temp_130587435344107222820;
  closure_yo_id_13018260091200808102000000(&(__yo_v_body), (&((*__yo_v_slot)._value)));
yo_id_4683339436075136311000008(&(_release));
}
static inline void closure_yo_id_13018260091200808102000000(void* closure_context, int64_t* __yo_v_slot) {
  int64_t _file____User_temp_129696124608193973570; memcpy(&_file____User_temp_129696124608193973570, &((*__yo_v_slot)), sizeof(_file____User_temp_129696124608193973570)); // Save old value by bytes
  (*__yo_v_slot) = ((__yo_t_3853329087625634136*)closure_context)->__yo_v_v;
}
static inline __yo_t_11525270084776537618 __yo_fs_11880253359316621459(__yo_t_11525270084776537618 __yo_v_self) {
  __yo_t_11525270084776537618 __yo_seq_0 = __yo_v_self;
  __yo_t_14628988833698074628* _file____User_temp_111634536542199382830 = ((__yo_t_14628988833698074628*)(__yo_seq_0));
  __yo_t_14628988833698074628* __yo_v_cell = _file____User_temp_111634536542199382830;
  __yo_incr_rc(((void*)(__yo_v_cell)));
  __yo_t_11525270084776537618 _file____User_temp_26425851488842761230 = __yo_fs_10408201740229547987(__yo_v_cell);
  return _file____User_temp_26425851488842761230;
}
static inline __yo_t_11525270084776537618 __yo_fs_10408201740229547987(__yo_t_14628988833698074628* __yo_v_p) {
  return (*(((__yo_t_11525270084776537618*)((&__yo_v_p)))));
}
static inline __yo_t_13022183722425026888 yo_id_3489702156576812726000000(int64_t __yo_v_balance) {
  __yo_t_11525270084776537618 _file____User_temp_115889456498272611960 = yo_id_17129515862386735968000000((int64_t)(__yo_v_balance));
  __yo_t_11525270084776537618 __yo_v_cell = _file____User_temp_115889456498272611960;
  __yo_t_13022183722425026888 _file____User_temp_174925629898589663000 = (__yo_t_13022183722425026888){ .__yo_v_cell = __yo_v_cell };
  return _file____User_temp_174925629898589663000;
}
static inline __yo_t_309526594765573312 yo_id_17052300613295564722000000(int64_t __yo_v_balance) {
  __yo_t_11525270084776537618 _file____User_temp_52953368976261599790 = yo_id_17129515862386735968000000((int64_t)(__yo_v_balance));
  __yo_t_11525270084776537618 __yo_v_cell = _file____User_temp_52953368976261599790;
  __yo_t_309526594765573312 _file____User_temp_101946671835028315630 = (__yo_t_309526594765573312){ .__yo_v_cell = __yo_v_cell };
  return _file____User_temp_101946671835028315630;
}
static inline __yo_t_2616391141423248807 yo_id_6508998963523541086000000(int64_t __yo_v_balance) {
  __yo_t_11525270084776537618 _file____User_temp_61869352587924577110 = yo_id_17129515862386735968000000((int64_t)(__yo_v_balance));
  __yo_t_11525270084776537618 __yo_v_cell = _file____User_temp_61869352587924577110;
  __yo_t_2616391141423248807 _file____User_temp_112154603599816328420 = (__yo_t_2616391141423248807){ .__yo_v_cell = __yo_v_cell };
  return _file____User_temp_112154603599816328420;
}
static inline void yo_id_8825413198641738840000000_str_id_str_rtparam0_comptime_str_ret_unit(__yo_str __yo_v_v) {
  __yo_t_14092231191552492466 _file____User_temp_38300354566986682990 = yo_id_12746342897124908213000000(__yo_v_v);
  yo_id_17916637617276111774000000((__yo_str)(yo_id_5147629781996670945000000((&(_file____User_temp_38300354566986682990)))), (FILE*)(stdout));
yo_id_4683339436075136311000012(&(_file____User_temp_38300354566986682990));
  yo_id_17267293623258206392000000((FILE*)(stdout));
}
static inline void yo_id_17916637617276111774000000(__yo_str __yo_v_s, FILE* __yo_v_stream) {
  size_t _file____User_temp_75753842696793200850 = (__yo_v_s.len);
  size_t __yo_v_str_bytes_len = _file____User_temp_75753842696793200850;
  if (((__yo_v_str_bytes_len) > (0ULL))) {
    size_t _file____User_temp_125998651910785678500 = fwrite(((void*)(((uint8_t*)__yo_v_s.ptr))), 1ULL, __yo_v_str_bytes_len, __yo_v_stream);
    size_t _w = _file____User_temp_125998651910785678500;
  }
  else {
  }
}
static inline __yo_str yo_id_5147629781996670945000000(__yo_t_14092231191552492466* __yo_v_self) {
  size_t _file____User_temp_101108125675724746961 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize((*__yo_v_self));
  return yo_id_17958619355192069216000000(__yo_v_self, 0ULL, _file____User_temp_101108125675724746961);
}
static inline __yo_str yo_id_17958619355192069216000000(__yo_t_14092231191552492466* __yo_v_self, size_t __yo_v_start, size_t __yo_v_end) {
  size_t _file____User_temp_158413803722952048331 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize((*__yo_v_self));
  size_t __yo_v_total = _file____User_temp_158413803722952048331;
  size_t _file____User_temp_15725947756734395710;
  if (((__yo_v_end) > (__yo_v_total))) {
    _file____User_temp_15725947756734395710 = __yo_v_total;
  }
  else {
    _file____User_temp_15725947756734395710 = __yo_v_end;
  }
  size_t __yo_v_e = _file____User_temp_15725947756734395710;
  size_t _file____User_temp_165830997310665151440;
  if (((__yo_v_start) > (__yo_v_e))) {
    _file____User_temp_165830997310665151440 = __yo_v_e;
  }
  else {
    _file____User_temp_165830997310665151440 = __yo_v_start;
  }
  size_t __yo_v_st = _file____User_temp_165830997310665151440;
  bool _file____User_temp_75461236021713095332 = yo_id_13067786747283958373000000((*__yo_v_self), __yo_v_st);
  if ((!(_file____User_temp_75461236021713095332))) {
    fflush(stdout); fprintf(stderr, "%s\n", "String range: start is not on a UTF-8 character boundary (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/string/string.yo:609:7)");
    __yo_abort();
  }
  else {
  }
  bool _file____User_temp_143734819999281406142 = yo_id_13067786747283958373000000((*__yo_v_self), __yo_v_e);
  if ((!(_file____User_temp_143734819999281406142))) {
    fflush(stdout); fprintf(stderr, "%s\n", "String range: end is not on a UTF-8 character boundary (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/string/string.yo:612:7)");
    __yo_abort();
  }
  else {
  }
  uint8_t* _file____User_temp_34239656187616819970;
  uint8_t* _file____User_temp_14902270309422786722 = yo_id_1003819649108506885000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_enum_std__prelude_Call_s2_r7934c2_n215_value___u8_((*__yo_v_self));
  if (_file____User_temp_14902270309422786722 != NULL) {
    uint8_t* __yo_v_p = _file____User_temp_14902270309422786722;
    _file____User_temp_34239656187616819970 = __yo_v_p;
  } else {
    _file____User_temp_34239656187616819970 = ((uint8_t*)(__yo_str){ .ptr = (const uint8_t*)"", .len = 0 }.ptr);
  }
  uint8_t* __yo_v_base = _file____User_temp_34239656187616819970;
  __yo_str _file____User_temp_165057415566329747320 = (__yo_str){ .ptr = (const uint8_t*)(__yo_v_base + __yo_v_st), .len = (__yo_sub_chk_u64((__yo_v_e), (__yo_v_st), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/string/string.yo", 620, 60)) };
  __yo_str __yo_v_view = _file____User_temp_165057415566329747320;
  return __yo_v_view;
}
static inline bool yo_id_13067786747283958373000000(__yo_t_14092231191552492466 __yo_v_self, size_t __yo_v_index) {
  size_t _file____User_temp_171383169400241330471 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_v_self);
  size_t __yo_v_n = _file____User_temp_171383169400241330471;
  bool _file____User_temp_103860881714533175800;
  if (((__yo_v_index) == (0ULL))) {
    _file____User_temp_103860881714533175800 = true;
  }
  else {
    if (((__yo_v_index) == (__yo_v_n))) {
      _file____User_temp_103860881714533175800 = true;
    }
    else {
      if (((__yo_v_index) > (__yo_v_n))) {
        _file____User_temp_103860881714533175800 = false;
      }
      else {
        uint8_t _file____User_temp_107264401873745786482 = (*yo_id_15801681647011869508000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_u8(&__yo_v_self, __yo_v_index));
        bool _file____User_temp_120255395640456717871 = yo_id_4328187565250169179000000((uint8_t)(_file____User_temp_107264401873745786482));
        _file____User_temp_103860881714533175800 = _file____User_temp_120255395640456717871;
      }
    }
  }
  return _file____User_temp_103860881714533175800;
}
static inline bool yo_id_4328187565250169179000000(uint8_t __yo_v_b) {
  return ((((__yo_v_b) & (192))) != (128));
}
static inline uint8_t* yo_id_15801681647011869508000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_u8(__yo_t_13116959552353239573* __yo_v_self, size_t __yo_v_idx) {
  if (((__yo_v_idx) >= ((*__yo_v_self)._length))) {
    fflush(stdout); fprintf(stderr, "%s\n", "ArrayList: index out of bounds (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:936:9)");
    __yo_abort();
  }
  else {
  }
  uint8_t* _file____User_temp_145470558500873875630;
  uint8_t* _file____User_temp_174451469058995860730 = (*__yo_v_self)._ptr;
  if (_file____User_temp_174451469058995860730 != NULL) {
    uint8_t* _ptr = _file____User_temp_174451469058995860730;
    _file____User_temp_145470558500873875630 = (_ptr + __yo_v_idx);
  } else {
    fflush(stdout); fprintf(stderr, "%s\n", "ArrayList: index on empty list (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/collections/array-list.yo:941:18)");
    __yo_abort();
    _file____User_temp_145470558500873875630 = (*((uint8_t**)NULL));
  }
  return _file____User_temp_145470558500873875630;
}
static inline void yo_id_17267293623258206392000000(FILE* __yo_v_stream) {
  size_t _file____User_temp_110260961931099247060 = fwrite(((void*)("\n")), 1ULL, 1ULL, __yo_v_stream);
  size_t _n = _file____User_temp_110260961931099247060;
}
static inline __yo_t_16058403129057660583 yo_id_6595288814116174880000000(int64_t __yo_v_value) {
  __yo_t_428665952938070504 _file____User_temp_125354517869847943220 = __yo_fs_4905307096350331295((__yo_t_14846932616464297506){ .tag = __YO_T_14846932616464297506_NONE });
  __yo_t_6782283423368821846 _file____User_temp_137235004892285265610 = __yo_fs_878980781398179450(_file____User_temp_125354517869847943220, (__yo_t_17410843469008233236){ .tag = __YO_T_17410843469008233236_NONE });
  __yo_t_6782283423368821846 __yo_v_cell = _file____User_temp_137235004892285265610;
  __yo_t_6782283423368821846 _file____User_temp_122664605883137690800 = __yo_fs_2976239947176189257(__yo_v_cell);
  __yo_t_6782283423368821846 __yo_v_keep = _file____User_temp_122664605883137690800;
  __yo_t_5147803409499135521 _file____User_temp_73905351685689473520 = (__yo_t_5147803409499135521){ .__yo_v_cell = __yo_v_cell, .__yo_v_value = __yo_v_value };
  __yo_t_5147803409499135521 __yo_v_run = _file____User_temp_73905351685689473520;
  __yo_t_17099863129932920879 _file____User_temp_57307588593494387380 = __yo_fs_5873408959771379985(__yo_v_run, (__yo_t_17410843469008233236){ .tag = __YO_T_17410843469008233236_NONE });
  __yo_t_8212593872214777973 _file____User_temp_57403202124664693440 = {
    .data = _file____User_temp_57307588593494387380,
    .vtable = &__yo_vtable___yo_t_5147803409499135521___yo_t_8212593872214777973
  };
  __yo_t_17427881145356278919 __yo_v_d = _file____User_temp_57403202124664693440;
  __yo_t_16058403129057660583 _file____User_temp_20841280862718624060 = (__yo_t_16058403129057660583){ .__yo_v_cell = __yo_v_keep, .__yo_v_run = __yo_v_d };
  return _file____User_temp_20841280862718624060;
}
static inline __yo_t_6782283423368821846 __yo_fs_878980781398179450(__yo_t_428665952938070504 __yo_v_value, __yo_t_17410843469008233236 __yo_v_alloc) {
  __yo_t_428665952938070504 __yo_cell_payload_359349 = __yo_v_value;
  __yo_t_17410843469008233236 __yo_cell_alloc_359349 = __yo_v_alloc;
  __yo_t_13849170604114177508* _file____User_temp_138486470325589908961 = __yo_new___yo_t_13849170604114177508(((__yo_cell_alloc_359349.tag == __YO_T_17410843469008233236_SOME) ? (__yo_alloc_scope_t){ (void*)__yo_cell_alloc_359349.data.__yo_v_Some.__yo_v_value.__yo_v_ctx, (const void*)__yo_cell_alloc_359349.data.__yo_v_Some.__yo_v_value.__yo_v_vtable } : (__yo_alloc_scope_t){ 0, 0 }), __yo_cell_payload_359349);
  __yo_t_6782283423368821846 _file____User_temp_138390856794419602901 = ((__yo_t_6782283423368821846)(_file____User_temp_138486470325589908961));
  __yo_t_6782283423368821846 __yo_v_cell = _file____User_temp_138390856794419602901;
  return __yo_v_cell;
}
static inline __yo_t_428665952938070504 __yo_fs_4905307096350331295(__yo_t_14846932616464297506 __yo_v_value) {
  __yo_t_4533223314889488179 _file____User_temp_86337419624880829731 = (__yo_t_4533223314889488179){ ._borrow = 0LL, ._value = __yo_v_value };
  __yo_t_6627337755547770077 _file____User_temp_86289546888597984041 = __yo_fs_6547136527062777040(_file____User_temp_86337419624880829731, (__yo_t_17410843469008233236){ .tag = __YO_T_17410843469008233236_NONE });
  __yo_t_428665952938070504 _file____User_temp_23431610773171210221 = (__yo_t_428665952938070504){ ._slot = _file____User_temp_86289546888597984041 };
  return _file____User_temp_23431610773171210221;
}
static inline __yo_t_6627337755547770077 __yo_fs_6547136527062777040(__yo_t_4533223314889488179 __yo_v_value, __yo_t_17410843469008233236 __yo_v_alloc) {
  size_t _file____User_temp_12821937388707269591 = __yo_fs_8569840264489313625();
  size_t __yo_v_al = _file____User_temp_12821937388707269591;
  bool _file____User_temp_121048241600962666961 = __yo_fs_10537380539352591547(__yo_v_alloc);
  bool __yo_v_placed = _file____User_temp_121048241600962666961;
  size_t _file____User_temp_51079985600379842651;
  switch ((__yo_v_alloc).tag) {
  case __YO_T_17410843469008233236_SOME: {
    __yo_t_7699511410006160807 __yo_pat___yo_v_a = __yo_v_alloc.data.__yo_v_Some.__yo_v_value;
    __yo_t_7699511410006160807 __yo_v_a = __yo_pat___yo_v_a;
    size_t _file____User_temp_32764623580719842171 = yo_id_10473572337989389263000000((size_t)(__yo_v_al));
    size_t __yo_v_span = _file____User_temp_32764623580719842171;
    void* _file____User_temp_121224732935663723771;
    void* _file____User_temp_95886960956647032561 = __yo_v_a.__yo_v_ctx;
    size_t _file____User_temp_102272671603947390781 = (__yo_add_chk_u64((__yo_v_span), (24ULL), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10285, 40));
    void* _file____User_temp_90631460301994039969 = (((void* (*)(void*, size_t, size_t))(*__yo_v_a.__yo_v_vtable).__yo_v_alloc)((void*)(_file____User_temp_95886960956647032561), (size_t)(_file____User_temp_102272671603947390781), (size_t)(__yo_v_span)));
    if (_file____User_temp_90631460301994039969 != NULL) {
      void* __yo_v_b = _file____User_temp_90631460301994039969;
      _file____User_temp_121224732935663723771 = __yo_v_b;
    } else {
      fflush(stdout); fprintf(stderr, "%s\n", "Box.new: out of memory (at /Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo:10287:20)");
      __yo_abort();
      _file____User_temp_121224732935663723771 = (*((void**)NULL));
    }
    void* __yo_v_raw = _file____User_temp_121224732935663723771;
    uint8_t* _file____User_temp_95587788113693333501 = (((uint8_t*)(__yo_v_raw)) + __yo_v_span);
    uint8_t* __yo_v_payload = _file____User_temp_95587788113693333501;
    void* __yo_seq_0 = __yo_v_a.__yo_v_ctx;
    __yo_t_7130000636917690199 _file____User_temp_121127819394847385921 = (__yo_t_7130000636917690199){ .__yo_v_ctx = __yo_seq_0, .__yo_v_vtable = __yo_v_a.__yo_v_vtable };
    __yo_t_7130000636917690199* __yo_place_ptr_359028 = &((*((__yo_t_7130000636917690199*)((__yo_v_payload - 16ULL))))); // Evaluate the place once
    __yo_t_7130000636917690199 _file____User_temp_127445998037956270271; memcpy(&_file____User_temp_127445998037956270271, __yo_place_ptr_359028, sizeof(_file____User_temp_127445998037956270271)); // Save old value by bytes through the place pointer
    (*__yo_place_ptr_359028) = _file____User_temp_121127819394847385921;
    uint8_t** _file____User_temp_4740958377114597791 = (&__yo_v_payload);
    _file____User_temp_51079985600379842651 = (*((size_t*)(_file____User_temp_4740958377114597791)));
    break;
    break;
  }
  case __YO_T_17410843469008233236_NONE: {
    size_t _file____User_temp_35252655379584406261;
    { // begin block
      void* _file____User_temp_89689031027995006901;
      void* _file____User_temp_162169896754035484163;
      if (((__yo_v_al) > (16ULL))) {
        size_t __yo_seq_1 = __yo_v_al;
        size_t _file____User_temp_65225417919763172261 = (__yo_mul_chk_u64(((__yo_div_guard_u((unsigned long long)(__yo_v_al), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10301, 98), (((__yo_sub_chk_u64(((__yo_add_chk_u64((24ULL), (__yo_v_al), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10301, 80))), (1ULL), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10301, 86))) / (__yo_v_al)))), (__yo_v_al), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10301, 104));
        _file____User_temp_162169896754035484163 = __yo_aligned_alloc(__yo_seq_1, _file____User_temp_65225417919763172261);
      }
      else {
        _file____User_temp_162169896754035484163 = __yo_malloc(24ULL);
      }
      if (_file____User_temp_162169896754035484163 != NULL) {
        void* __yo_v_b = _file____User_temp_162169896754035484163;
        _file____User_temp_89689031027995006901 = __yo_v_b;
      } else {
        fflush(stdout); fprintf(stderr, "%s\n", "Box.new: out of memory (at /Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo:10305:22)");
        __yo_abort();
        _file____User_temp_89689031027995006901 = (*((void**)NULL));
      }
      void* __yo_v_raw = _file____User_temp_89689031027995006901;
      void** _file____User_temp_181970167343041954671 = (&__yo_v_raw);
      _file____User_temp_35252655379584406261 = (*((size_t*)(_file____User_temp_181970167343041954671)));
    } // end begin block
    size_t _file____User_temp_126028315387580635341 = _file____User_temp_35252655379584406261;
    _file____User_temp_51079985600379842651 = _file____User_temp_126028315387580635341;
    break;
    break;
  }
  }
  size_t __yo_v_addr = _file____User_temp_51079985600379842651;
  __yo_t_4533223314889488179* __yo_v_cell = ((__yo_t_4533223314889488179*)(__yo_v_addr));
  (*(__yo_v_cell) = (__yo_v_value));
  __yo_t_6627337755547770077 _file____User_temp_80101994452745618801 = ((__yo_t_6627337755547770077)(__yo_v_cell));
  __yo_t_6627337755547770077 __yo_v_b = _file____User_temp_80101994452745618801;
  if (__yo_v_placed) {
    __yo_t_6627337755547770077* _file____User_temp_125537310307654172481 = (&__yo_v_b);
    size_t* __yo_place_ptr_359208 = &((*((size_t*)(_file____User_temp_125537310307654172481)))); // Evaluate the place once
    size_t _file____User_temp_87800070126223620961; memcpy(&_file____User_temp_87800070126223620961, __yo_place_ptr_359208, sizeof(_file____User_temp_87800070126223620961)); // Save old value by bytes through the place pointer
    (*__yo_place_ptr_359208) = ((__yo_v_addr) | (1ULL));
  }
  else {
  }
  return __yo_v_b;
}
static inline size_t __yo_fs_8569840264489313625() {
  return 8ULL;
}
static inline __yo_t_6782283423368821846 __yo_fs_2976239947176189257(__yo_t_6782283423368821846 __yo_v_self) {
  __yo_t_6782283423368821846 __yo_seq_0 = __yo_v_self;
  __yo_t_428665952938070504* _file____User_temp_111634536542199382831 = ((__yo_t_428665952938070504*)(__yo_seq_0));
  __yo_t_428665952938070504* __yo_v_cell = _file____User_temp_111634536542199382831;
  __yo_incr_rc(((void*)(__yo_v_cell)));
  __yo_t_6782283423368821846 _file____User_temp_26425851488842761231 = __yo_fs_11080914522707365522(__yo_v_cell);
  return _file____User_temp_26425851488842761231;
}
static inline __yo_t_6782283423368821846 __yo_fs_11080914522707365522(__yo_t_428665952938070504* __yo_v_p) {
  return (*(((__yo_t_6782283423368821846*)((&__yo_v_p)))));
}
static inline void __yo_fs_4871276756554777203(__yo_t_428665952938070504 __yo_v_self, __yo_t_789904415349558032 __yo_v_body) {
  __yo_t_4533223314889488179* _file____User_temp_145256457492428165601 = (&(*((__yo_t_6627337755547770077)((uintptr_t)(__yo_v_self._slot) & ~(uintptr_t)1))));
  __yo_t_4533223314889488179* __yo_v_slot = _file____User_temp_145256457492428165601;
  if ((((*__yo_v_slot)._borrow) != (0LL))) {
    fflush(stdout); fprintf(stderr, "%s\n", "RefCell.with_mut: the value is already borrowed (a with, with_mut or replace_with body is running) (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/sync/refcell.yo:136:7)");
    __yo_abort();
  }
  else {
  }
  intptr_t _file____User_temp_14388142928204151331; memcpy(&_file____User_temp_14388142928204151331, &((*__yo_v_slot)._borrow), sizeof(_file____User_temp_14388142928204151331)); // Save old value by bytes
  (*__yo_v_slot)._borrow = -1LL;
  __yo_t_3481900617378444705 _file____User_temp_130587435344107222821 = (__yo_t_3481900617378444705){ ._mark = (&(*__yo_v_slot)._borrow), ._taken = -1LL };
  __yo_t_3481900617378444705 _release = _file____User_temp_130587435344107222821;
  closure_yo_id_3919749960750859288000000(&(__yo_v_body), (&((*__yo_v_slot)._value)));
yo_id_4683339436075136311000008(&(_release));
}
static inline void closure_yo_id_3919749960750859288000000(void* closure_context, __yo_t_14846932616464297506* __yo_v_slot) {
  __yo_t_14846932616464297506 _file____User_temp_101041125626983052480; memcpy(&_file____User_temp_101041125626983052480, &((*__yo_v_slot)), sizeof(_file____User_temp_101041125626983052480)); // Save old value by bytes
  __yo_t_14846932616464297506 _file____User_temp_100983423256745892700 = (__yo_t_14846932616464297506){ .tag = __YO_T_14846932616464297506_SOME, .data = { .__yo_v_Some = { .__yo_v_value = ((__yo_t_789904415349558032*)closure_context)->__yo_v_value } } };
  (*__yo_v_slot) = _file____User_temp_100983423256745892700;
}
static inline __yo_t_17099863129932920879 __yo_fs_5873408959771379985(__yo_t_5147803409499135521 __yo_v_value, __yo_t_17410843469008233236 __yo_v_alloc) {
  __yo_t_5147803409499135521 __yo_cell_payload_359522 = __yo_v_value;
  __yo_t_17410843469008233236 __yo_cell_alloc_359522 = __yo_v_alloc;
  __yo_t_12967118972364768789* _file____User_temp_138486470325589908962 = __yo_new___yo_t_12967118972364768789(((__yo_cell_alloc_359522.tag == __YO_T_17410843469008233236_SOME) ? (__yo_alloc_scope_t){ (void*)__yo_cell_alloc_359522.data.__yo_v_Some.__yo_v_value.__yo_v_ctx, (const void*)__yo_cell_alloc_359522.data.__yo_v_Some.__yo_v_value.__yo_v_vtable } : (__yo_alloc_scope_t){ 0, 0 }), __yo_cell_payload_359522);
  __yo_t_17099863129932920879 _file____User_temp_138390856794419602902 = ((__yo_t_17099863129932920879)(_file____User_temp_138486470325589908962));
  __yo_t_17099863129932920879 __yo_v_cell = _file____User_temp_138390856794419602902;
  return __yo_v_cell;
}
__attribute__((error("yo: the body of yo_id_1347265329810622308000000 failed to transpile — its definition-time evaluation failed and was swallowed (run yo check with YO_DEBUG_SWALLOW=1); this call would abort at runtime")))
static inline int64_t yo_id_1347265329810622308000000(__yo_t_16058403129057660583 __yo_v_t) {
  fflush(stdout); fprintf(stderr, "yo: FATAL: reached yo_id_1347265329810622308000000, whose body failed to transpile - its definition-time evaluation failed and was swallowed. Re-run `yo check` with YO_DEBUG_SWALLOW=1 to see the original error.\n");
  __yo_abort(); /* untranspilable body in a value-returning fn: aborting beats falling off the end (UB) */
}
static inline __yo_t_17427881145356278919 yo_id_2202051294158481984000000_rtparam0_gs_yo_id_7172592453496072257000000_dyn_Fn______unit_ret_gs_yo_id_7172592453496072257000000_dyn_Fn______unit(__yo_t_17427881145356278919 __yo_v_self) {
  __yo_t_17427881145356278919 __yo_seq_0 = __yo_v_self;
  __yo_t_8212593872214777973 _file____User_temp_111634536542199382832 = ((__yo_t_8212593872214777973)(__yo_seq_0));
  __yo_t_8212593872214777973 __yo_v_cell = _file____User_temp_111634536542199382832;
  __yo_incr_rc(((void*)(__yo_v_cell).data));
  __yo_t_17427881145356278919 _file____User_temp_26425851488842761232 = __yo_fs_16422394297545286168(__yo_v_cell);
  return _file____User_temp_26425851488842761232;
}
static inline __yo_t_17427881145356278919 __yo_fs_16422394297545286168(__yo_t_8212593872214777973 __yo_v_p) {
  return (*(((__yo_t_17427881145356278919*)((&__yo_v_p)))));
}
static inline __yo_t_14846932616464297506 __yo_fs_17640082936209721804(__yo_t_428665952938070504 __yo_v_self, __yo_t_11750034967022175239* __yo_v_body) {
  __yo_t_4533223314889488179* _file____User_temp_184103240526309593561 = (&(*((__yo_t_6627337755547770077)((uintptr_t)(__yo_v_self._slot) & ~(uintptr_t)1))));
  __yo_t_4533223314889488179* __yo_v_slot = _file____User_temp_184103240526309593561;
  if ((((*__yo_v_slot)._borrow) < (0LL))) {
    fflush(stdout); fprintf(stderr, "%s\n", "RefCell.with: the value is mutably borrowed (a with_mut or replace_with body is running) (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/sync/refcell.yo:115:7)");
    __yo_abort();
  }
  else {
  }
  intptr_t _file____User_temp_96402172023867855501; memcpy(&_file____User_temp_96402172023867855501, &((*__yo_v_slot)._borrow), sizeof(_file____User_temp_96402172023867855501)); // Save old value by bytes
  (*__yo_v_slot)._borrow = (__yo_add_chk_s64(((*__yo_v_slot)._borrow), (1LL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/sync/refcell.yo", 117, 53));
  __yo_t_3481900617378444705 _file____User_temp_151778985302256921711 = (__yo_t_3481900617378444705){ ._mark = (&(*__yo_v_slot)._borrow), ._taken = 1LL };
  __yo_t_3481900617378444705 _release = _file____User_temp_151778985302256921711;
  __yo_t_14846932616464297506 _file____User_temp_90264837178765676121 = (*__yo_v_slot)._value;
  __yo_t_14846932616464297506 _file____User_temp_71846511080178997551 = closure_yo_id_7704532146928587559000000(&((*__yo_v_body)), _file____User_temp_90264837178765676121);
  __yo_t_14846932616464297506 __yo_scope_ret = _file____User_temp_71846511080178997551;
yo_id_4683339436075136311000008(&(_release));
  return __yo_scope_ret;
}
static inline __yo_t_14846932616464297506 fn_yo_id_8812036861769262610000000_rtparam0_enum_std__prelude_Call_s2_r7934c2_n175_value_i64_ret_enum_std__prelude_Call_s2_r7934c2_n175_value_i64(__yo_t_14846932616464297506 __yo_v_self) {
  __yo_t_14846932616464297506 _file____User_temp_22065572344462284830;
  switch ((__yo_v_self).tag) {
  case __YO_T_14846932616464297506_NONE: {
    _file____User_temp_22065572344462284830 = (__yo_t_14846932616464297506){ .tag = __YO_T_14846932616464297506_NONE };
    break;
    break;
  }
  case __YO_T_14846932616464297506_SOME: {
    int64_t* __yo_pat___yo_v_v = &(__yo_v_self.data.__yo_v_Some.__yo_v_value);
    int64_t* __yo_v_v = __yo_pat___yo_v_v;
    int64_t _file____User_temp_74411335274407250670 = fn_yo_id_799248390830526047000000((*__yo_v_v));
    __yo_t_14846932616464297506 _file____User_temp_74478867278598724541 = (__yo_t_14846932616464297506){ .tag = __YO_T_14846932616464297506_SOME, .data = { .__yo_v_Some = { .__yo_v_value = _file____User_temp_74411335274407250670 } } };
    _file____User_temp_22065572344462284830 = _file____User_temp_74478867278598724541;
    break;
    break;
  }
  }
  return _file____User_temp_22065572344462284830;
}
static inline int64_t fn_yo_id_799248390830526047000000(int64_t __yo_v_self) {
  return __yo_v_self;
}
static inline __yo_t_14846932616464297506 closure_yo_id_7704532146928587559000000(void* closure_context, __yo_t_14846932616464297506 __yo_v_slot) {
  __yo_t_14846932616464297506 _file____User_temp_14954936165501558690 = fn_yo_id_8812036861769262610000000_rtparam0_enum_std__prelude_Call_s2_r7934c2_n175_value_i64_ret_enum_std__prelude_Call_s2_r7934c2_n175_value_i64(__yo_v_slot);
  return _file____User_temp_14954936165501558690;
}
static inline int64_t __yo_fs_9945388870749016052(__yo_t_428665952938070504 __yo_v_self, __yo_t_12355994942363554960* __yo_v_body) {
  __yo_t_4533223314889488179* _file____User_temp_184103240526309593562 = (&(*((__yo_t_6627337755547770077)((uintptr_t)(__yo_v_self._slot) & ~(uintptr_t)1))));
  __yo_t_4533223314889488179* __yo_v_slot = _file____User_temp_184103240526309593562;
  if ((((*__yo_v_slot)._borrow) < (0LL))) {
    fflush(stdout); fprintf(stderr, "%s\n", "RefCell.with: the value is mutably borrowed (a with_mut or replace_with body is running) (at file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/sync/refcell.yo:115:7)");
    __yo_abort();
  }
  else {
  }
  intptr_t _file____User_temp_96402172023867855502; memcpy(&_file____User_temp_96402172023867855502, &((*__yo_v_slot)._borrow), sizeof(_file____User_temp_96402172023867855502)); // Save old value by bytes
  (*__yo_v_slot)._borrow = (__yo_add_chk_s64(((*__yo_v_slot)._borrow), (1LL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/sync/refcell.yo", 117, 53));
  __yo_t_3481900617378444705 _file____User_temp_151778985302256921712 = (__yo_t_3481900617378444705){ ._mark = (&(*__yo_v_slot)._borrow), ._taken = 1LL };
  __yo_t_3481900617378444705 _release = _file____User_temp_151778985302256921712;
  __yo_t_14846932616464297506 _file____User_temp_90264837178765676122 = (*__yo_v_slot)._value;
  int64_t _file____User_temp_71846511080178997552 = closure_yo_id_14060707352982342677000000(&((*__yo_v_body)), _file____User_temp_90264837178765676122);
  int64_t __yo_scope_ret = _file____User_temp_71846511080178997552;
yo_id_4683339436075136311000008(&(_release));
  return __yo_scope_ret;
}
static inline int64_t closure_yo_id_14060707352982342677000000(void* closure_context, __yo_t_14846932616464297506 __yo_v_slot) {
  int64_t _file____User_temp_17536111480251448940;
  switch ((__yo_v_slot).tag) {
  case __YO_T_14846932616464297506_SOME: {
    int64_t* __yo_pat___yo_v_v = &(__yo_v_slot.data.__yo_v_Some.__yo_v_value);
    int64_t* __yo_v_v = __yo_pat___yo_v_v;
    _file____User_temp_17536111480251448940 = (*__yo_v_v);
    break;
    break;
  }
  case __YO_T_14846932616464297506_NONE: {
    _file____User_temp_17536111480251448940 = 0LL;
    break;
    break;
  }
  }
  return _file____User_temp_17536111480251448940;
}
static inline __yo_t_9565944292266311575 yo_id_11376071952501771688000000() {
  __yo_t_11525270084776537618 _file____User_temp_91991164412901901030 = yo_id_17129515862386735968000000((int64_t)(0LL));
  __yo_t_11525270084776537618 _file____User_temp_78829790324317453580 = yo_id_17129515862386735968000000((int64_t)(0LL));
  __yo_t_9565944292266311575 _file____User_temp_104876583073092826950 = (__yo_t_9565944292266311575){ .__yo_v_front = _file____User_temp_91991164412901901030, .__yo_v_rear = _file____User_temp_78829790324317453580 };
  return _file____User_temp_104876583073092826950;
}
static inline void yo_id_1479501348953641980000000(__yo_t_9565944292266311575 __yo_v_q, int64_t __yo_v_v) {
  __yo_t_11525270084776537618 _file____User_temp_2607297662253778690 = __yo_v_q.__yo_v_rear;
  yo_id_866004978471109708000000(_file____User_temp_2607297662253778690, (int64_t)(__yo_v_v));
}
static inline int64_t yo_id_7879141541338941990000000(__yo_t_9565944292266311575 __yo_v_q) {
  __yo_t_11525270084776537618 _file____User_temp_166764771101691455360 = __yo_v_q.__yo_v_front;
  int64_t _file____User_temp_148509766460327070480 = yo_id_11414368364768024594000000(_file____User_temp_166764771101691455360);
  return _file____User_temp_148509766460327070480;
}
static inline void* yo_id_1798673954568678368000000(void* __yo_v_ctx, size_t __yo_v_size, size_t __yo_v_align) {
  void* _file____User_temp_49103253271623492590;
  if (((__yo_v_align) <= (16ULL))) {
    _file____User_temp_49103253271623492590 = __yo_malloc(__yo_v_size);
  }
  else {
    void* _file____User_temp_1403891672340763241 = yo_id_4503023560423809004000000((size_t)(__yo_v_align), (size_t)(__yo_v_size));
    _file____User_temp_49103253271623492590 = _file____User_temp_1403891672340763241;
  }
  return _file____User_temp_49103253271623492590;
}
static inline void* yo_id_4503023560423809004000000(size_t __yo_v_alignment, size_t __yo_v_size) {
  void* _file____User_temp_38547993830765164720;
  bool __yo_sc_aligned_alloc_r3c32_n0 = true;
  if (!(((__yo_v_alignment) == (0ULL)))) {
    size_t __yo_seq_0 = __yo_v_alignment;
    __yo_sc_aligned_alloc_r3c32_n0 = ((((__yo_seq_0) & ((__yo_sub_chk_u64((__yo_v_alignment), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 146, 36))))) != (0ULL));
  }
  if (__yo_sc_aligned_alloc_r3c32_n0) {
    _file____User_temp_38547993830765164720 = NULL;
  }
  else {
    size_t _file____User_temp_73934575861298858560;
    if (((__yo_v_alignment) < (8ULL))) {
      _file____User_temp_73934575861298858560 = 8ULL;
    }
    else {
      _file____User_temp_73934575861298858560 = __yo_v_alignment;
    }
    size_t __yo_v_effective = _file____User_temp_73934575861298858560;
    void* _file____User_temp_2199517101468837820;
    if (((__yo_v_size) > ((__yo_sub_chk_u64((SIZE_MAX), ((__yo_sub_chk_u64((__yo_v_effective), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 155, 42))), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 155, 29))))) {
      _file____User_temp_2199517101468837820 = NULL;
    }
    else {
      size_t _file____User_temp_152487058809744204100 = (__yo_mul_chk_u64(((__yo_div_guard_u((unsigned long long)(__yo_v_effective), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 157, 58), (((__yo_sub_chk_u64(((__yo_add_chk_u64((__yo_v_size), (__yo_v_effective), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 157, 33))), (1ULL), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 157, 46))) / (__yo_v_effective)))), (__yo_v_effective), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 157, 71));
      size_t __yo_v_rounded = _file____User_temp_152487058809744204100;
      size_t _file____User_temp_167378901560490917150;
      if (((__yo_v_rounded) == (0ULL))) {
        _file____User_temp_167378901560490917150 = __yo_v_effective;
      }
      else {
        _file____User_temp_167378901560490917150 = __yo_v_rounded;
      }
      size_t __yo_v_request = _file____User_temp_167378901560490917150;
      _file____User_temp_2199517101468837820 = __yo_aligned_alloc(__yo_v_effective, __yo_v_request);
    }
    _file____User_temp_38547993830765164720 = _file____User_temp_2199517101468837820;
  }
  return _file____User_temp_38547993830765164720;
}
static inline void* yo_id_10440129770161365561000000(void* __yo_v_ctx, void* __yo_v_ptr, size_t __yo_v_old_size, size_t __yo_v_new_size, size_t __yo_v_align) {
  void* _file____User_temp_166417799373989368650;
  if (((__yo_v_align) <= (16ULL))) {
    _file____User_temp_166417799373989368650 = __yo_realloc(__yo_v_ptr, __yo_v_new_size);
  }
  else {
    void* _file____User_temp_21337774914380942971;
    void* _file____User_temp_70342402742916339861 = yo_id_4503023560423809004000000((size_t)(__yo_v_align), (size_t)(__yo_v_new_size));
    if (_file____User_temp_70342402742916339861 != NULL) {
      void* __yo_v_q = _file____User_temp_70342402742916339861;
      if (__yo_v_ptr != NULL) {
        void* __yo_pat___yo_v_p = __yo_v_ptr;
        void* __yo_v_p = __yo_pat___yo_v_p;
        size_t _file____User_temp_81028435691982194860;
        if (((__yo_v_old_size) < (__yo_v_new_size))) {
          _file____User_temp_81028435691982194860 = __yo_v_old_size;
        }
        else {
          _file____User_temp_81028435691982194860 = __yo_v_new_size;
        }
        size_t __yo_v_n = _file____User_temp_81028435691982194860;
        ((void*)(void const*){ memcpy(__yo_v_q, __yo_v_p, __yo_v_n) });
        __yo_aligned_free(__yo_v_ptr);
      } else {
      }
      void* _file____User_temp_79034116619533236210 = __yo_v_q;
      _file____User_temp_21337774914380942971 = _file____User_temp_79034116619533236210;
    } else {
      _file____User_temp_21337774914380942971 = NULL;
    }
    _file____User_temp_166417799373989368650 = _file____User_temp_21337774914380942971;
  }
  return _file____User_temp_166417799373989368650;
}
static inline void yo_id_15006793356868149678000000(void* __yo_v_ctx, void* __yo_v_ptr, size_t __yo_v_size, size_t __yo_v_align) {
  if (((__yo_v_align) <= (16ULL))) {
    __yo_free(__yo_v_ptr);
  }
  else {
    __yo_aligned_free(__yo_v_ptr);
  }
}
static inline __yo_t_14092231191552492466 fn_yo_id_11857546962376270704000000(uint8_t __yo_v_self) {
  __yo_t_4085961063780343453 _file____User_temp_315398781859598556424 = yo_id_7832759001665523860000000();
  __yo_t_4085961063780343453 __yo_v_f = _file____User_temp_315398781859598556424;
  yo_id_10550042123659769072000000(0, (&(__yo_v_f)));
  __yo_t_14092231191552492466 _file____User_temp_1545245922802079455623 = yo_id_1554526051755438770000000(__yo_v_f);
  return _file____User_temp_1545245922802079455623;
}
static inline __yo_t_4085961063780343453 yo_id_7832759001665523860000000() {
  __yo_t_14092231191552492466 _file____User_temp_179448039617108754040 = yo_id_6647195077593841679000000();
  __yo_t_10537486148561562005 _file____User_temp_7827930457410503760 = yo_id_10640743810404593114000000();
  __yo_t_4085961063780343453 _file____User_temp_32755750222376935680 = (__yo_t_4085961063780343453){ ._out = _file____User_temp_179448039617108754040, ._spec = _file____User_temp_7827930457410503760 };
  return _file____User_temp_32755750222376935680;
}
static inline __yo_t_10537486148561562005 yo_id_10640743810404593114000000() {
  return (__yo_t_10537486148561562005){ .__yo_v_fill = ((__yo_t_6091267229823052527)(32U)), .__yo_v_align = (__yo_t_10809042128325706958){ .tag = __YO_T_10809042128325706958_NONE }, .__yo_v_plus = false, .__yo_v_alt = false, .__yo_v_zero = false, .__yo_v_width = 0ULL, .__yo_v_precision = (__yo_t_2921493147493634546){ .tag = __YO_T_2921493147493634546_NONE }, .__yo_v_kind = ((__yo_t_6091267229823052527)(0U)) };
}
static inline void yo_id_10550042123659769072000000(uint8_t __yo_v_self, __yo_t_4085961063780343453* __yo_v_f) {
  yo_id_6708204306673610983000000(__yo_v_f, (__yo_str){ .ptr = (const uint8_t*)"()", .len = 2 });
}
static inline void yo_id_6708204306673610983000000(__yo_t_4085961063780343453* __yo_v_self, __yo_str __yo_v_s) {
  yo_id_3075223379115078286000000((&((*__yo_v_self)._out)), __yo_v_s);
}
static inline void yo_id_3075223379115078286000000(__yo_t_14092231191552492466* __yo_v_self, __yo_str __yo_v_s) {
  size_t __yo_v_slen = (__yo_v_s.len);
  if (((__yo_v_slen) > (0ULL))) {
    size_t _file____User_temp_150634094488606889031 = yo_id_14309961995998613524000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize((*__yo_v_self));
    yo_id_11835613590974686798000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1_usize_ret_unit(__yo_v_self, (__yo_add_chk_u64((_file____User_temp_150634094488606889031), (__yo_v_slen), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/string/string.yo", 661, 59)));
    yo_id_9251735934721745642000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1___u8__rtparam2_usize_ret_unit(__yo_v_self, ((uint8_t*)__yo_v_s.ptr), __yo_v_slen);
  }
  else {
  }
}
static inline __yo_t_14092231191552492466 yo_id_1554526051755438770000000(__yo_t_4085961063780343453 __yo_v_self) {
  __yo_t_14092231191552492466 _file____User_temp_165450545589661916380;
  {
    __yo_t_14092231191552492466 __yo_v_o = __yo_v_self._out;
    _file____User_temp_165450545589661916380 = __yo_v_o;
    goto __yo_m220343_0_end;
  }
  __yo_m220343_0_end: ;
  return _file____User_temp_165450545589661916380;
}
static inline int64_t closure_yo_id_11595957916349958241000000(void* closure_context, __yo_t_17850616293117848762 __yo_v_m) {
  int64_t _file____User_temp_101956589429912886600;
  switch ((__yo_v_m).tag) {
  case __YO_T_17850616293117848762_WITHDRAW: {
    int64_t __yo_pat___yo_v_amount = __yo_v_m.data.__yo_v_Withdraw.__yo_v_amount;
    int64_t __yo_v_amount = __yo_pat___yo_v_amount;
    int64_t _file____User_temp_84761149255940078801;
    __yo_t_11525270084776537618 __yo_v_cell = ((__yo_t_309526594765573312*)closure_context)->__yo_v_cell;
    int64_t _file____User_temp_2790918279932450811 = yo_id_11414368364768024594000000(__yo_v_cell);
    if (((__yo_v_amount) > (_file____User_temp_2790918279932450811))) {
      int64_t _file____User_temp_174430642727074200831 = yo_id_11414368364768024594000000(__yo_v_cell);
      _file____User_temp_84761149255940078801 = _file____User_temp_174430642727074200831;
    }
    else {
      __yo_t_11525270084776537618 __yo_seq_0 = __yo_v_cell;
      int64_t _file____User_temp_118099575554112816370 = yo_id_11414368364768024594000000(__yo_v_cell);
      int64_t _file____User_temp_81530368565332519870 = (__yo_sub_chk_s64((_file____User_temp_118099575554112816370), (__yo_v_amount), "file:///Users/yiyiwang/Workspace/sicp-yo/src/chapter-03/state.yo", 77, 42));
      yo_id_866004978471109708000000(__yo_seq_0, (int64_t)(_file____User_temp_81530368565332519870));
      int64_t _file____User_temp_85108556203306341250 = yo_id_11414368364768024594000000(__yo_v_cell);
      _file____User_temp_84761149255940078801 = _file____User_temp_85108556203306341250;
    }
    _file____User_temp_101956589429912886600 = _file____User_temp_84761149255940078801;
    break;
    break;
  }
  case __YO_T_17850616293117848762_DEPOSIT: {
    int64_t __yo_pat___yo_v_amount = __yo_v_m.data.__yo_v_Deposit.__yo_v_amount;
    int64_t __yo_v_amount = __yo_pat___yo_v_amount;
    __yo_t_11525270084776537618 __yo_v_cell = ((__yo_t_309526594765573312*)closure_context)->__yo_v_cell;
    __yo_t_11525270084776537618 __yo_seq_1 = __yo_v_cell;
    int64_t _file____User_temp_111839372893524657030 = yo_id_11414368364768024594000000(__yo_v_cell);
    int64_t _file____User_temp_118157419595238156060 = (__yo_add_chk_s64((_file____User_temp_111839372893524657030), (__yo_v_amount), "file:///Users/yiyiwang/Workspace/sicp-yo/src/chapter-03/state.yo", 82, 40));
    yo_id_866004978471109708000000(__yo_seq_1, (int64_t)(_file____User_temp_118157419595238156060));
    int64_t _file____User_temp_8895044895034506730 = yo_id_11414368364768024594000000(__yo_v_cell);
    _file____User_temp_101956589429912886600 = _file____User_temp_8895044895034506730;
    break;
    break;
  }
  case __YO_T_17850616293117848762_BALANCE: {
    __yo_t_11525270084776537618 __yo_v_cell = ((__yo_t_309526594765573312*)closure_context)->__yo_v_cell;
    int64_t _file____User_temp_62941069043838034941 = yo_id_11414368364768024594000000(__yo_v_cell);
    _file____User_temp_101956589429912886600 = _file____User_temp_62941069043838034941;
    break;
    break;
  }
  }
  return _file____User_temp_101956589429912886600;
}
static inline size_t yo_id_8214573905335600973000000__ret_usize_self_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_6253() {
  size_t __yo_seq_0 = sizeof(__yo_t_9315474259015521907);
  return (__yo_sub_chk_u64((__yo_seq_0), (sizeof(__yo_t_8119655411771554444)), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10327, 55));
}
static inline int64_t closure_yo_id_6617565083742340608000000(void* closure_context, __yo_t_17850616293117848762 __yo_v_m) {
  int64_t _file____User_temp_174915712303705092030;
  switch ((__yo_v_m).tag) {
  case __YO_T_17850616293117848762_WITHDRAW: {
    int64_t __yo_pat___yo_v_amount = __yo_v_m.data.__yo_v_Withdraw.__yo_v_amount;
    int64_t __yo_v_amount = __yo_pat___yo_v_amount;
    __yo_t_11525270084776537618 __yo_v_cell = ((__yo_t_13022183722425026888*)closure_context)->__yo_v_cell;
    __yo_t_11525270084776537618 __yo_seq_0 = __yo_v_cell;
    int64_t _file____User_temp_58475717472345276380 = yo_id_11414368364768024594000000(__yo_v_cell);
    int64_t _file____User_temp_51890181581773588270 = (__yo_sub_chk_s64((_file____User_temp_58475717472345276380), (__yo_v_amount), "file:///Users/yiyiwang/Workspace/sicp-yo/src/chapter-03/state.yo", 54, 40));
    yo_id_866004978471109708000000(__yo_seq_0, (int64_t)(_file____User_temp_51890181581773588270));
    int64_t _file____User_temp_148918063842386346600 = yo_id_11414368364768024594000000(__yo_v_cell);
    _file____User_temp_174915712303705092030 = _file____User_temp_148918063842386346600;
    break;
    break;
  }
  case __YO_T_17850616293117848762_DEPOSIT: {
    int64_t __yo_pat___yo_v_amount = __yo_v_m.data.__yo_v_Deposit.__yo_v_amount;
    int64_t __yo_v_amount = __yo_pat___yo_v_amount;
    __yo_t_11525270084776537618 __yo_v_cell = ((__yo_t_13022183722425026888*)closure_context)->__yo_v_cell;
    __yo_t_11525270084776537618 __yo_seq_1 = __yo_v_cell;
    int64_t _file____User_temp_181839779477296064420 = yo_id_11414368364768024594000000(__yo_v_cell);
    int64_t _file____User_temp_175252836211840266230 = (__yo_add_chk_s64((_file____User_temp_181839779477296064420), (__yo_v_amount), "file:///Users/yiyiwang/Workspace/sicp-yo/src/chapter-03/state.yo", 58, 40));
    yo_id_866004978471109708000000(__yo_seq_1, (int64_t)(_file____User_temp_175252836211840266230));
    int64_t _file____User_temp_131241204260730045690 = yo_id_11414368364768024594000000(__yo_v_cell);
    _file____User_temp_174915712303705092030 = _file____User_temp_131241204260730045690;
    break;
    break;
  }
  case __YO_T_17850616293117848762_BALANCE: {
    __yo_t_11525270084776537618 __yo_v_cell = ((__yo_t_13022183722425026888*)closure_context)->__yo_v_cell;
    int64_t _file____User_temp_66902567537446284021 = yo_id_11414368364768024594000000(__yo_v_cell);
    _file____User_temp_174915712303705092030 = _file____User_temp_66902567537446284021;
    break;
    break;
  }
  }
  return _file____User_temp_174915712303705092030;
}
static inline void closure_yo_id_122320227049034976000000(void* closure_context) {
  __yo_t_428665952938070504 __yo_seq_0 = ((__yo_t_5147803409499135521*)closure_context)->__yo_v_cell->_u42_;
  __yo_t_789904415349558032 __capture_closure_yo_id_3919749960750859288000000_1 = (__yo_t_789904415349558032){ .__yo_v_value = ((__yo_t_5147803409499135521*)closure_context)->__yo_v_value };
  __yo_fs_4871276756554777203(__yo_seq_0, __capture_closure_yo_id_3919749960750859288000000_1);
}
static inline int64_t closure_yo_id_12521173948429746662000000(void* closure_context, int64_t __yo_v_amount) {
  __yo_t_11525270084776537618 __yo_v_cell = ((__yo_t_2616391141423248807*)closure_context)->__yo_v_cell;
  int64_t _file____User_temp_173678669318192144980 = yo_id_11414368364768024594000000(__yo_v_cell);
  int64_t _file____User_temp_180188162984571898330 = (__yo_sub_chk_s64((_file____User_temp_173678669318192144980), (__yo_v_amount), "file:///Users/yiyiwang/Workspace/sicp-yo/src/chapter-03/state.yo", 94, 30));
  int64_t __yo_v_next = _file____User_temp_180188162984571898330;
  int64_t _file____User_temp_150670671913053213850;
  if (((__yo_v_next) < (0LL))) {
    yo_id_8825413198641738840000000_str_id_str_rtparam0_comptime_str_ret_unit((__yo_str)((__yo_str){ .ptr = (const uint8_t*)"Insufficient funds", .len = 18 }));
    int64_t _file____User_temp_121011346019809732700 = yo_id_11414368364768024594000000(__yo_v_cell);
    _file____User_temp_150670671913053213850 = _file____User_temp_121011346019809732700;
  }
  else {
    yo_id_866004978471109708000000(__yo_v_cell, (int64_t)(__yo_v_next));
    _file____User_temp_150670671913053213850 = __yo_v_next;
  }
  return _file____User_temp_150670671913053213850;
}
static inline void yo_id_9013369213405514582000000(__yo_t_13849170604114177508* __yo_v_self) {
  __yo_t_428665952938070504 __yo_disp_f0 = __yo_v_self->_u42_; // Destructuring *
yo_id_4683339436075136311000010(&((__yo_disp_f0)._slot));
}
static inline void yo_id_4683339436075136311000000(__yo_t_17099863129932920879* __yo_v_self) {
  __yo_fs_1452185062430074775(__yo_v_self);
}
static inline void __yo_fs_1452185062430074775(__yo_t_17099863129932920879* __yo_v_self) {
  __yo_t_17099863129932920879 __yo_seq_0 = (*__yo_v_self);
  __yo_t_5147803409499135521* _file____User_temp_20752072751092801420 = ((__yo_t_5147803409499135521*)(__yo_seq_0));
  __yo_t_5147803409499135521* __yo_v_cell = _file____User_temp_20752072751092801420;
  __yo_decr_rc(((void*)(__yo_v_cell)));
}
static inline void yo_id_4683339436075136311000002(__yo_t_6782283423368821846* __yo_v_self) {
  __yo_fs_15610406062332899012(__yo_v_self);
}
static inline void __yo_fs_15610406062332899012(__yo_t_6782283423368821846* __yo_v_self) {
  __yo_t_6782283423368821846 __yo_seq_0 = (*__yo_v_self);
  __yo_t_428665952938070504* _file____User_temp_20752072751092801421 = ((__yo_t_428665952938070504*)(__yo_seq_0));
  __yo_t_428665952938070504* __yo_v_cell = _file____User_temp_20752072751092801421;
  __yo_decr_rc(((void*)(__yo_v_cell)));
}
static inline void yo_id_4683339436075136311000004(__yo_t_11525270084776537618* __yo_v_self) {
  yo_id_1445017269440258192000000_rtparam0_gs_yo_id_7172592453496072257000000_gs_yo_id_5825571129262566254000000_i64_ret_unit(__yo_v_self);
}
static inline void yo_id_1445017269440258192000000_rtparam0_gs_yo_id_7172592453496072257000000_gs_yo_id_5825571129262566254000000_i64_ret_unit(__yo_t_11525270084776537618* __yo_v_self) {
  __yo_t_11525270084776537618 __yo_seq_0 = (*__yo_v_self);
  __yo_t_14628988833698074628* _file____User_temp_20752072751092801422 = ((__yo_t_14628988833698074628*)(__yo_seq_0));
  __yo_t_14628988833698074628* __yo_v_cell = _file____User_temp_20752072751092801422;
  __yo_decr_rc(((void*)(__yo_v_cell)));
}
static inline void yo_id_4683339436075136311000006(__yo_t_14055258122462295291* __yo_v_self) {
  yo_id_12996909943646299163000000_rtparam0_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64_ret_unit(__yo_v_self);
}
static inline void yo_id_12996909943646299163000000_rtparam0_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64_ret_unit(__yo_t_14055258122462295291* __yo_v_self) {
  size_t _file____User_temp_104892618289208340980 = yo_id_6159018756001698211000000_rtparam0_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64_ret_usize((*__yo_v_self));
  if (((_file____User_temp_104892618289208340980) == (0ULL))) {
  }
  else {
    __yo_t_17273221453342353905* _file____User_temp_150458150555306458040 = __yo_fs_10950049761625726969((*__yo_v_self));
    __yo_t_17273221453342353905* __yo_v_cell = _file____User_temp_150458150555306458040;
    yo_id_9806706138948343566000000__RefCellSlot_i64__id_gs_yo_id_17454309823820391065000000_i64_rtparam0___gs_yo_id_17454309823820391065000000_i64__ret_unit((__yo_t_17273221453342353905*)(__yo_v_cell));
    bool _file____User_temp_181986965439443760000 = yo_id_17476996369256202417000000_rtparam0_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64_ret_bool((*__yo_v_self));
    __yo_fs_13474272356818476421(__yo_v_cell, _file____User_temp_181986965439443760000);
  }
}
static inline size_t yo_id_6159018756001698211000000_rtparam0_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64_ret_usize(__yo_t_14055258122462295291 __yo_v_self) {
  __yo_t_17273221453342353905* _file____User_temp_76032825681446541030 = __yo_v_self;
  __yo_t_17273221453342353905* __yo_v_c = _file____User_temp_76032825681446541030;
  __yo_t_17273221453342353905** _file____User_temp_27615754134267572640 = (&__yo_v_c);
  return (*((size_t*)(_file____User_temp_27615754134267572640)));
}
static inline __yo_t_17273221453342353905* __yo_fs_10950049761625726969(__yo_t_14055258122462295291 __yo_v_self) {
  __yo_t_17273221453342353905* __yo_v_p = __yo_v_self;
  __yo_t_17273221453342353905** _file____User_temp_130325477356350174600 = (&__yo_v_p);
  size_t _file____User_temp_148753589108426038820 = yo_id_6159018756001698211000000_rtparam0_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64_ret_usize(__yo_v_self);
  size_t* __yo_place_ptr_415660 = &((*((size_t*)(_file____User_temp_130325477356350174600)))); // Evaluate the place once
  size_t _file____User_temp_168100628698713872400; memcpy(&_file____User_temp_168100628698713872400, __yo_place_ptr_415660, sizeof(_file____User_temp_168100628698713872400)); // Save old value by bytes through the place pointer
  (*__yo_place_ptr_415660) = ((_file____User_temp_148753589108426038820) & (-2ULL));
  return __yo_v_p;
}
static inline void yo_id_9806706138948343566000000__RefCellSlot_i64__id_gs_yo_id_17454309823820391065000000_i64_rtparam0___gs_yo_id_17454309823820391065000000_i64__ret_unit(__yo_t_17273221453342353905* __yo_v_p) {
}
static inline void __yo_fs_13474272356818476421(__yo_t_17273221453342353905* __yo_v_cell, bool __yo_v_placed) {
  size_t __yo_v_sz = 16ULL;
  size_t __yo_v_al = 8ULL;
  uint8_t* __yo_v_payload = ((uint8_t*)(__yo_v_cell));
  if (__yo_v_placed) {
    size_t _file____User_temp_10095043198940928740 = yo_id_10473572337989389263000000((size_t)(__yo_v_al));
    size_t __yo_v_span = _file____User_temp_10095043198940928740;
    __yo_t_7130000636917690199 _file____User_temp_75436511852007306930 = (*((__yo_t_7130000636917690199*)((__yo_v_payload - 16ULL))));
    __yo_t_7130000636917690199 __yo_v_owner = _file____User_temp_75436511852007306930;
    void* _file____User_temp_6009124555321789130 = __yo_v_owner.__yo_v_ctx;
    void* _file____User_temp_5913423063221226190 = ((void*)((__yo_v_payload - __yo_v_span)));
    size_t _file____User_temp_159286861879695038720 = (__yo_add_chk_u64((__yo_v_span), (__yo_v_sz), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10394, 88));
    (((void (*)(void*, void*, size_t, size_t))(*__yo_v_owner.__yo_v_vtable).__yo_v_free)((void*)(_file____User_temp_6009124555321789130), (void*)(_file____User_temp_5913423063221226190), (size_t)(_file____User_temp_159286861879695038720), (size_t)(__yo_v_span)));
  }
  else {
    if (((__yo_v_sz) == (0ULL))) {
    }
    else {
      if (((__yo_v_al) > (16ULL))) {
        void* _file____User_temp_126615935347651353080 = ((void*)(__yo_v_payload));
        __yo_aligned_free(_file____User_temp_126615935347651353080);
      }
      else {
        void* _file____User_temp_85601915935285131800 = ((void*)(__yo_v_payload));
        __yo_free(_file____User_temp_85601915935285131800);
      }
    }
  }
}
static inline bool yo_id_17476996369256202417000000_rtparam0_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64_ret_bool(__yo_t_14055258122462295291 __yo_v_self) {
  size_t _file____User_temp_153014756491341156060 = yo_id_6159018756001698211000000_rtparam0_gs_yo_id_8591557103603526906000000_gs_yo_id_17454309823820391065000000_i64_ret_usize(__yo_v_self);
  return ((((_file____User_temp_153014756491341156060) & (1ULL))) != (0ULL));
}
static inline void yo_id_4683339436075136311000008(__yo_t_3481900617378444705* __yo_v_self) {
  yo_id_2189548397636841796000000((__yo_t_3481900617378444705*)(__yo_v_self));
}
static inline void yo_id_2189548397636841796000000(__yo_t_3481900617378444705* __yo_v_self) {
  intptr_t _file____User_temp_20196439806121426820; memcpy(&_file____User_temp_20196439806121426820, &((*(*__yo_v_self)._mark)), sizeof(_file____User_temp_20196439806121426820)); // Save old value by bytes
  (*(*__yo_v_self)._mark) = (__yo_sub_chk_s64(((*(*__yo_v_self)._mark)), ((*__yo_v_self)._taken), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/sync/refcell.yo", 95, 51));
}
static inline void yo_id_4683339436075136311000010(__yo_t_6627337755547770077* __yo_v_self) {
  __yo_fs_360620962814505170(__yo_v_self);
}
static inline void __yo_fs_360620962814505170(__yo_t_6627337755547770077* __yo_v_self) {
  size_t _file____User_temp_104892618289208340981 = __yo_fs_4060763563936979213((*__yo_v_self));
  if (((_file____User_temp_104892618289208340981) == (0ULL))) {
  }
  else {
    __yo_t_4533223314889488179* _file____User_temp_150458150555306458041 = __yo_fs_11949596658798518045((*__yo_v_self));
    __yo_t_4533223314889488179* __yo_v_cell = _file____User_temp_150458150555306458041;
    __yo_fs_9538897560737666573((__yo_t_4533223314889488179*)(__yo_v_cell));
    bool _file____User_temp_181986965439443760001 = __yo_fs_10560999736192284731((*__yo_v_self));
    __yo_fs_3940474350558758967(__yo_v_cell, _file____User_temp_181986965439443760001);
  }
}
static inline size_t __yo_fs_4060763563936979213(__yo_t_6627337755547770077 __yo_v_self) {
  __yo_t_4533223314889488179* _file____User_temp_76032825681446541031 = __yo_v_self;
  __yo_t_4533223314889488179* __yo_v_c = _file____User_temp_76032825681446541031;
  __yo_t_4533223314889488179** _file____User_temp_27615754134267572641 = (&__yo_v_c);
  return (*((size_t*)(_file____User_temp_27615754134267572641)));
}
static inline __yo_t_4533223314889488179* __yo_fs_11949596658798518045(__yo_t_6627337755547770077 __yo_v_self) {
  __yo_t_4533223314889488179* __yo_v_p = __yo_v_self;
  __yo_t_4533223314889488179** _file____User_temp_130325477356350174601 = (&__yo_v_p);
  size_t _file____User_temp_148753589108426038821 = __yo_fs_4060763563936979213(__yo_v_self);
  size_t* __yo_place_ptr_416138 = &((*((size_t*)(_file____User_temp_130325477356350174601)))); // Evaluate the place once
  size_t _file____User_temp_168100628698713872401; memcpy(&_file____User_temp_168100628698713872401, __yo_place_ptr_416138, sizeof(_file____User_temp_168100628698713872401)); // Save old value by bytes through the place pointer
  (*__yo_place_ptr_416138) = ((_file____User_temp_148753589108426038821) & (-2ULL));
  return __yo_v_p;
}
static inline void __yo_fs_9538897560737666573(__yo_t_4533223314889488179* __yo_v_p) {
}
static inline void __yo_fs_3940474350558758967(__yo_t_4533223314889488179* __yo_v_cell, bool __yo_v_placed) {
  size_t __yo_v_sz = 24ULL;
  size_t __yo_v_al = 8ULL;
  uint8_t* __yo_v_payload = ((uint8_t*)(__yo_v_cell));
  if (__yo_v_placed) {
    size_t _file____User_temp_10095043198940928741 = yo_id_10473572337989389263000000((size_t)(__yo_v_al));
    size_t __yo_v_span = _file____User_temp_10095043198940928741;
    __yo_t_7130000636917690199 _file____User_temp_75436511852007306931 = (*((__yo_t_7130000636917690199*)((__yo_v_payload - 16ULL))));
    __yo_t_7130000636917690199 __yo_v_owner = _file____User_temp_75436511852007306931;
    void* _file____User_temp_6009124555321789131 = __yo_v_owner.__yo_v_ctx;
    void* _file____User_temp_5913423063221226191 = ((void*)((__yo_v_payload - __yo_v_span)));
    size_t _file____User_temp_159286861879695038721 = (__yo_add_chk_u64((__yo_v_span), (__yo_v_sz), "/Users/yiyiwang/.local/lib/yo/v0.2.87/std/prelude.yo", 10394, 88));
    (((void (*)(void*, void*, size_t, size_t))(*__yo_v_owner.__yo_v_vtable).__yo_v_free)((void*)(_file____User_temp_6009124555321789131), (void*)(_file____User_temp_5913423063221226191), (size_t)(_file____User_temp_159286861879695038721), (size_t)(__yo_v_span)));
  }
  else {
    if (((__yo_v_sz) == (0ULL))) {
    }
    else {
      if (((__yo_v_al) > (16ULL))) {
        void* _file____User_temp_126615935347651353081 = ((void*)(__yo_v_payload));
        __yo_aligned_free(_file____User_temp_126615935347651353081);
      }
      else {
        void* _file____User_temp_85601915935285131801 = ((void*)(__yo_v_payload));
        __yo_free(_file____User_temp_85601915935285131801);
      }
    }
  }
}
static inline bool __yo_fs_10560999736192284731(__yo_t_6627337755547770077 __yo_v_self) {
  size_t _file____User_temp_153014756491341156061 = __yo_fs_4060763563936979213(__yo_v_self);
  return ((((_file____User_temp_153014756491341156061) & (1ULL))) != (0ULL));
}
static inline void yo_id_9013369213405514582000002(__yo_t_12967118972364768789* __yo_v_self) {
  __yo_t_5147803409499135521 __yo_disp_f0 = __yo_v_self->_u42_; // Destructuring *
yo_id_4683339436075136311000002(&((__yo_disp_f0).__yo_v_cell));
}
static inline void yo_id_4683339436075136311000012(__yo_t_13116959552353239573* __yo_v_self) {
  yo_id_6727980967626197767000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_unit(__yo_v_self);
}
static inline void yo_id_6727980967626197767000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_unit(__yo_t_13116959552353239573* __yo_v_self) {
  uint8_t* _file____User_temp_90955848657669949300 = (*__yo_v_self)._ptr;
  if (_file____User_temp_90955848657669949300 != NULL) {
    uint8_t* _ptr = _file____User_temp_90955848657669949300;
    yo_id_16490605730378189459000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_unit(__yo_v_self);
    size_t _file____User_temp_60864223328677094620; memcpy(&_file____User_temp_60864223328677094620, &((*__yo_v_self)._length), sizeof(_file____User_temp_60864223328677094620)); // Save old value by bytes
    (*__yo_v_self)._length = 0ULL;
    yo_id_3306195533149193139000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1___u8__ret_unit((*__yo_v_self), _ptr);
    uint8_t* _file____User_temp_78145535360796151270; memcpy(&_file____User_temp_78145535360796151270, &((*__yo_v_self)._ptr), sizeof(_file____User_temp_78145535360796151270)); // Save old value by bytes
    (*__yo_v_self)._ptr = NULL;
  } else {
  }
}
static inline void yo_id_16490605730378189459000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_unit(__yo_t_13116959552353239573* __yo_v_self) {
}
static inline void yo_id_3306195533149193139000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_rtparam1___u8__ret_unit(__yo_t_13116959552353239573 __yo_v_self, uint8_t* __yo_v_p) {
  bool _file____User_temp_43318445641886860071 = yo_id_13656648252763140550000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_bool(__yo_v_self);
  if (_file____User_temp_43318445641886860071) {
    void* _file____User_temp_31523742516665529650 = ((void*)(__yo_v_p));
    size_t _file____User_temp_267826513705642410 = yo_id_17528026761024568453000000_rtparam0_gs_yo_id_13047194846768050933000000_u8_ret_usize(__yo_v_self);
    yo_id_15468407989997992558000000(_file____User_temp_31523742516665529650, _file____User_temp_267826513705642410, 1ULL);
  }
  else {
    void* _file____User_temp_73170055553733495950 = ((void*)(__yo_v_p));
    __yo_free(_file____User_temp_73170055553733495950);
  }
}
static inline void yo_id_15468407989997992558000000(void* __yo_v_ptr, size_t __yo_v_size, size_t __yo_v_align) {
  if (__yo_v_ptr != NULL) {
    void* __yo_pat___yo_v_p = __yo_v_ptr;
    void* __yo_v_p = __yo_pat___yo_v_p;
    __yo_t_12859176404312516099* _file____User_temp_17191645495198766560 = yo_id_15089353719853882373000000((void*)(__yo_v_p));
    __yo_t_12859176404312516099 _file____User_temp_23673145595529944600 = (*_file____User_temp_17191645495198766560);
    __yo_t_12859176404312516099 __yo_v_owner = _file____User_temp_23673145595529944600;
    size_t _file____User_temp_91728760989174734180 = yo_id_7750638085373670505000000((size_t)(__yo_v_align));
    size_t __yo_v_span = _file____User_temp_91728760989174734180;
    void* _file____User_temp_34605372671297679020 = __yo_v_owner.__yo_v_ctx;
    void* _file____User_temp_65889458162166655330 = yo_id_11880072960447340710000000((void*)(__yo_v_p), (size_t)(__yo_v_align));
    void* _file____User_temp_34701162124328498840 = _file____User_temp_65889458162166655330;
    size_t _file____User_temp_59600856381850970130 = (__yo_add_chk_u64((__yo_v_size), (__yo_v_span), "file:///Users/yiyiwang/.local/lib/yo/v0.2.87/std/allocator.yo", 372, 71));
    (((void (*)(void*, void*, size_t, size_t))(*__yo_v_owner.__yo_v_vtable).__yo_v_free)((void*)(_file____User_temp_34605372671297679020), (void*)(_file____User_temp_34701162124328498840), (size_t)(_file____User_temp_59600856381850970130), (size_t)(__yo_v_span)));
  } else {
  }
}
static inline void yo_id_9013369213405514582000004(__yo_t_6348912140544136584* __yo_v_self) {
  __yo_t_14628988833698074628 __yo_disp_f0 = __yo_v_self->_u42_; // Destructuring *
yo_id_4683339436075136311000006(&((__yo_disp_f0)._slot));
}
static inline void yo_id_4683339436075136311000014(__yo_t_17427881145356278919* __yo_v_self) {
  yo_id_1445017269440258192000000_rtparam0_gs_yo_id_7172592453496072257000000_dyn_Fn______unit_ret_unit(__yo_v_self);
}
static inline void yo_id_1445017269440258192000000_rtparam0_gs_yo_id_7172592453496072257000000_dyn_Fn______unit_ret_unit(__yo_t_17427881145356278919* __yo_v_self) {
  __yo_t_17427881145356278919 __yo_seq_0 = (*__yo_v_self);
  __yo_t_8212593872214777973 _file____User_temp_20752072751092801423 = ((__yo_t_8212593872214777973)(__yo_seq_0));
  __yo_t_8212593872214777973 __yo_v_cell = _file____User_temp_20752072751092801423;
  __yo_decr_rc(((void*)(__yo_v_cell).data));
}

// === Dyn Box Functions ===
// Constructor and dispose functions for dyn boxes

static __yo_dyn_box___yo_t_5147803409499135521* __yo_new___yo_dyn_box___yo_t_5147803409499135521(__yo_t_5147803409499135521 value) {
  __yo_dyn_box___yo_t_5147803409499135521* box = (__yo_dyn_box___yo_t_5147803409499135521*)__yo_rc_alloc(sizeof(__yo_dyn_box___yo_t_5147803409499135521));
  box->header.ref_count = 1u;
  box->header.borrow_count = 0;
  box->header.type_id = 4;
  box->value = value;
  return box;
}

static void __yo_dispose___yo_dyn_box___yo_t_5147803409499135521(void* ptr) {
  __yo_dyn_box___yo_t_5147803409499135521* box = (__yo_dyn_box___yo_t_5147803409499135521*)ptr;
yo_id_4683339436075136311000002(&((box->value).__yo_v_cell));
}

static void __yo_dip___yo_t_5147803409499135521___yo_t_8212593872214777973(void* self_ptr) {
  __yo_t_12967118972364768789* box = (__yo_t_12967118972364768789*)self_ptr;
  __yo_t_5147803409499135521* pp = (__yo_t_5147803409499135521*)&box->_u42_;
yo_id_4683339436075136311000002(&(((*pp)).__yo_v_cell));
}

static void* __yo_pof___yo_t_5147803409499135521___yo_t_8212593872214777973(void* self_ptr) {
  __yo_t_12967118972364768789* box = (__yo_t_12967118972364768789*)self_ptr;
  __yo_t_5147803409499135521* pp = (__yo_t_5147803409499135521*)&box->_u42_;
  return (void*)pp;
}

void __yo_drop___yo_t_8212593872214777973(__yo_t_8212593872214777973 dyn) {
  __yo_dyn_release(dyn.data, dyn.vtable);
}


// Module-level mutable variable initialization (runs first).
static void __yo_main_module_init(void) {
  __yo_t_9674453936269307985 _file____User_temp_139843400272066316510 = (__yo_t_9674453936269307985){ .__yo_v_alloc = yo_id_1798673954568678368000000, .__yo_v_realloc = yo_id_10440129770161365561000000, .__yo_v_free = yo_id_15006793356868149678000000 };
  _GLOBAL_VTABLE_m5229338099518208503 = _file____User_temp_139843400272066316510;
}

// Program body runs on a large-stack worker thread (see generateMainWrapper).
static void* __yo_main_thread_entry(void* __yo_unused_arg) {
  (void)__yo_unused_arg;
  __yo_main_module_init();
  // Call sync main
  __yo_user_main(__yo_io_native());
  if (__yo_async_thread_exit_hook) __yo_async_thread_exit_hook();
  return NULL;
}

// Main wrapper - runs program body on a worker thread (default 1 GiB stack,
// overridable via the YO_MAIN_STACK_MB env var)
int main(int argc, char** argv) {
  __yo_async_stats_init();
  __yo_argc = (int32_t)argc;
  __yo_argv = (uint8_t**)argv;
  __yo_args = (Slice_uint8_t_u42_){ .data = (uint8_t**)argv, .length = (size_t)argc };
  pthread_attr_t __yo_main_attr;
  pthread_t __yo_main_tid;
  size_t __yo_main_stack = (size_t)1024 * 1024 * 1024; // 1 GiB
  {
    const char* __yo_stack_mb = getenv("YO_MAIN_STACK_MB");
    if (__yo_stack_mb != NULL) {
      long __yo_mb = atol(__yo_stack_mb);
      if (__yo_mb > 0) __yo_main_stack = (size_t)__yo_mb * 1024 * 1024;
    }
  }
  if (pthread_attr_init(&__yo_main_attr) == 0
      && pthread_attr_setstacksize(&__yo_main_attr, __yo_main_stack) == 0
      && pthread_create(&__yo_main_tid, &__yo_main_attr, __yo_main_thread_entry, NULL) == 0) {
    pthread_attr_destroy(&__yo_main_attr);
    pthread_join(__yo_main_tid, NULL);
  } else {
    __yo_main_thread_entry(NULL);
  }
  return 0;
}
// Type-tag dispatch for dispose — replaces function pointers
// WASM: br_table (~2 cycles) vs call_indirect (~20+ cycles)
// Returns 1 when it kept the object's memory (a pooled state machine,
// __yo_sm_give), and the caller must not free it.
static int __yo_dispose_dispatch(void* ptr) {
  __yo_ref_header_t* header = (__yo_ref_header_t*)ptr;
  switch (header->type_id) {
    case 3: yo_id_9013369213405514582000004(ptr); return 0;
    case 4: __yo_dispose___yo_dyn_box___yo_t_5147803409499135521(ptr); return 0;
    case 2: yo_id_9013369213405514582000002(ptr); return 0;
    case 1: yo_id_9013369213405514582000000(ptr); return 0;
    default: return 0;
  }
}
static inline void* __yo_sm_take(size_t pool, size_t size) { (void)pool; return __yo_rc_alloc(size); }
static inline int __yo_sm_give(size_t pool, void* p) { (void)pool; (void)p; return 0; }
static inline void __yo_sm_pools_drain(void) { }
