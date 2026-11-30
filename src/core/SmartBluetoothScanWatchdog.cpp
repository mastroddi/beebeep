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

#include "SmartBluetoothScanWatchdog.h"

#include <algorithm>

void SmartBluetoothScanWatchdog::setSilenceLimitMsecs( qint64 limit_msecs ) noexcept
{
  m_limitMsecs = std::max<qint64>( 0, limit_msecs );
}

void SmartBluetoothScanWatchdog::listeningStarted( qint64 now_msecs ) noexcept
{
  if( m_isListening )
    return;
  m_isListening = true;
  m_silentSinceMsecs = now_msecs;
}

void SmartBluetoothScanWatchdog::listeningStopped( qint64 now_msecs ) noexcept
{
  if( !m_isListening )
    return;
  m_silenceBeforeMsecs = silenceMsecs( now_msecs );
  m_isListening = false;
}

void SmartBluetoothScanWatchdog::heard( qint64 now_msecs ) noexcept
{
  m_silenceBeforeMsecs = 0;
  m_silentSinceMsecs = now_msecs;
  m_restartedSinceHeard = false;
}

void SmartBluetoothScanWatchdog::restarted( qint64 now_msecs ) noexcept
{
  m_isListening = true;
  m_silenceBeforeMsecs = 0;
  m_silentSinceMsecs = now_msecs;
  m_restartedSinceHeard = true;
}

bool SmartBluetoothScanWatchdog::isDead( qint64 now_msecs ) const noexcept
{
  return msecsUntilDead( now_msecs ) == 0;
}

qint64 SmartBluetoothScanWatchdog::msecsUntilDead( qint64 now_msecs ) const noexcept
{
  if( !m_isListening || m_limitMsecs <= 0 )
    return -1;
  return std::max<qint64>( 0, m_limitMsecs - silenceMsecs( now_msecs ) );
}

qint64 SmartBluetoothScanWatchdog::silenceMsecs( qint64 now_msecs ) const noexcept
{
  return m_silenceBeforeMsecs + ( m_isListening ? std::max<qint64>( 0, now_msecs - m_silentSinceMsecs ) : 0 );
}
