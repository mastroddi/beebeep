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


#include "BluetoothHandshakeFrame.h"

QByteArray BluetoothHandshakeFrame::toByteArray() const
{
  QByteArray bytes;
  bytes.reserve( c_headerSize + noiseMessage.size() );
  bytes.append( static_cast<char>( c_format ) );
  bytes.append( static_cast<char>( pattern ) );
  bytes.append( static_cast<char>( messageIndex ) );
  bytes.append( noiseMessage );
  return bytes;
}

BluetoothHandshakeFrame BluetoothHandshakeFrame::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  if( bytes.size() <= c_headerSize || static_cast<quint8>( bytes.at( 0 ) ) != c_format )
    return {};
  const quint8 pattern = static_cast<quint8>( bytes.at( 1 ) );
  const int index = static_cast<quint8>( bytes.at( 2 ) );
  if( pattern == 0 || pattern >= static_cast<quint8>( NoisePattern::NumNoisePatterns ) )
    return {};
  const int last = static_cast<NoisePattern>( pattern ) == NoisePattern::IK ? 2 : 3;
  if( index < 1 || index > last )
    return {};
  BluetoothHandshakeFrame frame;
  frame.pattern = static_cast<NoisePattern>( pattern );
  frame.messageIndex = index;
  frame.noiseMessage = bytes.mid( c_headerSize );
  if( ok != nullptr )
    *ok = true;
  return frame;
}
