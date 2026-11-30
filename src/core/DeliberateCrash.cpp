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

#include "DeliberateCrash.h"

#include <cstdlib>

#if defined( Q_OS_WIN )
#include <intrin.h>
#include <stdlib.h>
#include <windows.h>
#endif

QStringList DeliberateCrash::kindWords()
{
  return { QStringLiteral( "accessViolation" ), QStringLiteral( "stackOverflow" ), QStringLiteral( "failFast" ), QStringLiteral( "abort" ), QStringLiteral( "pureCall" ) };
}

#if defined( QT_NO_DEBUG )

void DeliberateCrash::now( const QString& kind )
{
  Q_UNUSED( kind )
}

#else

namespace
{

constexpr int c_stackFrameBytes = 4096;

/** Calls its own pure function while it is being constructed: the object is still a Base. */
struct PureCallBase
{
  PureCallBase() { callPure(); }
  virtual ~PureCallBase() = default;
  virtual void pure() = 0;
  void callPure() { pure(); }
};

struct PureCallDerived : PureCallBase
{
  void pure() override {}
};

#if defined( Q_OS_WIN )
/** @brief A Debug runtime's abort() asks by a dialog and leaves by _exit(3), unseen by Windows: this makes it end as a released one does. */
void behaveAsReleasedRuntime()
{
  _set_abort_behavior( _CALL_REPORTFAULT, _WRITE_ABORT_MSG | _CALL_REPORTFAULT );
}
#endif

void accessViolation()
{
  volatile int* const nothing = nullptr;
  *nothing = 1;
}

/** @brief Deliberately grows by a page a call: the condition reads a volatile local, so nothing can make it a loop. */
int overflowStack( int depth )
{
  volatile char frame[ c_stackFrameBytes ] = { 0 };
  volatile int next_depth = depth + 1;
  if( next_depth > 0 )
    return overflowStack( next_depth ) + frame[ 0 ];
  return frame[ 0 ];
}

} // namespace

void DeliberateCrash::now( const QString& kind )
{
  if( kind == QLatin1String( "accessViolation" ) )
    accessViolation();
  else if( kind == QLatin1String( "stackOverflow" ) )
    (void)overflowStack( 0 );
  else if( kind == QLatin1String( "failFast" ) )
  {
#if defined( Q_OS_WIN )
    __fastfail( FAST_FAIL_FATAL_APP_EXIT );
#else
    std::abort();
#endif
  }
  else if( kind == QLatin1String( "abort" ) )
  {
#if defined( Q_OS_WIN )
    behaveAsReleasedRuntime();
#endif
    std::abort();
  }
  else if( kind == QLatin1String( "pureCall" ) )
  {
#if defined( Q_OS_WIN )
    behaveAsReleasedRuntime();
#endif
    PureCallDerived derived;
    derived.pure();
  }
}

#endif
