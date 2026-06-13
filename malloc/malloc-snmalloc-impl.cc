/* C++ compilation unit for snmalloc allocator embedded in glibc.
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

/* This file compiles snmalloc's C++ core directly into glibc,
   eliminating the need for an external CMake build and removing
   the runtime dependency on libstdc++.

   Key build flags (set via CPPFLAGS in malloc/Makefile):
   - SNMALLOC_USE_SELF_VENDORED_STL: use snmalloc's own STL replacements
   - SNMALLOC_USE_CXX11_THREAD_ATEXIT_DIRECT: use glibc's __cxa_thread_atexit_impl
   - SNMALLOC_STATIC_LIBRARY_PREFIX=sn_: export sn_* prefixed C symbols
   - NDEBUG: release build
   - SNMALLOC_PLATFORM_HAS_GETENTROPY: glibc provides getentropy
   - SNMALLOC_HAS_LINUX_RANDOM_H: linux/random.h available
   - SNMALLOC_HAS_LINUX_FUTEX_H: linux/futex.h available  */

/* Pull in the snmalloc library.  This is a header-only C++ library;
   the override *.cc files provide the C entry points.  */

/* Include the malloc override - this provides sn_malloc, sn_free, etc.  */
#include "snmalloc/override/malloc.cc"

/* Include the memcpy override - this provides sn_memcpy.  */
#include "snmalloc/override/memcpy.cc"

/* Provide the pure-virtual handler that the C++ runtime normally supplies.
   Since we compile with -fno-rtti -fno-exceptions and -nostdlib, we need
   to provide this ourselves in case any vtable contains a pure virtual.  */
extern "C" void __cxa_pure_virtual ()
{
  __builtin_trap ();
}
