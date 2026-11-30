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

#include "GroupRules.h"

#include <QDataStream>
#include <QIODevice>
#include <QString>

#include <algorithm>

namespace
{

/** The largest removeAfterDays a row may hold: the same top as the user cleanup's. */
constexpr int c_maxRemoveAfterDays = 3650;

/** The value's format: bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_valueVersion = 1;

/** A version-1 value's size -- the version, the add mode, the days: what this build reads; anything after is a newer build's. */
constexpr qsizetype c_knownValueBytes = 4;

/** Reads the fields this build knows; false for a value that does not read. */
bool readValue( const QByteArray& bytes, quint8& version, quint8& add_mode, quint16& remove_after_days )
{
  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < 1 )
    return false;
  stream >> add_mode >> remove_after_days;
  return stream.status() == QDataStream::Ok;
}

} // anonymous namespace

QByteArray GroupRules::toByteArray( const QByteArray& received_value ) const
{
  quint8 version = c_valueVersion;
  QByteArray newer_part;
  quint8 received_version = 0;
  quint8 received_mode = 0;
  quint16 received_days = 0;
  if( readValue( received_value, received_version, received_mode, received_days ) )
  {
    version = std::max( version, received_version );
    newer_part = received_value.mid( c_knownValueBytes );
  }

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << version << static_cast<quint8>( addMode ) << static_cast<quint16>( std::clamp( removeAfterDays, 0, c_maxRemoveAfterDays ) );
  bytes.append( newer_part );
  return bytes;
}

GroupRules GroupRules::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok )
    *ok = false;

  quint8 version = 0;
  quint8 add_mode = 0;
  quint16 remove_after_days = 0;
  if( !readValue( bytes, version, add_mode, remove_after_days ) )
    return GroupRules();

  GroupRules rules;
  rules.addMode = add_mode < static_cast<quint8>( AddMode::NumAddModes ) ? static_cast<AddMode>( add_mode ) : AddMode::Off;
  rules.removeAfterDays = std::min( static_cast<int>( remove_after_days ), c_maxRemoveAfterDays );
  if( ok )
    *ok = true;
  return rules;
}

QString GroupRules::addModeName( AddMode mode )
{
  switch( mode )
  {
  case AddMode::Off: return QStringLiteral( "off" );
  case AddMode::ContactsOnline: return QStringLiteral( "contactsOnline" );
  case AddMode::AllContacts: return QStringLiteral( "allContacts" );
  case AddMode::NumAddModes: break;
  }
  return QStringLiteral( "off" );
}

GroupRules::AddMode GroupRules::addModeFromName( const QString& name, bool* ok )
{
  for( int value = 0; value < static_cast<int>( AddMode::NumAddModes ); ++value )
  {
    if( name == addModeName( static_cast<AddMode>( value ) ) )
    {
      if( ok )
        *ok = true;
      return static_cast<AddMode>( value );
    }
  }
  if( ok )
    *ok = false;
  return AddMode::Off;
}
