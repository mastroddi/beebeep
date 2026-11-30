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

#include "AudioMediaFrame.h"

AudioMediaFrame::AudioMediaFrame( quint8 flags, const QByteArray& packet, AudioCodec codec )
 : m_prefix( static_cast<quint8>( ( c_format << 5 ) | ( ( static_cast<quint8>( codec ) & 0x07 ) << 2 ) | ( flags & ( c_flagMuted | c_flagOnHold ) ) ) ),
   m_packet( packet )
{
}

AudioMediaFrame AudioMediaFrame::fromPrefix( quint8 prefix, const QByteArray& packet )
{
  AudioMediaFrame frame;
  frame.m_prefix = prefix;
  frame.m_packet = packet;
  return frame;
}

QByteArray AudioMediaFrame::toByteArray() const
{
  QByteArray bytes;
  bytes.reserve( 1 + m_packet.size() );
  bytes.append( static_cast<char>( m_prefix ) );
  bytes.append( m_packet );
  return bytes;
}

AudioMediaFrame AudioMediaFrame::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok )
    *ok = false;
  if( bytes.isEmpty() )
    return AudioMediaFrame();
  if( ok )
    *ok = true;
  return fromPrefix( static_cast<quint8>( bytes.at( 0 ) ), bytes.mid( 1 ) );
}
