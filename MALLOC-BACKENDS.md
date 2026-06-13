# Pluggable Malloc Backends for glibc

## Overview

This patch adds a build-time `--with-malloc=IMPL` configure switch to glibc
that selects the malloc implementation compiled into `libc.so`. It is modelled
after musl's build-time choice between its legacy `malloc` and `mallocng`.

Currently supported values:

| Value       | Description                              |
|-------------|------------------------------------------|
| `glibc`     | (default) Traditional ptmalloc2-based allocator |
| `mimalloc`  | Microsoft's mimalloc, compiled into libc |
| `jemalloc`  | Facebook/Meta's jemalloc, linked as static library |
| `snmalloc`  | Microsoft Research's snmalloc, linked as static library |
| `rpmalloc`  | Rampant Pixels' rpmalloc, compiled into libc |
| `mallocng`  | musl libc's mallocng allocator, self-contained in shim |

## How to Use

### Building with the default allocator (no change)

```sh
mkdir build && cd build
../configure --prefix=/opt/glibc
make -j$(nproc)
```

### Building with mimalloc

```sh
mkdir build-mi && cd build-mi
../configure --prefix=/opt/glibc-mi --with-malloc=mimalloc --disable-werror
make -j$(nproc)
```

The `--with-malloc=mimalloc` flag causes the build system to compile
`malloc/malloc-mimalloc.c` instead of `malloc/malloc.c`. That shim file
`#include`s mimalloc's single-compilation-unit source (`static.c`) and
provides all of the `__libc_*` entry points that the rest of glibc expects.

**Prerequisite**: The mimalloc source tree must exist at the path configured
in `malloc/Makefile` (variable `mimalloc-srcdir`; default
`/testbed/mimalloc`). Adjust this path as needed for your environment.

### Building with jemalloc

```sh
# First, build jemalloc as a static PIC library:
cd /path/to/jemalloc
autoconf
./configure --with-jemalloc-prefix=je_ --disable-shared --enable-static \
            --disable-cxx --with-lg-page=12 --disable-initial-exec-tls --without-export
make -j$(nproc) build_lib_static

# Then build glibc:
mkdir build-je && cd build-je
../configure --prefix=/opt/glibc-je --with-malloc=jemalloc --disable-werror
make -j$(nproc)
```

**Prerequisites**: jemalloc source tree at the path configured in `malloc/Makefile`
(`jemalloc-srcdir`; default `/testbed/jemalloc`). The pre-built
`libjemalloc_pic.a` must exist at `$jemalloc-srcdir/lib/libjemalloc_pic.a`.
jemalloc is linked into `libc.so` via `--whole-archive` (configured in `Makerules`).

### Building with snmalloc

```sh
mkdir build-sn && cd build-sn
../configure --prefix=/opt/glibc-sn --with-malloc=snmalloc --disable-werror
make -j$(nproc)
```

snmalloc is compiled directly into `libc.so` from the in-tree source copy
at `malloc/snmalloc/`.  **No external build step, no CMake dependency, and
no `libstdc++` runtime dependency** are required.  snmalloc's own vendored
STL replacements (`SNMALLOC_USE_SELF_VENDORED_STL`) and direct use of
glibc's `__cxa_thread_atexit_impl` eliminate the need for a C++ standard
library at runtime.

The C++ core (`malloc/malloc-snmalloc-impl.cc`) is compiled with
`-fno-exceptions -fno-rtti -nostdlib` semantics and linked into `libc.so`
alongside the C shim (`malloc/malloc-snmalloc.c`).

### Building with rpmalloc

```sh
mkdir build-rp && cd build-rp
../configure --prefix=/opt/glibc-rp --with-malloc=rpmalloc --disable-werror
make -j$(nproc)
```

**Prerequisites**: rpmalloc source tree at the path configured in `malloc/Makefile`
(`rpmalloc-srcdir`; default `/testbed/rpmalloc`). A modified `rpmalloc_core.c`
(stripping the system malloc override at line 2677) must exist. rpmalloc is
compiled directly into the shim file via `#include`.

### Building with mallocng

```sh
mkdir build-ng && cd build-ng
../configure --prefix=/opt/glibc-ng --with-malloc=mallocng --disable-werror
make -j$(nproc)
```

mallocng is fully self-contained in `malloc/malloc-mallocng.c` — it has no
external source tree dependency. The allocator code from musl 1.2.6 is
inlined in the shim file.

---

## Benchmark Results

See [MALLOC-BENCHMARK-REPORT.md](MALLOC-BENCHMARK-REPORT.md) for a comprehensive
benchmark comparison of all backends with recommendations for different use cases.

### Original mimalloc vs glibc benchmarks (for reference)

All benchmarks were run on the same machine, same kernel, same compiler
(`gcc 13`), with both glibc variants built with identical flags (`-O2`,
`--disable-werror`).

### bench-malloc-simple

This benchmark measures the cost of a malloc+free cycle for varying
allocation sizes and allocation-batch counts. Times are in hardware
performance-counter ticks per malloc+free pair (lower is better).

| Scenario              | Size  |   glibc |  mimalloc |  Speedup |
|-----------------------|------:|--------:|----------:|---------:|
| ST, 25 allocs         |    16 |    48.6 |      21.9 |   2.22x  |
| ST, 25 allocs         |    64 |    48.9 |      23.7 |   2.06x  |
| ST, 25 allocs         |   256 |    48.1 |      27.2 |   1.76x  |
| ST, 25 allocs         |  1024 |    57.3 |      25.3 |   2.27x  |
| ST, 25 allocs         |  4096 |    94.3 |     101.1 |   0.93x  |
| ST, 400 allocs        |    16 |    83.6 |      19.7 |   4.25x  |
| ST, 400 allocs        |    64 |    84.5 |      22.2 |   3.80x  |
| ST, 400 allocs        |   256 |    84.6 |      31.6 |   2.68x  |
| ST, 400 allocs        |  1024 |  2526.2 |      59.2 |  42.66x  |
| ST, 400 allocs        |  4096 | 14024.4 |     142.7 |  98.30x  |
| ST, 1600 allocs       |    16 |    84.3 |      20.1 |   4.19x  |
| ST, 1600 allocs       |   256 |  1046.8 |      34.6 |  30.26x  |
| ST, 1600 allocs       |  4096 | 13848.8 |     164.6 |  84.15x  |
| MT, 25 allocs         |    16 |    64.1 |      22.1 |   2.90x  |
| MT, 1600 allocs       |    16 |   144.3 |      19.8 |   7.29x  |
| MT, 1600 allocs       |  1024 |  3474.6 |      63.1 |  55.05x  |
| Thread arena, 25      |    16 |    64.4 |      23.4 |   2.75x  |
| Thread arena, 1600    |  4096 |  6270.9 |     168.2 |  37.29x  |

**Key observations:**

- For small allocations (16–256 bytes, ≤25 in flight), mimalloc is **2–3×
  faster** than ptmalloc2.
- For larger working sets (400–1600 concurrent allocations) and larger
  sizes (≥256 bytes), ptmalloc2's performance degrades dramatically while
  mimalloc stays near-constant. This is because glibc's allocator falls
  back to `mmap`/`munmap` system calls for large allocations whereas
  mimalloc manages its own arena pool and recycles segments. Speedups of
  **30–98×** are observed in these scenarios.
- The one case where glibc is marginally faster (0.93×) is 25 concurrent
  page-sized (4096-byte) allocations in single-threaded mode — a narrow
  sweet spot for ptmalloc2's mmap-based fast path.

### bench-malloc-thread

This benchmark runs a mixed random-size workload (4–32768 bytes) across
varying thread counts. `time_per_iteration` is in ticks (lower is better).

| Threads | glibc ticks/iter | mimalloc ticks/iter | Speedup | glibc RSS (KB) | mimalloc RSS (KB) |
|--------:|-----------------:|--------------------:|--------:|---------------:|------------------:|
|       1 |             36.2 |                25.1 |  1.44x  |          2,236 |             6,560 |
|       4 |             40.2 |                28.4 |  1.42x  |         10,740 |            30,264 |
|       8 |             41.2 |                30.4 |  1.36x  |         18,916 |            54,236 |
|      16 |             46.2 |                33.6 |  1.38x  |         29,496 |           103,204 |

**Key observations:**

- mimalloc is consistently **1.36–1.44× faster** than ptmalloc2 under a
  realistic mixed-size threaded workload.
- The speedup is fairly constant across thread counts, showing both
  allocators scale linearly.
- mimalloc uses approximately **3× more RSS**. This is mimalloc's well-known
  space-for-speed trade-off: it pre-commits larger arena segments and
  does not aggressively return pages to the OS.

### Summary

| Metric                            | Winner    | Notes                          |
|-----------------------------------|-----------|--------------------------------|
| Small-alloc throughput            | mimalloc  | 2–4× faster                   |
| Large-working-set throughput      | mimalloc  | 30–98× faster                 |
| Multi-threaded throughput         | mimalloc  | ~1.4× faster                  |
| Memory footprint (RSS)           | glibc     | ~3× lower RSS                 |
| Page-sized alloc, low concurrency | glibc     | Marginally faster (~1.07×)     |

---

## How to Plug in Another Malloc Implementation

To add a new backend, follow these steps. You can use any of the existing
shim files as a template: `malloc-mimalloc.c` (source-included),
`malloc-jemalloc.c` (pre-built static lib), or `malloc-mallocng.c`
(self-contained).

### 1. Register the name in `configure.ac`

In `configure.ac`, add your implementation name to the `case` statement:

```
case "$malloc_impl" in
  glibc)     ;;
  mimalloc)  ;;
  mymalloc)  ;;                    # <-- add here
  *)
    AC_MSG_ERROR([--with-malloc only accepts glibc, mimalloc, or mymalloc])
    ;;
esac
```

Regenerate `configure` (requires autoconf 2.72) or hand-edit the
equivalent block in the `configure` script.

### 2. Create the shim source file

Create `malloc/malloc-YOURNAME.c`. This file must:

1. **Include your allocator's sources** (either `#include` a
   single-compilation-unit file, or compile separately and link).

2. **Define these functions** (the glibc-internal malloc API):

   | Function | Signature |
   |----------|-----------|
   | `__libc_malloc` | `void *__libc_malloc(size_t)` |
   | `__libc_free` | `void __libc_free(void *)` |
   | `__libc_realloc` | `void *__libc_realloc(void *, size_t)` |
   | `__libc_calloc` | `void *__libc_calloc(size_t, size_t)` |
   | `__libc_memalign` | `void *__libc_memalign(size_t, size_t)` |
   | `__libc_valloc` | `void *__libc_valloc(size_t)` |
   | `__libc_pvalloc` | `void *__libc_pvalloc(size_t)` |
   | `__posix_memalign` | `int __posix_memalign(void **, size_t, size_t)` |
   | `aligned_alloc` | `void *aligned_alloc(size_t, size_t)` (weak) |
   | `free_sized` | `void free_sized(void *, size_t)` (weak) |
   | `free_aligned_sized` | `void free_aligned_sized(void *, size_t, size_t)` (weak) |
   | `__malloc_usable_size` | `size_t __malloc_usable_size(void *)` |
   | `__libc_mallopt` | `int __libc_mallopt(int, int)` (can return 1) |
   | `__libc_mallinfo` | `struct mallinfo __libc_mallinfo(void)` (can return zeros) |
   | `__libc_mallinfo2` | `struct mallinfo2 __libc_mallinfo2(void)` (can return zeros) |
   | `__malloc_info` | `int __malloc_info(int, FILE *)` (stub OK) |
   | `__malloc_stats` | `void __malloc_stats(void)` (stub OK) |
   | `__malloc_trim` | `int __malloc_trim(size_t)` (stub OK) |

3. **Define these internal hooks** (called by pthreads / fork):

   | Function | Purpose |
   |----------|---------|
   | `__malloc_fork_lock_parent` | Called before `fork()` |
   | `__malloc_fork_unlock_parent` | Called after `fork()` in parent |
   | `__malloc_fork_unlock_child` | Called after `fork()` in child |
   | `__malloc_arena_thread_freeres` | Called on thread exit |
   | `__malloc_check_init` | Debug-mode init (can be empty) |
   | `__ptmalloc_init` | Early init (can be empty if self-initializing) |

4. **Provide hidden-symbol declarations and definitions** using
   `libc_hidden_proto` / `libc_hidden_def` for functions that the rest of
   glibc calls internally (see `malloc-mimalloc.c` for the exact set).

5. **Provide the public-symbol aliases** at the bottom:

   ```c
   #if IS_IN (libc)
   strong_alias (__libc_malloc, malloc)
   strong_alias (__libc_realloc, realloc)
   strong_alias (__libc_free, free)
   weak_alias (__libc_calloc, calloc)
   weak_alias (__libc_memalign, memalign)
   weak_alias (__posix_memalign, posix_memalign)
   weak_alias (__libc_valloc, valloc)
   weak_alias (__libc_pvalloc, pvalloc)
   weak_alias (__malloc_usable_size, malloc_usable_size)
   /* ... plus mallinfo, mallopt, malloc_stats, malloc_trim, malloc_info */
   #endif
   ```

6. **Provide compat symbols**:

   ```c
   #if SHLIB_COMPAT (libc, GLIBC_2_0, GLIBC_2_26)
   compat_symbol (libc, __libc_free, cfree, GLIBC_2_0);
   #endif
   #if SHLIB_COMPAT (libc, GLIBC_2_0, GLIBC_2_34)
   compat_symbol (libc, __glibc_morecore, __default_morecore, GLIBC_2_0);
   #endif
   ```

7. **Provide the deprecated hook variables** (can be NULL):

   ```c
   void *__malloc_initialize_hook = NULL;
   void *__free_hook = NULL;
   void *__malloc_hook = NULL;
   void *__realloc_hook = NULL;
   void *__memalign_hook = NULL;
   void *__after_morecore_hook = NULL;
   void *__morecore = NULL;
   ```

Use `malloc/malloc-mimalloc.c` as a complete reference implementation.

### 3. Wire it into the Makefile

In `malloc/Makefile`, add a clause to the `malloc-routines` selection:

```makefile
ifeq ($(malloc-impl),mymalloc)
malloc-routines = malloc-mymalloc
else ifeq ($(malloc-impl),mimalloc)
malloc-routines = malloc-mimalloc
else
malloc-routines = malloc
endif
```

Add `CPPFLAGS-malloc-mymalloc.c` entries with include paths and any
defines your allocator needs.

### 4. Build and test

```sh
mkdir build && cd build
../configure --with-malloc=mymalloc --disable-werror
make -j$(nproc)

# Smoke test
./elf/ld.so --library-path .:math:elf /path/to/test_program

# Run malloc benchmarks
make subdirs=benchtests bench-build BENCHSET="malloc-simple malloc-thread"
```

---

## Architecture

```
configure --with-malloc=IMPL
        │
        ▼
  config.make: malloc-impl = IMPL
        │
        ▼
  malloc/Makefile                     Makerules / Makeconfig
    ┌────────────────────────┐      ┌──────────────────────────┐
    │ Select malloc-routines │      │ For pre-built backends:  │
    │ based on malloc-impl   │      │ LDLIBS-c.so += ...       │
    │                        │      │ malloc-static-libs = ... │
    │ Set CPPFLAGS per impl  │      └──────────────────────────┘
    └────────────────────────┘
        │
        ▼
  malloc-mimalloc.c     Source-included (mimalloc, rpmalloc, mallocng)
  malloc-jemalloc.c     Thin shim → pre-built static lib
  malloc-snmalloc.c     C shim → malloc-snmalloc-impl.cc (C++, in-tree)
  malloc-rpmalloc.c     Source-included (#include rpmalloc_core.c)
  malloc-mallocng.c     Self-contained (musl mallocng inlined)
  malloc.c              Stock ptmalloc2 (default)
        │
        ▼
      libc.so.6 / libc.a
```

The key design principle is that **only the core allocator object changes**.
All other malloc-subdirectory files (`mcheck.c`, `mtrace.c`, `obstack.c`,
`reallocarray.c`, etc.) are shared between backends and call through the
public `malloc`/`free`/`realloc` symbols, which resolve to whichever
backend was selected.

---

## Limitations and Future Work

- **mallinfo / mallinfo2**: Non-glibc shims return zeroed structs.
  A more complete integration could map each allocator's statistics to
  these fields (jemalloc has `je_malloc_stats_print`, mimalloc has
  `mi_stats_print`).
- **malloc_info**: The XML output is minimal for non-glibc backends.
  Could be extended to emit allocator-specific data.
- **MALLOC_CHECK_ / libc_malloc_debug.so**: The debug malloc library
  (`libc_malloc_debug.so`) is always built from the original `malloc.c`
  code. It is designed for LD_PRELOAD use and is independent of the
  selected backend.
- **Tunables**: glibc's `GLIBC_TUNABLES` malloc knobs (e.g.,
  `glibc.malloc.tcache_count`) are specific to ptmalloc2 and have no
  effect when alternative backends are selected. Each allocator has its
  own environment variable controls (`MIMALLOC_*`, `JE_MALLOC_CONF`, etc.).
- **Source paths**: Currently hardcoded in `malloc/Makefile` and `Makerules`.
  Could be made configure options (e.g., `--with-jemalloc-src=PATH`).
- **snmalloc C++ compilation**: snmalloc is compiled as C++17 with
  `-fno-exceptions -fno-rtti` and uses self-vendored STL replacements,
  so it has no runtime dependency on `libstdc++`.  The C++ compiler
  (`g++` or `clang++`) is required at build time.  The in-tree source
  copy at `malloc/snmalloc/` should be updated from upstream when
  upgrading to a new snmalloc release.
- **mallocng thread scaling**: mallocng uses a single global lock, making
  it unsuitable for heavily multi-threaded workloads. It is best suited
  for embedded or single-threaded environments.
- **Static linking**: Pre-built backends (jemalloc, snmalloc) are included
  in static builds via `malloc-static-libs` in `Makeconfig`. The weak
  stubs in `elf/static-stubs.c` allow libgcc_eh to be linked when needed
  (required by snmalloc's C++ runtime).
