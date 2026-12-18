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

#include "SmartMemberCardRequests.h"

QHash<VNumber, QList<QUuid>> SmartMemberCardRequests::next( const QList<QUuid>& missing, const QList<VNumber>& sources, qsizetype most_for_each )
{
  QHash<VNumber, QList<QUuid>> requests;
  if( sources.isEmpty() )
    return requests;
  for( const QUuid& user_uuid : missing )
  {
    QSet<VNumber>& asked_of = m_askedOf[ user_uuid ];
    for( VNumber source_id : sources )
    {
      if( asked_of.contains( source_id ) || requests.value( source_id ).size() >= most_for_each )
        continue;
      asked_of.insert( source_id );
      requests[ source_id ].append( user_uuid );
      break;
    }
  }
  return requests;
}
