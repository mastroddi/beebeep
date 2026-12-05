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


#include "CircleList.h"

#include <QByteArray>
#include <QDataStream>

#include <algorithm>

namespace
{

/** @brief The count before the names, and each name's length before its bytes. */
constexpr int c_countBytes = 2;
constexpr int c_lengthBytes = 2;

} // anonymous namespace

QStringList CircleList::texts() const
{
  QStringList result;
  result.reserve( m_names.size() );
  for( const CircleName& name : m_names )
    result.append( name.text() );
  return result;
}

CircleRefusal CircleList::add( const QString& text )
{
  const CircleRefusal refusal = check( text );
  if( refusal == CircleRefusal::None )
    m_names.append( CircleName::fromText( text ) );
  return refusal;
}

CircleRefusal CircleList::check( const QString& text ) const
{
  CircleRefusal refusal = CircleRefusal::None;
  const CircleName name = CircleName::fromText( text, &refusal );
  if( refusal != CircleRefusal::None )
    return refusal;
  if( m_names.contains( name ) )
    return CircleRefusal::AlreadyListed;
  if( wireSize() + c_lengthBytes + name.text().toUtf8().size() > c_maxWireBytes )
    return CircleRefusal::ListFull;
  return CircleRefusal::None;
}

CircleRefusal CircleList::checkNew( const QString& text ) const
{
  const CircleRefusal refusal = check( text );
  if( refusal != CircleRefusal::None )
    return refusal;
  return m_names.size() >= c_maxCount ? CircleRefusal::ListFull : CircleRefusal::None;
}

CircleRefusal CircleList::addNew( const QString& text )
{
  const CircleRefusal refusal = checkNew( text );
  if( refusal == CircleRefusal::None )
    m_names.append( CircleName::fromText( text ) );
  return refusal;
}

CircleList CircleList::announced() const
{
  CircleList first;
  first.m_names = m_names.mid( 0, c_maxCount );
  return first;
}

bool CircleList::remove( const QString& text )
{
  const QString key = CircleName::keyOf( text );
  return m_names.removeIf( [&key]( const CircleName& name ) { return name.key() == key; } ) > 0;
}

bool CircleList::contains( const QString& text ) const
{
  const QString key = CircleName::keyOf( text );
  return std::ranges::any_of( m_names, [&key]( const CircleName& name ) { return name.key() == key; } );
}

bool CircleList::shares( const CircleList& other ) const
{
  return std::ranges::any_of( m_names, [&other]( const CircleName& name ) { return other.m_names.contains( name ); } );
}

CircleList CircleList::sharedWith( const CircleList& other ) const
{
  CircleList shared;
  for( const CircleName& name : m_names )
  {
    if( other.m_names.contains( name ) )
      shared.m_names.append( name );
  }
  return shared;
}

int CircleList::wireSize() const
{
  int size = c_countBytes;
  for( const CircleName& name : m_names )
    size += c_lengthBytes + static_cast<int>( name.text().toUtf8().size() );
  return size;
}

void CircleList::writeTo( QDataStream& stream ) const
{
  stream << static_cast<quint16>( m_names.size() );
  for( const CircleName& name : m_names )
  {
    const QByteArray bytes = name.text().toUtf8();
    stream << static_cast<quint16>( bytes.size() );
    stream.writeRawData( bytes.constData(), static_cast<int>( bytes.size() ) );
  }
}

CircleList CircleList::readFrom( QDataStream& stream, bool* ignored )
{
  if( ignored != nullptr )
    *ignored = false;

  quint16 count = 0;
  stream >> count;
  qint64 wire_size = c_countBytes;
  QList<QByteArray> raw_names;
  for( quint16 i = 0; i < count && stream.status() == QDataStream::Ok; ++i )
  {
    quint16 length = 0;
    stream >> length;
    wire_size += c_lengthBytes + length;
    if( wire_size > c_maxWireBytes )
    {
      // Read whole, kept no further: the list is ignored below.
      if( stream.skipRawData( length ) != length )
        stream.setStatus( QDataStream::ReadPastEnd );
      continue;
    }
    QByteArray bytes( length, Qt::Uninitialized );
    if( stream.readRawData( bytes.data(), length ) != length )
      stream.setStatus( QDataStream::ReadPastEnd );
    raw_names.append( bytes );
  }

  if( stream.status() != QDataStream::Ok )
    return CircleList();

  if( wire_size > c_maxWireBytes )
  {
    if( ignored != nullptr )
      *ignored = true;
    return CircleList();
  }

  // Peer data: a name the rules refuse, or one already read, is skipped;
  // the bound above already keeps the list within what add() allows.
  CircleList list;
  for( const QByteArray& bytes : raw_names )
  {
    CircleRefusal refusal = CircleRefusal::None;
    const CircleName name = CircleName::fromText( QString::fromUtf8( bytes ), &refusal );
    if( refusal == CircleRefusal::None && !list.m_names.contains( name ) )
      list.m_names.append( name );
  }
  return list;
}

bool CircleList::operator==( const CircleList& other ) const noexcept
{
  return m_names == other.m_names;
}
