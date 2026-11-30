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

#include "GroupDigest.h"
#include "GroupPayload.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

/** Keeps this digest's input apart from any other hash over the same bytes. */
constexpr char c_domain[] = "beebeep-group-digest-v1";

} // anonymous namespace

QByteArray GroupDigest::of( const GroupPayload& payload )
{
  QByteArray input;
  QDataStream stream( &input, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  // Each part as a QByteArray (length then bytes): no two inputs run
  // together into the same stream.
  stream << QByteArray( c_domain );
  for( int aspect = 0; aspect < static_cast<int>( GroupAspectSigning::Aspect::NumAspects ); ++aspect )
    stream << payload.aspectBytes( static_cast<GroupAspectSigning::Aspect>( aspect ) );

  // A QMap: by id already.
  stream << static_cast<quint32>( payload.trailingAspects().size() );
  for( auto it = payload.trailingAspects().cbegin(); it != payload.trailingAspects().cend(); ++it )
    stream << payload.trailingAspectBytes( it.key() );

  QList<QByteArray> cards = payload.memberCards();
  std::ranges::sort( cards );
  stream << static_cast<quint32>( cards.size() );
  for( const QByteArray& card : cards )
    stream << card;

  return QCryptographicHash::hash( input, QCryptographicHash::Sha256 ).left( c_size );
}
