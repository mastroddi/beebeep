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

#include "BonjourTxtRecord.h"

namespace
{

constexpr auto c_versionKey = "bv";

} // anonymous namespace

namespace BonjourTxtRecord
{

QByteArray pack( quint8 discovery_version )
{
  const QByteArray entry = QByteArray( c_versionKey ) + '=' + QByteArray::number( discovery_version );
  QByteArray record;
  record.append( static_cast<char>( entry.size() ) );
  record.append( entry );
  return record;
}

bool unpackDiscoveryVersion( const QByteArray& txt_record, quint8& discovery_version )
{
  qsizetype position = 0;
  while( position < txt_record.size() )
  {
    const qsizetype length = static_cast<quint8>( txt_record.at( position ) );
    ++position;
    if( position + length > txt_record.size() )
      return false; // truncated

    const QByteArray entry = txt_record.mid( position, length );
    position += length;

    const qsizetype separator = entry.indexOf( '=' );
    if( separator < 0 || entry.left( separator ).toLower() != c_versionKey )
      continue;

    bool ok = false;
    const uint version = entry.mid( separator + 1 ).toUInt( &ok );
    if( !ok || version < 1 || version > 255 )
      return false;

    discovery_version = static_cast<quint8>( version );
    return true;
  }
  return false;
}

} // namespace BonjourTxtRecord
