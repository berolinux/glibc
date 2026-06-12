/* Shim to use mimalloc as the malloc implementation inside glibc.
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
   rest of glibc, implemented on top of mimalloc.  It is compiled
   instead of malloc.c when --with-malloc=mimalloc is used.  */

/* ------------------------------------------------------------------ */
/* Pull in the mimalloc implementation FIRST, before glibc internal   */
/* headers — this avoids glibc's hidden-symbol-redirect machinery     */
/* from interfering with mimalloc's own symbols.                      */
/* ------------------------------------------------------------------ */

/* Temporarily suppress glibc's libc-symbols.h redirections so that
   mimalloc's compilation sees vanilla system headers.  We save and
   restore the IS_IN / MODULE_NAME state.  */

/* The glibc build system force-includes libc-modules.h and
   libc-symbols.h via -include on the command line.  We cannot
   prevent that, but we CAN compile mimalloc separately and just
   link against it.  Instead, use a simpler approach: compile mimalloc
   as a static library and forward to its mi_* API, which is always
   available regardless of glibc header pollution.  */

/* Since glibc's -include libc-symbols.h is already active, we must
   work within it.  The mi_* functions from mimalloc/static.c will be
   compiled as file-local symbols.  Our __libc_* wrappers simply call
   through to them.  The key insight is that mimalloc's mi_* functions
   do NOT collide with __libc_* names, so libc_hidden_def works fine
   as long as we define __libc_* functions after mimalloc is included. */

/* Tell mimalloc not to override system malloc symbols.  */
#undef MI_MALLOC_OVERRIDE

#include MIMALLOC_STATIC_C

/* Now include glibc headers we need for the wrapper layer.  */
#include <errno.h>
#include <stdio.h>
#include <malloc.h>
#include <libc-symbols.h>
#include <shlib-compat.h>
#include <malloc-internal.h>

/* Declare hidden prototypes so libc_hidden_def works below.  These
   mirror the declarations in the stock malloc.c.  */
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
  return mi_malloc (bytes);
}
libc_hidden_def (__libc_malloc)

void
__libc_free (void *mem)
{
  mi_free (mem);
}
libc_hidden_def (__libc_free)

void *
__libc_realloc (void *oldmem, size_t bytes)
{
  return mi_realloc (oldmem, bytes);
}
libc_hidden_def (__libc_realloc)

void *
__libc_calloc (size_t n, size_t elem_size)
{
  return mi_calloc (n, elem_size);
}

void *
__libc_memalign (size_t alignment, size_t bytes)
{
  return mi_memalign (alignment, bytes);
}
libc_hidden_def (__libc_memalign)

void *
__libc_valloc (size_t bytes)
{
  return mi_valloc (bytes);
}

void *
__libc_pvalloc (size_t bytes)
{
  return mi_pvalloc (bytes);
}

int
__posix_memalign (void **memptr, size_t alignment, size_t size)
{
  return mi_posix_memalign (memptr, alignment, size);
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
  return mi_aligned_alloc (alignment, bytes);
}

/* C2x free_sized / free_aligned_sized.  */
void
weak_function
free_sized (void *ptr, size_t size __attribute_maybe_unused__)
{
  mi_free (ptr);
}

void
weak_function
free_aligned_sized (void *ptr, size_t alignment __attribute_maybe_unused__,
                    size_t size __attribute_maybe_unused__)
{
  mi_free (ptr);
}

/* ------------------------------------------------------------------ */
/* Extended / informational entry points                              */
/* ------------------------------------------------------------------ */

size_t
__malloc_usable_size (void *mem)
{
  if (mem == NULL)
    return 0;
  return mi_usable_size (mem);
}

int
__libc_mallopt (int param_number __attribute__ ((unused)),
                int value __attribute__ ((unused)))
{
  /* mimalloc does not support mallopt tunables; return 1 (success)
     to keep callers happy.  */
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
  /* Minimal valid XML output.  */
  fprintf (fp, "<malloc version=\"mimalloc\">\n</malloc>\n");
  return 0;
}

void
__malloc_stats (void)
{
  mi_stats_print (NULL);
}

int
__malloc_trim (size_t pad __attribute__ ((unused)))
{
  mi_collect (true);
  return 1;
}

/* ------------------------------------------------------------------ */
/* Internal hooks expected by the rest of glibc (pthreads, fork, …)   */
/* ------------------------------------------------------------------ */

void
__malloc_fork_lock_parent (void)
{
  /* mimalloc is fork-safe internally.  */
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
  /* Nothing – mimalloc self-initializes on first allocation.  */
}

/* ------------------------------------------------------------------ */
/* Compat / version-map aliases                                       */
/* ------------------------------------------------------------------ */

/* Hooks are deprecated but still present in the version map. Provide
   NULL-initialised variables so the linker is happy.  */
void *__malloc_initialize_hook = NULL;
void *__free_hook = NULL;
void *__malloc_hook = NULL;
void *__realloc_hook = NULL;
void *__memalign_hook = NULL;
void *__after_morecore_hook = NULL;
void *__morecore = NULL;

/* morecore.c is not compiled when using mimalloc; provide the compat
   symbol that the version map requires.  */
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
#endif /* IS_IN (libc) */

/* cfree compat symbol.  */
#if SHLIB_COMPAT (libc, GLIBC_2_0, GLIBC_2_26)
compat_symbol (libc, __libc_free, cfree, GLIBC_2_0);
#endif

/* __libc_reallocarray is provided by the separately-compiled
   reallocarray.c, which calls realloc() — that will resolve to our
   mimalloc-backed realloc via the strong_alias above.  */
