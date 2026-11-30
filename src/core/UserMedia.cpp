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
///////////////////////////////////////////////////////////////////////

#include "UserMedia.h"
#include "Log.h"

#include <QCryptographicHash>
#include <QFile>

#include <atomic>

UserMedia::UserMedia( const PhotoPayload& photo, const QByteArray& hash )
 : m_hash( hash ), m_timestamp( QDateTime::currentDateTimeUtc() ), m_payload( photo )
{
  if( m_hash.isEmpty() )
    m_hash = computeHashOfBytes( photo.png );
}

UserMedia UserMedia::fromPeerPhoto( const QByteArray& png, const QByteArray& carried_hash )
{
  UserMedia media( PhotoPayload{ png } );
  if( !carried_hash.isEmpty() && carried_hash != media.m_hash )
  {
    static std::atomic_flag warned = ATOMIC_FLAG_INIT;
    if( !warned.test_and_set() )
      qCWarning( lcNetwork ) << "UserMedia: a peer's picture came with a hash that is not its own -- computed from its bytes instead; further ones at debug level";
    else
      qCDebug( lcNetwork ) << "UserMedia: a peer's picture came with a hash that is not its own";
  }
  return media;
}

UserMedia::UserMedia( const VideoPayload& video, const QByteArray& hash )
 : m_hash( hash ), m_timestamp( QDateTime::currentDateTimeUtc() ), m_payload( video )
{
  if( m_hash.isEmpty() )
    m_hash = computeHashOfFile( video.filePath );
}

UserMedia::UserMedia( const VoicePayload& voice, const QByteArray& hash )
 : m_hash( hash ), m_timestamp( QDateTime::currentDateTimeUtc() ), m_payload( voice )
{
  if( m_hash.isEmpty() )
    m_hash = computeHashOfFile( voice.filePath );
}

UserMedia::Type UserMedia::type() const
{
  return std::visit(
    overloaded{
      []( const PhotoPayload& ) { return Type::Photo; },
      []( const VideoPayload& ) { return Type::Video; },
      []( const VoicePayload& ) { return Type::Voice; }
    },
    m_payload
  );
}

QByteArray UserMedia::thumbnailPng() const
{
  return std::visit(
    overloaded{
      []( const PhotoPayload& p ) { return p.png; },
      []( const VideoPayload& v ) { return v.thumbnailPng; },
      []( const VoicePayload& )   { return QByteArray(); }
    },
    m_payload
  );
}

QByteArray UserMedia::computeHashOfBytes( const QByteArray& bytes )
{
  if( bytes.isEmpty() )
    return QByteArray();

  return QCryptographicHash::hash( bytes, QCryptographicHash::Sha256 );
}

QByteArray UserMedia::computeHashOfFile( const QString& filePath )
{
  if( filePath.isEmpty() )
    return QByteArray();

  QFile file( filePath );
  if( !file.open( QIODevice::ReadOnly ) )
    return QByteArray();

  QCryptographicHash hasher( QCryptographicHash::Sha256 );
  if( hasher.addData( &file ) )
    return hasher.result();

  return QByteArray();
}
