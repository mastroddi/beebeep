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

#include "ChatPollBallot.h"

#include <algorithm>

void ChatPollBallot::writeList( QDataStream& stream, const QList<ChatPollBallot>& ballots )
{
  const qsizetype count = std::min<qsizetype>( ballots.size(), c_maxBallots );
  stream << static_cast<quint16>( count );
  for( qsizetype i = 0; i < count; ++i )
  {
    const ChatPollBallot& ballot = ballots.at( i );
    const qsizetype answer_count = std::min<qsizetype>( ballot.answers.size(), 255 );
    stream << ballot.voterUuid << static_cast<quint8>( answer_count );
    for( qsizetype j = 0; j < answer_count; ++j )
      stream << ballot.answers.at( j );
  }
}

QList<ChatPollBallot> ChatPollBallot::readList( QDataStream& stream, bool* ok )
{
  *ok = false;
  quint16 count = 0;
  stream >> count;
  if( stream.status() != QDataStream::Ok || count > c_maxBallots )
    return {};

  QList<ChatPollBallot> ballots;
  ballots.reserve( count );
  for( quint16 i = 0; i < count; ++i )
  {
    ChatPollBallot ballot;
    quint8 answer_count = 0;
    stream >> ballot.voterUuid >> answer_count;
    for( quint8 j = 0; j < answer_count; ++j )
    {
      quint8 index = 0;
      stream >> index;
      ballot.answers.append( index );
    }
    if( stream.status() != QDataStream::Ok )
      return {};
    if( !ballot.voterUuid.isNull() && !ballot.answers.isEmpty() )
      ballots.append( ballot );
  }
  *ok = true;
  return ballots;
}
