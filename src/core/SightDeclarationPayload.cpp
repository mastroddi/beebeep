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

#include "SightDeclarationPayload.h"

#include <QDataStream>
#include <QIODevice>

namespace
{
constexpr quint8 c_formatVersion = 1;
} // anonymous namespace

SightDeclarationPayload::SightDeclarationPayload( NodeClass node_class, const QByteArray& salt, const QList<QByteArray>& tokens )
  : m_nodeClass( node_class )
{
  if( salt.size() == c_saltSize )
    m_salt = salt;
  for( const QByteArray& token : tokens )
  {
    if( token.size() == c_tokenSize && m_tokens.size() < c_maxTokens )
      m_tokens.append( token );
  }
}

QByteArray SightDeclarationPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << c_formatVersion << static_cast<quint8>( m_nodeClass );
  stream.writeRawData( m_salt.constData(), c_saltSize );
  stream << static_cast<quint8>( m_tokens.size() );
  for( const QByteArray& token : m_tokens )
    stream.writeRawData( token.constData(), static_cast<int>( token.size() ) );
  return bytes;
}

SightDeclarationPayload SightDeclarationPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  quint8 version = 0;
  quint8 raw_node_class = 0;
  quint8 count = 0;
  SightDeclarationPayload payload;
  stream >> version >> raw_node_class;
  if( stream.readRawData( payload.m_salt.data(), c_saltSize ) != c_saltSize )
    return SightDeclarationPayload();
  stream >> count;
  if( stream.status() != QDataStream::Ok )
    return SightDeclarationPayload();
  // **An unknown class is a Standard one**: a class a later build adds never makes a peer a relay here.
  if( raw_node_class < static_cast<quint8>( NodeClass::NumNodeClasses ) )
    payload.m_nodeClass = static_cast<NodeClass>( raw_node_class );
  for( int index = 0; index < count; ++index )
  {
    QByteArray token( c_tokenSize, Qt::Uninitialized );
    if( stream.readRawData( token.data(), c_tokenSize ) != c_tokenSize )
      return SightDeclarationPayload();
    if( payload.m_tokens.size() < c_maxTokens )
      payload.m_tokens.append( token );
  }
  // Trailing bytes are a later format's fields: ignored.
  if( ok != nullptr )
    *ok = true;
  return payload;
}
