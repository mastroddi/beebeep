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



#include "CompactAnnouncementPayload.h"
#include "SigningIdentity.h"
#include "SigningLabels.h"

#include <QDataStream>
#include <QIODevice>
#include <QtEndian>

namespace
{

/** Format revision: fields are only ever appended. */
constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_oldestReadableVersion = 1;

constexpr qsizetype c_signatureSize = 64;

[[nodiscard]] QByteArray bigEndian32( quint32 value )
{
  QByteArray bytes( 4, '\0' );
  qToBigEndian( value, bytes.data() );
  return bytes;
}

} // anonymous namespace

CompactAnnouncementPayload::CompactAnnouncementPayload( const QUuid& uuid, quint16 valid_secs, quint8 role, const QString& name, const QString& text )
  : m_uuid( uuid )
  , m_validSecs( valid_secs )
  , m_role( role )
  , m_name( name )
  , m_text( text )
{
}

QByteArray CompactAnnouncementPayload::authorisedBytes( const QByteArray& venue_public_key ) const
{
  const QByteArray name = m_name.toUtf8();
  QByteArray bytes = venue_public_key;
  bytes.append( static_cast<char>( name.size() ) );
  bytes.append( name );
  bytes.append( bigEndian32( m_expiryAtSecs ) );
  bytes.append( bigEndian32( m_serial ) );
  return bytes;
}

bool CompactAnnouncementPayload::authorise( const SigningIdentity& announcer, const QByteArray& venue_public_key, quint32 expiry_at_secs, quint32 serial )
{
  if( !announcer.isValid() || venue_public_key.isEmpty() || m_name.toUtf8().size() > c_maxNameBytes )
    return false;
  m_expiryAtSecs = expiry_at_secs;
  m_serial = serial;
  QByteArray signature;
  if( !announcer.sign( SigningLabels::c_announcerAuthorisation, authorisedBytes( venue_public_key ), signature ) || signature.size() != c_signatureSize )
  {
    m_authorisation.clear();
    return false;
  }
  m_authorisation = signature;
  return true;
}

void CompactAnnouncementPayload::setAuthorisation( quint32 expiry_at_secs, quint32 serial, const QByteArray& signature )
{
  m_expiryAtSecs = expiry_at_secs;
  m_serial = serial;
  m_authorisation = signature;
}

bool CompactAnnouncementPayload::isAuthorisedBy( const QByteArray& announcer_public_key, const QByteArray& venue_public_key ) const
{
  if( m_authorisation.size() != c_signatureSize || venue_public_key.isEmpty() )
    return false;
  return SigningIdentity::verify( announcer_public_key, SigningLabels::c_announcerAuthorisation, authorisedBytes( venue_public_key ), m_authorisation );
}

QByteArray CompactAnnouncementPayload::toByteArray() const
{
  const QByteArray name = m_name.toUtf8();
  const QByteArray text = m_text.toUtf8();
  if( m_uuid.isNull() || name.size() > c_maxNameBytes || text.size() > c_maxTextBytes || m_authorisation.size() != c_signatureSize )
    return QByteArray();

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << c_formatVersion;
  const QByteArray uuid = m_uuid.toRfc4122();
  stream.writeRawData( uuid.constData(), static_cast<int>( uuid.size() ) );
  stream << m_validSecs << m_role << static_cast<quint8>( name.size() );
  stream.writeRawData( name.constData(), static_cast<int>( name.size() ) );
  stream << static_cast<quint16>( text.size() );
  stream.writeRawData( text.constData(), static_cast<int>( text.size() ) );
  stream << m_expiryAtSecs << m_serial;
  stream.writeRawData( m_authorisation.constData(), static_cast<int>( m_authorisation.size() ) );
  return bytes;
}

CompactAnnouncementPayload CompactAnnouncementPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  QByteArray uuid( 16, Qt::Uninitialized );
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion || stream.readRawData( uuid.data(), 16 ) != 16 )
    return CompactAnnouncementPayload();

  CompactAnnouncementPayload payload;
  payload.m_uuid = QUuid::fromRfc4122( uuid );
  quint8 name_length = 0;
  stream >> payload.m_validSecs >> payload.m_role >> name_length;
  QByteArray name( name_length, Qt::Uninitialized );
  if( stream.status() != QDataStream::Ok || stream.readRawData( name.data(), name_length ) != name_length )
    return CompactAnnouncementPayload();
  payload.m_name = QString::fromUtf8( name );
  quint16 text_length = 0;
  stream >> text_length;
  QByteArray text( text_length, Qt::Uninitialized );
  if( stream.status() != QDataStream::Ok || stream.readRawData( text.data(), text_length ) != text_length )
    return CompactAnnouncementPayload();
  payload.m_text = QString::fromUtf8( text );
  stream >> payload.m_expiryAtSecs >> payload.m_serial;
  QByteArray signature( c_signatureSize, Qt::Uninitialized );
  if( stream.status() != QDataStream::Ok || stream.readRawData( signature.data(), static_cast<int>( c_signatureSize ) ) != c_signatureSize )
    return CompactAnnouncementPayload();
  payload.m_authorisation = signature;

  if( ok != nullptr )
    *ok = true;
  return payload;
}
