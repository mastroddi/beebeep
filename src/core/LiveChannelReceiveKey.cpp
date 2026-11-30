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


#include "LiveChannelReceiveKey.h"


#include <algorithm>

std::unique_ptr<LiveChannelReceiveKey> LiveChannelReceiveKey::fromMaterial( const QByteArray& key_bytes, LiveChannelFrame::Direction direction, int window_size,
                                                                           quint64 max_auth_failures )
{
  if( key_bytes.size() != LiveChannelSecretKeys::c_secretSize )
    return nullptr;
  std::unique_ptr<LiveChannelReceiveKey> key( new LiveChannelReceiveKey( direction, window_size, std::min( max_auth_failures, c_maxAuthFailures ) ) );
  const quint8* const secret = reinterpret_cast<const quint8*>( key_bytes.constData() );
  key->mp_keys = LiveChannelSecretKeys::derive( secret );
  if( !key->mp_keys )
    return nullptr;
  key->m_fingerprint = LiveChannelFrame::fingerprintOf( secret );
  return key;
}

LiveChannelReceiveKey::LiveChannelReceiveKey( LiveChannelFrame::Direction direction, int window_size, quint64 max_auth_failures )
 : m_direction( direction ),
   m_windowSize( window_size ),
   m_maxAuthFailures( max_auth_failures )
{
}

LiveChannelReceiveKey::~LiveChannelReceiveKey() = default; // LiveChannelSecretKeys wipes what it derived

bool LiveChannelReceiveKey::unmask( LiveChannelFrame::Header& header, const QByteArray& datagram )
{
  if( retired() )
    return false; // nothing more is tried under this key, and the count stops
  if( LiveChannelFrame::unmask( *mp_keys, datagram, header ) )
    return true;
  ++m_authFailures;
  return false;
}

LiveChannelReceiveKey::Opened LiveChannelReceiveKey::open( const LiveChannelFrame::Header& header, const QByteArray& datagram, qint64 now_msecs )
{
  Opened opened;
  if( retired() )
    return opened; // AuthFailed, and not even tried: the key is over

  std::unique_ptr<LiveChannelReplayWindow>& window = m_windows[ header.streamId ];
  if( !header.longSequence && !window )
  {
    opened.outcome = Outcome::Late; // no count to rebuild from yet: the stream's L frames start it
    return opened;
  }
  // The one candidate: the wire's with L, else the nearest to the highest authenticated + 1. Never a second guess.
  const quint32 counter = header.longSequence ? header.wireSequence : LiveChannelFrame::rebuildSequence( window->highest(), static_cast<quint16>( header.wireSequence ) );
  bool ok = false;
  const LiveChannelFrame::Opened plain = LiveChannelFrame::open( *mp_keys, m_direction, header, counter, datagram, &ok );
  if( !ok )
  {
    ++m_authFailures;
    return opened; // AuthFailed: no window is touched
  }

  if( !window )
    window = std::make_unique<LiveChannelReplayWindow>( m_windowSize );
  const quint8 stream = header.streamId;
  const quint32 timestamp = header.longSequence || m_lastTimestampAt[ stream ] == 0
    ? plain.wireTimestamp
    : LiveChannelFrame::rebuildTimestamp( m_lastTimestamp[ stream ] + static_cast<quint32>( now_msecs - m_lastTimestampAt[ stream ] ),
                                          static_cast<quint16>( plain.wireTimestamp ) );
  opened.sequence = counter;
  opened.timestampMsecs = timestamp;
  switch( window->accept( counter ) )
  {
  case LiveChannelReplayWindow::Verdict::New:
    opened.outcome = Outcome::Delivered;
    opened.payload = plain.payload;
    // The newest authenticated frame anchors the next short frames' time; 0 is "none yet", so a clock at 0 is taken as 1.
    m_lastTimestamp[ stream ] = timestamp;
    m_lastTimestampAt[ stream ] = std::max<qint64>( now_msecs, 1 );
    break;
  case LiveChannelReplayWindow::Verdict::OutOfOrder:
    opened.outcome = Outcome::OutOfOrder;
    opened.payload = plain.payload;
    break;
  case LiveChannelReplayWindow::Verdict::Duplicate:
    opened.outcome = Outcome::Duplicate;
    break;
  case LiveChannelReplayWindow::Verdict::Late:
    opened.outcome = Outcome::Late;
    break;
  }
  return opened;
}

quint64 LiveChannelReceiveKey::accepted() const noexcept
{
  quint64 total = 0;
  for( const std::unique_ptr<LiveChannelReplayWindow>& window : m_windows )
  {
    if( window )
      total += window->accepted();
  }
  return total;
}

quint64 LiveChannelReceiveKey::lost() const noexcept
{
  quint64 total = 0;
  for( const std::unique_ptr<LiveChannelReplayWindow>& window : m_windows )
  {
    if( window )
      total += window->lost();
  }
  return total;
}
