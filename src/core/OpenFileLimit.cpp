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

#include "OpenFileLimit.h"
#include "Log.h"

#include <QString>
#include <QtGlobal>

#if !defined( Q_OS_WIN )
#include <sys/resource.h>
#if defined( Q_OS_MACOS ) || defined( Q_OS_IOS )
#include <sys/sysctl.h>
#endif
#include <climits>
#include <cerrno>
#include <cstring>
#endif

#include <algorithm>
#include <limits>

#if !defined( Q_OS_WIN )
namespace
{
/** @brief An rlimit value for the log: "unlimited" for RLIM_INFINITY, never its 2^63 - 1. */
QString limitText( rlim_t value )
{
  return value == RLIM_INFINITY ? QStringLiteral( "unlimited" ) : QString::number( static_cast<qulonglong>( value ) );
}
} // anonymous namespace
#endif

namespace OpenFileLimit
{

int raiseSoftLimit()
{
#if defined( Q_OS_WIN )
  return -1;
#else
  struct rlimit limit {};
  if( getrlimit( RLIMIT_NOFILE, &limit ) != 0 )
  {
    qCWarning( lcCore ) << "OpenFileLimit: the open-file limit cannot be read --" << std::strerror( errno );
    return -1;
  }
  const rlim_t before = limit.rlim_cur;
  rlim_t target = limit.rlim_max;
#if defined( Q_OS_MACOS ) || defined( Q_OS_IOS )
  target = std::min<rlim_t>( target, OPEN_MAX ); // more is refused, whatever rlim_max says
#endif
  if( target == RLIM_INFINITY )
    target = std::max<rlim_t>( before, static_cast<rlim_t>( std::numeric_limits<int>::max() ) );
  if( target > before )
  {
    limit.rlim_cur = target;
    if( setrlimit( RLIMIT_NOFILE, &limit ) != 0 )
    {
      qCWarning( lcCore ) << "OpenFileLimit: the open-file limit stays at" << static_cast<qulonglong>( before ) << "-- raising it to"
                          << static_cast<qulonglong>( target ) << "was refused:" << std::strerror( errno );
      return softLimit();
    }
  }
  const int now = softLimit();
  qCInfo( lcCore ) << "OpenFileLimit: open files" << qPrintable( limitText( before ) ) << "->" << now << "( hard" << qPrintable( limitText( limit.rlim_max ) )
                   << "): identified links at most" << automaticMaxIdentifiedLinks( now ) << "unless maxIdentifiedLinks says otherwise";
  return now;
#endif
}

int softLimit() noexcept
{
#if defined( Q_OS_WIN )
  return -1;
#else
  struct rlimit limit {};
  if( getrlimit( RLIMIT_NOFILE, &limit ) != 0 )
    return -1;
  rlim_t usable = limit.rlim_cur;
#if defined( Q_OS_MACOS ) || defined( Q_OS_IOS )
  int per_process = 0;
  size_t size = sizeof( per_process );
  if( sysctlbyname( "kern.maxfilesperproc", &per_process, &size, nullptr, 0 ) == 0 && per_process > 0 )
    usable = std::min<rlim_t>( usable, static_cast<rlim_t>( per_process ) );
#endif
  if( usable == RLIM_INFINITY || usable > static_cast<rlim_t>( std::numeric_limits<int>::max() ) )
    return std::numeric_limits<int>::max();
  return static_cast<int>( usable );
#endif
}

} // namespace OpenFileLimit
