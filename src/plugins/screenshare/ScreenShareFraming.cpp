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


#include "ScreenShareFraming.h"

QByteArray packScreenShareMessage( ScreenShareMessage kind, const QByteArray& payload_bytes )
{
  QByteArray bytes;
  bytes.reserve( 1 + payload_bytes.size() );
  bytes.append( static_cast<char>( static_cast<quint8>( kind ) ) );
  bytes.append( payload_bytes );
  return bytes;
}

QByteArray unpackScreenShareMessage( const QByteArray& bytes, ScreenShareMessage* kind, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  if( bytes.isEmpty() )
    return QByteArray();
  const quint8 raw_kind = static_cast<quint8>( bytes.at( 0 ) );
  if( raw_kind >= static_cast<quint8>( ScreenShareMessage::NumMessages ) )
    return QByteArray();
  if( kind != nullptr )
    *kind = static_cast<ScreenShareMessage>( raw_kind );
  if( ok != nullptr )
    *ok = true;
  return bytes.mid( 1 );
}
