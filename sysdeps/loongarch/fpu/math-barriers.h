/* Control when floating-point expressions are evaluated.  LoongArch version.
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

#ifndef _LOONGARCH_MATH_BARRIERS_H
#define _LOONGARCH_MATH_BARRIERS_H 1

/* Generic code forces values to memory; we don't need to do that.
   GCC accepts concatenated single-letter alternatives ("frm") while
   Clang requires comma-separated alternatives ("f,r,m").  */
#ifdef __clang__
# define _BARRIER_CONSTRAINT "f,r,m"
#else
# define _BARRIER_CONSTRAINT "frm"
#endif
#define math_opt_barrier(x)						\
  ({ __typeof (x) __x = (x);						\
     __asm ("" : "+" _BARRIER_CONSTRAINT (__x));			\
     __x; })
#define math_force_eval(x)						\
  ({ __typeof (x) __x = (x);						\
     __asm __volatile__ ("" : : _BARRIER_CONSTRAINT (__x)); })

#endif /* math-barriers.h */
