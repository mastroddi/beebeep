//////////////////////////////////////////////////////////////////////
//
// BeeBEEP
//
// Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
//
// Copyright (C) 2010-2026 Marco Mastroddi
// SPDX-License-Identifier: GPL-3.0-only
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
// General Public License for more details. You should have received a
// copy of it along with this program (LICENSE); if not, see
// <https://www.gnu.org/licenses/>.
//
// Author: Marco Mastroddi <https://www.marcomastroddi.com>
//
//////////////////////////////////////////////////////////////////////

#include "BootClock.h"

#include <chrono>

#if defined( Q_OS_WIN )
#ifndef NOMINMAX
#define NOMINMAX // windows.h's min/max macros would break any std::min after it
#endif
#include <windows.h>
#elif defined( Q_OS_APPLE )
#include <mach/mach_time.h>
#elif defined( Q_OS_LINUX ) || defined( Q_OS_ANDROID )
#include <time.h>
#endif

qint64 BootClock::msecs() noexcept
{
#if defined( Q_OS_WIN )
  return static_cast<qint64>( GetTickCount64() );
#elif defined( Q_OS_APPLE )
  static const mach_timebase_info_data_t timebase = []()
  {
    mach_timebase_info_data_t info{ 1, 1 };
    mach_timebase_info( &info );
    return info;
  }();
  const long double nanoseconds = static_cast<long double>( mach_continuous_time() ) * timebase.numer / timebase.denom;
  return static_cast<qint64>( nanoseconds / 1000000.0L );
#elif defined( Q_OS_LINUX ) || defined( Q_OS_ANDROID )
  // Decided once, never mixed: two clocks read in turn would differ by
  // their whole offset. CLOCK_BOOTTIME exists on every kernel since 2.6.39.
  static const bool has_boot_time = []()
  {
    timespec probe{};
    return clock_gettime( CLOCK_BOOTTIME, &probe ) == 0;
  }();
  timespec now{};
  if( has_boot_time && clock_gettime( CLOCK_BOOTTIME, &now ) == 0 )
    return static_cast<qint64>( now.tv_sec ) * 1000 + now.tv_nsec / 1000000;
  return std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count();
#else
  return std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count();
#endif
}
