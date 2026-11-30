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

#include "LegacySavedChatsReader.h"

#include <QFile>
#include <QFileInfo>
#include <QStringDecoder>
#include <QtEndian>

#include <optional>

namespace
{

/** Old `Settings` version from which saved strings are base64 (`simpleEncrypt()`); older ones used a XOR with this key. */
constexpr int c_firstBase64SettingsVersion = 5;
constexpr char c_oldXorKey = 'k';

constexpr quint32 c_nullStringLength = 0xFFFFFFFFu;

/** @brief A big-endian `quint32` at position, which moves past it; nullopt when fewer than four bytes are left. */
std::optional<quint32> readUInt32( const QByteArray& bytes, qsizetype& position )
{
  if( bytes.size() - position < 4 )
    return std::nullopt;
  const quint32 value = qFromBigEndian<quint32>( bytes.constData() + position );
  position += 4;
  return value;
}

/** @brief A `QString` as QDataStream writes it, at position; nullopt when its length is odd or runs past the end, checked before anything is decoded. */
std::optional<QString> readString( const QByteArray& bytes, qsizetype& position )
{
  const std::optional<quint32> length = readUInt32( bytes, position );
  if( !length )
    return std::nullopt;
  if( *length == c_nullStringLength )
    return QString();
  if( ( *length % 2 ) != 0 || static_cast<qint64>( *length ) > bytes.size() - position )
    return std::nullopt;

  QStringDecoder decoder( QStringDecoder::Utf16BE );
  QString text = decoder( QByteArrayView( bytes.constData() + position, static_cast<qsizetype>( *length ) ) );
  position += static_cast<qsizetype>( *length );
  return text;
}

QList<LegacySavedChat> refuse( bool* ok, QString* error, const QString& reason )
{
  if( ok )
    *ok = false;
  if( error )
    *error = reason;
  return {};
}

} // namespace

QString LegacySavedChatsReader::chooseFile( const QString& saved_chats_path, const QString& backup_path )
{
  const QFileInfo saved_info( saved_chats_path );
  const QFileInfo backup_info( backup_path );
  const bool saved_exists = !saved_chats_path.isEmpty() && saved_info.isFile();
  const bool backup_exists = !backup_path.isEmpty() && backup_info.isFile();

  if( !backup_exists )
    return saved_exists ? saved_chats_path : QString();
  if( !saved_exists )
    return backup_path;
  if( backup_info.lastModified() > saved_info.lastModified() && backup_info.size() > saved_info.size() )
    return backup_path;
  return saved_chats_path;
}

QString LegacySavedChatsReader::simpleDecrypt( const QString& text, int settings_version )
{
  if( text.isEmpty() )
    return QString();

  if( settings_version < c_firstBase64SettingsVersion )
  {
    // The old XOR, character by character through Latin-1, as the old client did it.
    QString decoded;
    decoded.reserve( text.size() );
    for( const QChar c : text )
      decoded += QChar( static_cast<uchar>( c.toLatin1() ^ c_oldXorKey ) );
    return decoded;
  }

  return QString::fromUtf8( QByteArray::fromBase64( text.toLatin1() ) );
}

QList<LegacySavedChat> LegacySavedChatsReader::fromBytes( const QByteArray& bytes, int settings_version, bool* ok, QString* error )
{
  qsizetype position = 0;

  const std::optional<quint32> header_size = readUInt32( bytes, position );
  if( !header_size || *header_size < 3 || *header_size > c_maxHeaderFields )
    return refuse( ok, error, QStringLiteral( "not a BeeBEEP 5.x saved chats file (header)" ) );

  QStringList header;
  for( quint32 i = 0; i < *header_size; ++i )
  {
    const std::optional<QString> field = readString( bytes, position );
    if( !field )
      return refuse( ok, error, QStringLiteral( "truncated saved chats file (header)" ) );
    header.append( *field );
  }

  // The old reader asked only that the third field be the protocol number.
  bool protocol_ok = false;
  header.at( 2 ).toInt( &protocol_ok );
  if( !protocol_ok || header.at( 0 ).isEmpty() )
    return refuse( ok, error, QStringLiteral( "not a BeeBEEP 5.x saved chats file (header)" ) );

  const std::optional<quint32> raw_count = readUInt32( bytes, position );
  if( !raw_count )
    return refuse( ok, error, QStringLiteral( "truncated saved chats file (chat count)" ) );
  const qint32 chat_count = static_cast<qint32>( *raw_count );
  if( chat_count < 0 || chat_count > c_maxChats )
    return refuse( ok, error, QStringLiteral( "not a BeeBEEP 5.x saved chats file (chat count %1)" ).arg( chat_count ) );

  QList<LegacySavedChat> chats;
  for( qint32 i = 0; i < chat_count; ++i )
  {
    const std::optional<QString> encoded_key = readString( bytes, position );
    const std::optional<QString> encoded_text = encoded_key ? readString( bytes, position ) : std::nullopt;
    if( !encoded_key || !encoded_text )
      return refuse( ok, error, QStringLiteral( "truncated saved chats file (chat %1 of %2)" ).arg( i + 1 ).arg( chat_count ) );

    LegacySavedChat chat;
    chat.key = simpleDecrypt( *encoded_key, settings_version );
    chat.text = simpleDecrypt( *encoded_text, settings_version );
    // The old reader skipped an empty chat the same way.
    if( chat.key.isEmpty() || chat.text.simplified().isEmpty() )
      continue;
    chats.append( chat );
  }

  if( ok )
    *ok = true;
  if( error )
    error->clear();
  return chats;
}

QList<LegacySavedChat> LegacySavedChatsReader::read( const QString& file_path, int settings_version, bool* ok, QString* error )
{
  QFile file( file_path );
  if( !file.open( QIODevice::ReadOnly ) )
    return refuse( ok, error, QStringLiteral( "cannot open %1" ).arg( file_path ) );
  if( file.size() > c_maxFileBytes )
    return refuse( ok, error, QStringLiteral( "%1 is larger than %2 bytes" ).arg( file_path ).arg( c_maxFileBytes ) );

  const QByteArray bytes = file.readAll();
  return fromBytes( bytes, settings_version, ok, error );
}
