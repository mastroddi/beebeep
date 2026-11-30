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


#include "ScreenShareFrameParts.h"

#include <algorithm>

QList<ScreenShareFramePayload> ScreenShareFrameParts::split( quint32 frame_seq, quint8 flags, const QSize& size, const QPoint& cursor,
                                                            const QList<ScreenShareOperation>& operations, int max_part_bytes )
{
  const auto start_part = [ & ]( int index )
  {
    ScreenShareFramePayload part;
    part.setFrameSeq( frame_seq );
    part.setFlags( static_cast<quint8>( flags & ~ScreenShareFramePayload::LastPart ) );
    part.setPartIndex( static_cast<quint16>( std::min( index, 0xFFFF ) ) );
    part.setSize( static_cast<quint16>( std::clamp( size.width(), 0, 0xFFFF ) ), static_cast<quint16>( std::clamp( size.height(), 0, 0xFFFF ) ) );
    part.setCursor( static_cast<qint16>( std::clamp( cursor.x(), -1, 0x7FFF ) ), static_cast<qint16>( std::clamp( cursor.y(), -1, 0x7FFF ) ) );
    return part;
  };

  QList<ScreenShareFramePayload> parts;
  ScreenShareFramePayload current = start_part( 0 );
  int current_bytes = ScreenShareFramePayload::headerSize();
  for( const ScreenShareOperation& operation : operations )
  {
    const int operation_bytes = ScreenShareFramePayload::encodedSize( operation );
    if( !current.operations().isEmpty() && current_bytes + operation_bytes > max_part_bytes )
    {
      parts.append( current );
      current = start_part( static_cast<int>( parts.size() ) );
      current_bytes = ScreenShareFramePayload::headerSize();
    }
    current.appendOperation( operation );
    current_bytes += operation_bytes;
  }
  parts.append( current );
  parts.last().setFlags( static_cast<quint8>( parts.last().flags() | ScreenShareFramePayload::LastPart ) );
  return parts;
}
