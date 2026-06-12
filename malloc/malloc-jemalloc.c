/* Shim to use jemalloc as the malloc implementation inside glibc.
   Copyright (C) 2026 Free Software Foundation, Inc.
   This file is part of the GNU C Library.

   The GNU C Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public License as
   published by the Free Software Foundation; either version 2.1 of the
   License, or (at your option) any later version.

   The GNU C Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Lesser General Public
   License along with the GNU C Library; see the file COPYING.LIB.  If
   not, see <https://www.gnu.org/licenses/>.  */

/* This file provides the __libc_* malloc entry points expected by the
   rest of glibc, implemented on top of jemalloc.  It is compiled
   instead of malloc.c when --with-malloc=jemalloc is used.

   jemalloc is pre-built as a static PIC library (libjemalloc_pic.a)
   with the je_ prefix.  We link that archive into libc.so and forward
   all calls through the je_* API.  */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <libc-symbols.h>
#include <shlib-compat.h>
#include <malloc-internal.h>

/* Provide atexit symbol that jemalloc needs.  In glibc, atexit is
   implemented via __cxa_atexit in stdlib/atexit.c, but the shared
   libjemalloc_pic.a references it before that object is pulled in.
   In the static libc.a, atexit.o is already present, so we must
   not duplicate it.  */
#if IS_IN (libc) && defined SHARED
extern int __cxa_atexit (void (*func) (void *), void *arg, void *dso_handle);
extern void *__dso_handle __attribute__ ((weak));

int atexit (void (*func) (void))
{
  return __cxa_atexit ((void (*) (void *)) func, 0,
                       &__dso_handle == 0 ? 0 : __dso_handle);
}
#endif

/* Provide pthread_atfork for jemalloc.  Inside libc the symbol is
   versioned; we forward to the internal __register_atfork.
   In the static build, pthread_atfork is provided by nptl/
   and __dso_handle may not be available, so guard this.  */
extern int __register_atfork (void (*) (void), void (*) (void),
                              void (*) (void), void *);
#if IS_IN (libc) && defined SHARED
int pthread_atfork (void (*prepare) (void), void (*parent) (void),
                    void (*child) (void))
{
  return __register_atfork (prepare, parent, child, &__dso_handle);
}
#endif

/* Declarations for the je_* prefixed jemalloc API.  */
extern void *je_malloc (size_t);
extern void je_free (void *);
extern void *je_realloc (void *, size_t);
extern void *je_calloc (size_t, size_t);
extern void *je_memalign (size_t, size_t);
extern void *je_aligned_alloc (size_t, size_t);
extern int   je_posix_memalign (void **, size_t, size_t);
extern void *je_valloc (size_t);
extern size_t je_malloc_usable_size (const void *);
extern void je_malloc_stats_print (void (*)(void *, const char *),
                                   void *, const char *);
extern void je_dallocx (void *, int);
extern void je_free_sized (void *, size_t);
extern void je_free_aligned_sized (void *, size_t, size_t);

/* Hidden prototypes.  */
void *__libc_malloc (size_t);
libc_hidden_proto (__libc_malloc)
void __libc_free (void *);
libc_hidden_proto (__libc_free)
void *__libc_realloc (void *, size_t);
libc_hidden_proto (__libc_realloc)
void *__libc_memalign (size_t, size_t);
libc_hidden_proto (__libc_memalign)
struct mallinfo2 __libc_mallinfo2 (void);
libc_hidden_proto (__libc_mallinfo2)
int __libc_mallopt (int, int);
libc_hidden_proto (__libc_mallopt)

/* ------------------------------------------------------------------ */
/* Core allocation entry points                                       */
/* ------------------------------------------------------------------ */

void *
__libc_malloc (size_t bytes)
{
  return je_malloc (bytes);
}
libc_hidden_def (__libc_malloc)

void
__libc_free (void *mem)
{
  je_free (mem);
}
libc_hidden_def (__libc_free)

void *
__libc_realloc (void *oldmem, size_t bytes)
{
  return je_realloc (oldmem, bytes);
}
libc_hidden_def (__libc_realloc)

void *
__libc_calloc (size_t n, size_t elem_size)
{
  return je_calloc (n, elem_size);
}

void *
__libc_memalign (size_t alignment, size_t bytes)
{
  return je_memalign (alignment, bytes);
}
libc_hidden_def (__libc_memalign)

void *
__libc_valloc (size_t bytes)
{
  return je_valloc (bytes);
}

void *
__libc_pvalloc (size_t bytes)
{
  size_t pagesize = __getpagesize ();
  size_t rounded = (bytes + pagesize - 1) & ~(pagesize - 1);
  return je_memalign (pagesize, rounded);
}

int
__posix_memalign (void **memptr, size_t alignment, size_t size)
{
  return je_posix_memalign (memptr, alignment, size);
}

/* ISO C17 aligned_alloc.  */
void *
weak_function
aligned_alloc (size_t alignment, size_t bytes)
{
  if (alignment && (bytes % alignment != 0))
    {
      __set_errno (EINVAL);
      return NULL;
    }
  return je_aligned_alloc (alignment, bytes);
}

/* C2x free_sized / free_aligned_sized.  */
void
weak_function
free_sized (void *ptr, size_t size __attribute_maybe_unused__)
{
  je_free (ptr);
}

void
weak_function
free_aligned_sized (void *ptr, size_t alignment __attribute_maybe_unused__,
                    size_t size __attribute_maybe_unused__)
{
  je_free (ptr);
}

/* ------------------------------------------------------------------ */
/* Extended / informational entry points                              */
/* ------------------------------------------------------------------ */

size_t
__malloc_usable_size (void *mem)
{
  if (mem == NULL)
    return 0;
  return je_malloc_usable_size (mem);
}

int
__libc_mallopt (int param_number __attribute__ ((unused)),
                int value __attribute__ ((unused)))
{
  return 1;
}
#if IS_IN (libc)
libc_hidden_def (__libc_mallopt)
#endif

struct mallinfo
__libc_mallinfo (void)
{
  struct mallinfo info;
  memset (&info, 0, sizeof (info));
  return info;
}

struct mallinfo2
__libc_mallinfo2 (void)
{
  struct mallinfo2 info;
  memset (&info, 0, sizeof (info));
  return info;
}
libc_hidden_def (__libc_mallinfo2)

int
__malloc_info (int options __attribute__ ((unused)), FILE *fp)
{
  fprintf (fp, "<malloc version=\"jemalloc\">\n</malloc>\n");
  return 0;
}

static void
je_stats_write_cb (void *cbopaque, const char *s)
{
  fputs (s, cbopaque ? (FILE *) cbopaque : stderr);
}

void
__malloc_stats (void)
{
  je_malloc_stats_print (je_stats_write_cb, stderr, NULL);
}

int
__malloc_trim (size_t pad __attribute__ ((unused)))
{
  /* jemalloc has arena.purge mallctl, but calling it from here
     is complex.  Return 1 to indicate "success" (no-op).  */
  return 1;
}

/* ------------------------------------------------------------------ */
/* Internal hooks expected by the rest of glibc (pthreads, fork, ...)  */
/* ------------------------------------------------------------------ */

void
__malloc_fork_lock_parent (void)
{
  /* jemalloc handles fork safety internally via
     jemalloc_prefork/jemalloc_postfork hooks.  */
}

void
__malloc_fork_unlock_parent (void)
{
}

void
__malloc_fork_unlock_child (void)
{
}

void
__malloc_arena_thread_freeres (void)
{
}

void
__malloc_check_init (void)
{
}

void
__ptmalloc_init (void)
{
}

/* ------------------------------------------------------------------ */
/* Compat / version-map aliases                                       */
/* ------------------------------------------------------------------ */

void *__malloc_initialize_hook = NULL;
void *__free_hook = NULL;
void *__malloc_hook = NULL;
void *__realloc_hook = NULL;
void *__memalign_hook = NULL;
void *__after_morecore_hook = NULL;
void *__morecore = NULL;

void *
__glibc_morecore (ptrdiff_t increment __attribute__ ((unused)))
{
  return NULL;
}
#if SHLIB_COMPAT (libc, GLIBC_2_0, GLIBC_2_34)
compat_symbol (libc, __glibc_morecore, __default_morecore, GLIBC_2_0);
#endif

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
weak_alias (__malloc_info, malloc_info)
weak_alias (__libc_mallinfo, mallinfo)
weak_alias (__libc_mallinfo2, mallinfo2)
weak_alias (__libc_mallopt, mallopt)
weak_alias (__malloc_stats, malloc_stats)
weak_alias (__malloc_trim, malloc_trim)
#endif

#if SHLIB_COMPAT (libc, GLIBC_2_0, GLIBC_2_26)
compat_symbol (libc, __libc_free, cfree, GLIBC_2_0);
#endif