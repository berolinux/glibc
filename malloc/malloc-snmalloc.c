/* Shim to use snmalloc as the malloc implementation inside glibc.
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

/* snmalloc is a C++ allocator.  We link against the pre-built
   libsnmallocshim-static.a which exports sn_* prefixed C functions.  */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <malloc.h>
#include <libc-symbols.h>
#include <shlib-compat.h>
#include <malloc-internal.h>

/* Declarations for the sn_* prefixed snmalloc API.
   Only the subset actually used by this shim is declared.
   Alignment-related functions (aligned_alloc, valloc, pvalloc) are
   implemented in this shim on top of sn_memalign to match glibc's
   expected semantics (e.g. rounding non-power-of-2 alignments,
   overflow checking in pvalloc, C23 aligned_alloc rules).  */
extern void *sn_malloc (size_t);
extern void  sn_free (void *);
extern void *sn_realloc (void *, size_t);
extern void *sn_calloc (size_t, size_t);
extern void *sn_memalign (size_t, size_t);
extern int   sn_posix_memalign (void **, size_t, size_t);
extern size_t sn_malloc_usable_size (const void *);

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
  return sn_malloc (bytes);
}
libc_hidden_def (__libc_malloc)

void
__libc_free (void *mem)
{
  sn_free (mem);
}
libc_hidden_def (__libc_free)

void *
__libc_realloc (void *oldmem, size_t bytes)
{
  return sn_realloc (oldmem, bytes);
}
libc_hidden_def (__libc_realloc)

void *
__libc_calloc (size_t n, size_t elem_size)
{
  return sn_calloc (n, elem_size);
}

/* Round up to the next power of 2.  Undefined for x == 0.  */
static inline size_t
next_pow2 (size_t x)
{
  /* If already a power of 2, return as-is.  */
  if ((x & (x - 1)) == 0)
    return x;
  /* Fill all bits below the highest set bit, then add 1.  */
  x |= x >> 1;
  x |= x >> 2;
  x |= x >> 4;
  x |= x >> 8;
  x |= x >> 16;
#if __SIZEOF_SIZE_T__ > 4
  x |= x >> 32;
#endif
  return x + 1;
}

void *
__libc_memalign (size_t alignment, size_t bytes)
{
  /* glibc's memalign rounds non-power-of-2 alignments up.  Reject
     alignments that would overflow when rounded up.  */
  if (__glibc_unlikely (alignment != 0 && (alignment & (alignment - 1)) != 0))
    {
      if (alignment > SIZE_MAX / 2 + 1)
        {
          __set_errno (EINVAL);
          return NULL;
        }
      alignment = next_pow2 (alignment);
    }
  return sn_memalign (alignment, bytes);
}
libc_hidden_def (__libc_memalign)

void *
__libc_valloc (size_t bytes)
{
  return sn_memalign (__getpagesize (), bytes);
}

void *
__libc_pvalloc (size_t bytes)
{
  size_t pagesize = __getpagesize ();
  size_t rounded_bytes;
  /* Round up with overflow check.  */
  if (__builtin_add_overflow (bytes, pagesize - 1, &rounded_bytes))
    {
      __set_errno (ENOMEM);
      return NULL;
    }
  rounded_bytes &= ~(pagesize - 1);
  return sn_memalign (pagesize, rounded_bytes);
}

int
__posix_memalign (void **memptr, size_t alignment, size_t size)
{
  return sn_posix_memalign (memptr, alignment, size);
}

void *
weak_function
aligned_alloc (size_t alignment, size_t bytes)
{
  /* C23 only requires alignment to be a supported (power-of-2) value.
     The old C17 requirement that size be a multiple of alignment was
     removed in C23.  Check alignment != 0 && is-power-of-2.  */
  if (!alignment || (alignment & (alignment - 1)))
    {
      __set_errno (EINVAL);
      return NULL;
    }
  return sn_memalign (alignment, bytes);
}

void
weak_function
free_sized (void *ptr, size_t size __attribute_maybe_unused__)
{
  sn_free (ptr);
}

void
weak_function
free_aligned_sized (void *ptr, size_t alignment __attribute_maybe_unused__,
                    size_t size __attribute_maybe_unused__)
{
  sn_free (ptr);
}

/* ------------------------------------------------------------------ */
/* Extended / informational entry points                              */
/* ------------------------------------------------------------------ */

size_t
__malloc_usable_size (void *mem)
{
  if (mem == NULL)
    return 0;
  return sn_malloc_usable_size (mem);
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
  fprintf (fp, "<malloc version=\"snmalloc\">\n</malloc>\n");
  return 0;
}

void
__malloc_stats (void)
{
}

int
__malloc_trim (size_t pad __attribute__ ((unused)))
{
  return 1;
}

/* ------------------------------------------------------------------ */
/* Internal hooks                                                     */
/* ------------------------------------------------------------------ */

void
__malloc_fork_lock_parent (void)
{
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