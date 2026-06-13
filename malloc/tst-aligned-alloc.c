/* Test for aligned_alloc alignment requirements (C23).
   Copyright (C) 2023-2026 Free Software Foundation, Inc.
   This file is part of the GNU C Library.

   The GNU C Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public
   License as published by the Free Software Foundation; either
   version 2.1 of the License, or (at your option) any later version.

   The GNU C Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Lesser General Public
   License along with the GNU C Library; if not, see
   <https://www.gnu.org/licenses/>.  */

#include <errno.h>
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libc-diag.h>
#include <support/check.h>

#include "tst-malloc-aux.h"

static int
do_test (void)
{
  void *p1;
  void *p2;
  void *p3;
  void *p4;
  void *p5;

  errno = 0;

  /* The implementation supports alignments that are non-negative powers of 2.
     We test 5 distinct conditions here:
     - A non-negative power of 2 alignment e.g. 64.
     - A degenerate zero power of 2 alignment e.g. 1.
     - A non-power-of-2 alignment e.g. 65.
     - A zero alignment.
     - A corner case SIZE_MAX / 2 + 1 alignment.
  */

  p1 = aligned_alloc (64, 64);

  if (p1 == NULL)
    FAIL_EXIT1 ("aligned_alloc(64, 64) failed");

  p2 = aligned_alloc (1, 64);

  if (p2 == NULL)
    FAIL_EXIT1 ("aligned_alloc(1, 64) failed");

  p3 = aligned_alloc (65, 64);

  if (p3 != NULL)
    FAIL_EXIT1 ("aligned_alloc(65, 64) did not fail");

  p4 = aligned_alloc (0, 64);

  if (p4 != NULL)
    FAIL_EXIT1 ("aligned_alloc(0, 64) did not fail");

  /* This is an alignment like 0x80000000...UL */
  p5 = aligned_alloc (SIZE_MAX / 2 + 1, 64);

  if (p5 != NULL)
    FAIL_EXIT1 ("aligned_alloc(SIZE_MAX/2+1, 64) did not fail");

  free (p1);
  free (p2);

  /* C23: size need NOT be a multiple of alignment.  Verify that
     aligned_alloc succeeds when size % alignment != 0, and that the
     returned pointer is correctly aligned.  This catches shims that
     still enforce the removed C17 restriction.  */

  /* Test various sizes that are not multiples of their alignment.
     This pattern is what triggers the bug in real-world programs
     like dd(1) with small block sizes (e.g. bs=7).  */
  static const struct {
    size_t alignment;
    size_t size;
  } c23_tests[] = {
    { 2, 1 },       /* 1 % 2 != 0 */
    { 2, 3 },       /* 3 % 2 != 0 */
    { 4, 1 },       /* 1 % 4 != 0 */
    { 4, 7 },       /* 7 % 4 != 0 */
    { 8, 7 },       /* dd bs=7 pattern */
    { 16, 3072 },   /* 3072 % 16 == 0, control */
    { 32, 3072 },   /* 3072 % 32 == 0, control */
    { 64, 3072 },   /* 3072 % 64 == 0, control */
    { 128, 3072 },  /* 3072 % 128 != 0 */
    { 256, 3072 },  /* 3072 % 256 == 0, control */
    { 512, 3072 },  /* 3072 % 512 == 0, control */
    { 1024, 3072 }, /* 3072 % 1024 == 0, control */
    { 2048, 3072 }, /* 3072 % 2048 != 0 */
    { 4096, 3072 }, /* 3072 % 4096 != 0 */
    { 8192, 3072 }, /* 3072 % 8192 != 0 */
    { 4096, 1 },    /* extreme: 1-byte alloc, page-aligned */
    { 4096, 100 },  /* page-aligned, non-multiple size */
    { 4096, 4095 }, /* just under a page */
    { 4096, 4097 }, /* just over a page */
  };

  for (size_t i = 0; i < sizeof (c23_tests) / sizeof (c23_tests[0]); i++)
    {
      size_t al = c23_tests[i].alignment;
      size_t sz = c23_tests[i].size;
      void *p = aligned_alloc (al, sz);

      if (p == NULL)
        FAIL_EXIT1 ("aligned_alloc(%zu, %zu) failed (C23 case)", al, sz);

      if ((uintptr_t) p % al != 0)
        FAIL_EXIT1 ("aligned_alloc(%zu, %zu) returned %p (misaligned)",
                     al, sz, p);

      /* Write to the allocation to verify it is usable.  */
      memset (p, 0xAA, sz);

      free (p);
    }

  /* Sweep: for every power-of-2 alignment up to 2^15, allocate a size
     that is NOT a multiple of the alignment.  */
  for (int shift = 0; shift < 16; shift++)
    {
      size_t al = (size_t) 1 << shift;
      /* Pick a size that is never a multiple of al (for al >= 2).  */
      size_t sz = al + 1;
      if (al == 1)
        sz = 1; /* trivial: everything is a multiple of 1 */

      void *p = aligned_alloc (al, sz);

      if (p == NULL)
        FAIL_EXIT1 ("aligned_alloc(%zu, %zu) sweep failed", al, sz);

      if ((uintptr_t) p % al != 0)
        FAIL_EXIT1 ("aligned_alloc(%zu, %zu) sweep misaligned (%p)",
                     al, sz, p);

      memset (p, 0xBB, sz);
      free (p);
    }

  return 0;
}

#define TEST_FUNCTION do_test ()
#include "../test-skeleton.c"
