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


#include "CompactPaddedSeal.h"
#include "CompactFragmentPayload.h"
#include "CompactSealedPayload.h"

namespace CompactPaddedSeal
{

qsizetype paddedSize( qsizetype sealed_size, qsizetype packet_size ) noexcept
{
  if( sealed_size <= packet_size )
    return packet_size;
  const qsizetype piece_size = packet_size - CompactFragmentPayload::c_overhead;
  if( piece_size < 1 )
    return sealed_size;
  const qsizetype count = ( sealed_size + piece_size - 1 ) / piece_size;
  return count * piece_size;
}

QList<QByteArray> packets( const CompactPairKeys& keys, quint8 content_kind, const QByteArray& content, qsizetype packet_size, int max_pieces, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  // One byte of content kind is sealed in front of the content.
  const qsizetype sealed_size = CompactSealedPayload::c_overhead + 1 + content.size();
  QByteArray padded = content;
  padded.append( paddedSize( sealed_size, packet_size ) - sealed_size, '\0' );

  bool sealed_ok = false;
  const QByteArray envelope = CompactSealedPayload::seal( keys, content_kind, padded, &sealed_ok ).toByteArray();
  if( !sealed_ok )
    return {};
  return CompactFragmentPayload::cut( envelope, packet_size, max_pieces, ok );
}

} // namespace CompactPaddedSeal
