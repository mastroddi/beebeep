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


#include "ChatPollElector.h"
#include "WireString.h"
#include "TextRules.h"
#include "WireFlags.h"

#include <algorithm>

void ChatPollElector::writeRecord( QDataStream& stream, bool known, const QList<ChatPollElector>& electors )
{
  const qsizetype count = known ? std::min<qsizetype>( electors.size(), c_maxElectors ) : 0;
  stream << known << static_cast<quint16>( count );
  for( qsizetype i = 0; i < count; ++i )
  {
    stream << electors.at( i ).uuid;
    WireString::writeName( stream, electors.at( i ).name );
  }
}

QList<ChatPollElector> ChatPollElector::readRecord( QDataStream& stream, bool* known, bool* ok )
{
  *known = false;
  *ok = false;
  const bool present = WireFlags::readFirstBit( stream ); // the byte's other bits are a later build's
  quint16 count = 0;
  stream >> count;
  if( stream.status() != QDataStream::Ok || count > c_maxElectors )
    return {};

  QList<ChatPollElector> electors;
  electors.reserve( count );
  for( quint16 i = 0; i < count; ++i )
  {
    ChatPollElector elector;
    stream >> elector.uuid;
    elector.name = WireString::readName( stream );
    if( stream.status() != QDataStream::Ok )
      return {};
    if( elector.uuid.isNull() )
      continue;
    elector.name = TextRules::cleanName( elector.name );
    electors.append( elector );
  }
  *known = present;
  *ok = true;
  return present ? electors : QList<ChatPollElector>();
}
