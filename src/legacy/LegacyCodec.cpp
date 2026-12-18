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

#include "LegacyCodec.h"
#include "CircleName.h"

#include <QCryptographicHash>
#include <QLatin1StringView>
#include <QRandomGenerator>
#include <QTimeZone>
#include <QUuid>
#include <QVersionNumber>

#include <array>
#include <utility>

namespace
{

/** The old `Protocol::messageHeader()` table, in its order. */
constexpr std::array<std::pair<LegacyMessage::Type, QLatin1StringView>, 19> c_headers = { {
  { LegacyMessage::Type::Beep, QLatin1StringView( "BEE-BEEP" ) },
  { LegacyMessage::Type::Ping, QLatin1StringView( "BEE-PING" ) },
  { LegacyMessage::Type::Pong, QLatin1StringView( "BEE-PONG" ) },
  { LegacyMessage::Type::Chat, QLatin1StringView( "BEE-CHAT" ) },
  { LegacyMessage::Type::Received, QLatin1StringView( "BEE-RECV" ) },
  { LegacyMessage::Type::Read, QLatin1StringView( "BEE-READ" ) },
  { LegacyMessage::Type::Hello, QLatin1StringView( "BEE-CIAO" ) },
  { LegacyMessage::Type::System, QLatin1StringView( "BEE-SYST" ) },
  { LegacyMessage::Type::User, QLatin1StringView( "BEE-USER" ) },
  { LegacyMessage::Type::File, QLatin1StringView( "BEE-FILE" ) },
  { LegacyMessage::Type::Share, QLatin1StringView( "BEE-FSHR" ) },
  { LegacyMessage::Type::Group, QLatin1StringView( "BEE-GROU" ) },
  { LegacyMessage::Type::Folder, QLatin1StringView( "BEE-FOLD" ) },
  { LegacyMessage::Type::Hive, QLatin1StringView( "BEE-HIVE" ) },
  { LegacyMessage::Type::ShareBox, QLatin1StringView( "BEE-SBOX" ) },
  { LegacyMessage::Type::ShareDesktop, QLatin1StringView( "BEE-DESK" ) },
  { LegacyMessage::Type::Buzz, QLatin1StringView( "BEE-BUZZ" ) },
  { LegacyMessage::Type::Test, QLatin1StringView( "BEE-TEST" ) },
  { LegacyMessage::Type::Help, QLatin1StringView( "BEE-HELP" ) }
} };

/** The old built-in password used when none is configured (old `Settings::setPassword()`). */
constexpr QLatin1StringView c_defaultPassword( "*6475*" );

/** What the old settings store when the user keeps the default password. */
constexpr QLatin1StringView c_defaultPasswordPlaceholder( "*" );

/** How the old Hello joins its workgroups in one field (old `Protocol::helloMessage()` and `workgroupsFromHelloMessage()`). */
constexpr QLatin1StringView c_workgroupSeparator( ", " );

constexpr int c_minimumMessageFields = 7;
constexpr int c_minimumHelloSubFields = 4;
constexpr int c_onlineStatus = 1;

// File transfer
constexpr int c_minimumFileSubFields = 4;
constexpr int c_minimumConfirmationSubFields = 3;
constexpr int c_contentSha256HexSize = 64;
constexpr int c_filePasswordBytes = 20;
constexpr QLatin1StringView c_fileHashDateFormat( "dd.MM.yyyy-hh:mm:ss" );
constexpr QLatin1StringView c_receivedFileIdentityPrefix( "legacy-received-file:" );
constexpr QLatin1StringView c_confirmationContinue( "1" );
constexpr QLatin1StringView c_confirmationPause( "2" );
constexpr QLatin1StringView c_confirmationEnd( " " );
constexpr QLatin1StringView c_defaultChatName( "* BeeBEEP Chat *" );

// The first BeeBEEP 6 (a new generation: protocol c_bridgeProtocolVersion or above)
// and the first that speaks today's native protocol; a native protocol break
// raises the second, and every 6.x below it becomes an old generation.
const QVersionNumber c_firstNewGenerationVersion( 5, 99, 0 );
const QVersionNumber c_firstCurrentNativeVersion( 5, 99, 2 );
/** Mixed into a pre-native peer's uuid-shaped hash, so the old-generation hash made of it names nobody else. */
constexpr QLatin1StringView c_preNativeHashPrefix( "beebeep-pre-native-user:" );

QString sha256Hex( const QString& text )
{
  return QString::fromLatin1( QCryptographicHash::hash( text.toUtf8(), QCryptographicHash::Sha256 ).toHex() );
}

} // namespace

namespace LegacyCodec
{

QString headerForType( LegacyMessage::Type type )
{
  for( const auto& [header_type, header] : c_headers )
  {
    if( header_type == type )
      return QString( header );
  }
  return QString();
}

bool isKnownToProtocol( LegacyMessage::Type type, quint64 protocol_version ) noexcept
{
  switch( type )
  {
  case LegacyMessage::Type::Received: return protocol_version >= c_receivedProtocolVersion;
  case LegacyMessage::Type::Help:     return protocol_version >= c_helpProtocolVersion;
  default:                            return true;
  }
}

LegacyMessage::Type typeForHeader( const QString& header )
{
  for( const auto& [header_type, header_text] : c_headers )
  {
    if( header == header_text )
      return header_type;
  }
  return LegacyMessage::Type::Undefined;
}

QByteArray encode( const LegacyMessage& message )
{
  const QString header = headerForType( message.type );
  if( header.isEmpty() )
    return QByteArray();

  const QDateTime timestamp = message.timestamp.isValid() ? message.timestamp : QDateTime::currentDateTimeUtc();

  QStringList sl;
  sl << header;
  sl << QString::number( message.id );
  sl << QString::number( message.text.size() );
  sl << QString::number( message.flags );
  sl << message.data;
  sl << timestamp.toUTC().toString( Qt::ISODate );
  sl << message.text;
  QByteArray byte_array = sl.join( c_fieldSeparator ).toUtf8();
  while( byte_array.size() % c_blockSize )
    byte_array.append( ' ' );
  return byte_array;
}

LegacyMessage decode( const QByteArray& bytes, bool* ok )
{
  if( ok )
    *ok = false;

  QStringList sl = QString::fromUtf8( bytes ).split( c_fieldSeparator, Qt::KeepEmptyParts );
  if( sl.size() < c_minimumMessageFields )
    return LegacyMessage();

  LegacyMessage m;
  m.type = typeForHeader( sl.takeFirst() );
  if( m.type == LegacyMessage::Type::Undefined )
    return LegacyMessage();

  bool field_ok = false;
  m.id = sl.takeFirst().toULongLong( &field_ok );
  if( !field_ok || m.id == 0 )
    return LegacyMessage();

  const int text_size = sl.takeFirst().toInt( &field_ok );
  if( !field_ok || text_size < 0 )
    return LegacyMessage();

  m.flags = sl.takeFirst().toUInt( &field_ok );
  if( !field_ok )
    return LegacyMessage();

  m.data = sl.takeFirst();

  QDateTime timestamp = QDateTime::fromString( sl.takeFirst(), Qt::ISODate );
  if( !timestamp.isValid() )
    return LegacyMessage();
  // The old sender always writes UTC with a trailing "Z"; a bare wall-clock
  // time is read as UTC too, as the old receiver does.
  if( timestamp.timeSpec() == Qt::LocalTime )
    timestamp.setTimeZone( QTimeZone::UTC );
  m.timestamp = timestamp.toUTC();

  // The text is everything left, separators included.
  m.text = sl.join( c_fieldSeparator );
  if( m.text.size() > text_size )
    m.text.truncate( text_size );

  if( ok )
    *ok = true;
  return m;
}

QString joinSubFields( const QStringList& sub_fields )
{
  return sub_fields.join( c_subFieldSeparator );
}

QStringList splitSubFields( const QString& value )
{
  return value.split( c_subFieldSeparator, Qt::KeepEmptyParts );
}

bool isPreNativeVersion( const QString& app_version )
{
  const QVersionNumber version = QVersionNumber::fromString( app_version );
  return version >= c_firstNewGenerationVersion && version < c_firstCurrentNativeVersion;
}

bool isPreNativeNewGeneration( const LegacyHello& hello )
{
  return hello.protocolVersion >= c_bridgeProtocolVersion && isPreNativeVersion( hello.appVersion );
}

LegacyHello asOldGenerationHello( const LegacyHello& hello )
{
  LegacyHello old_generation = hello;
  const QString hash = hello.userHash.trimmed();
  if( !QUuid::fromString( hash ).isNull() )
    old_generation.userHash = sha256Hex( c_preNativeHashPrefix + hash.toLower() );
  return old_generation;
}

QString passwordHash( const QString& nickname, const QString& password )
{
  const QString effective_password = password.isEmpty() || password == c_defaultPasswordPlaceholder ? QString( c_defaultPassword ) : password;
  const QByteArray password_hex = QCryptographicHash::hash( effective_password.toUtf8(), QCryptographicHash::Sha1 ).toHex();
  return QString::fromLatin1( QCryptographicHash::hash( nickname.toUtf8() + password_hex, QCryptographicHash::Sha1 ).toHex() );
}

LegacyMessage helloMessage( const LegacyHello& hello )
{
  QStringList data_list;
  data_list << QString::number( hello.listenerPort );
  data_list << hello.nickname;
  data_list << QString::number( hello.status );
  data_list << hello.statusDescription;
  data_list << hello.accountName;
  data_list << hello.publicKey;
  data_list << hello.appVersion;
  data_list << hello.userHash;
  data_list << hello.color;
  data_list << hello.workgroups;
  data_list << hello.qtVersion;
  data_list << QString::number( hello.datastreamVersion );
  data_list << hello.statusChangedIn;
  data_list << hello.domainName;
  data_list << hello.hostName;

  LegacyMessage m;
  m.type = LegacyMessage::Type::Hello;
  m.id = hello.protocolVersion;
  m.text = joinSubFields( data_list );
  m.data = hello.passwordHash;
  if( hello.encryptionDisabled )
    m.addFlag( LegacyMessage::Flag::EncryptionDisabled );
  if( hello.compressed )
    m.addFlag( LegacyMessage::Flag::Compressed );
  m.timestamp = QDateTime::currentDateTimeUtc();
  return m;
}

LegacyHello helloFromMessage( const LegacyMessage& message, bool* ok )
{
  if( ok )
    *ok = false;

  if( message.type != LegacyMessage::Type::Hello )
    return LegacyHello();

  QStringList sl = splitSubFields( message.text );
  if( sl.size() < c_minimumHelloSubFields )
    return LegacyHello();

  bool field_ok = false;
  const int listener_port = sl.takeFirst().toInt( &field_ok );
  if( !field_ok || listener_port <= 0 || listener_port > 65535 )
    return LegacyHello();

  LegacyHello hello;
  hello.protocolVersion = message.id;
  hello.passwordHash = message.data;
  hello.encryptionDisabled = message.hasFlag( LegacyMessage::Flag::EncryptionDisabled );
  hello.compressed = message.hasFlag( LegacyMessage::Flag::Compressed );
  hello.listenerPort = static_cast<quint16>( listener_port );
  hello.nickname = sl.takeFirst();

  hello.status = sl.takeFirst().toInt( &field_ok );
  if( !field_ok )
    hello.status = c_onlineStatus;

  hello.statusDescription = sl.takeFirst();

  // Every sub-field from here on is optional, exactly as the old parser reads it.
  auto take_next = [&sl]() { return sl.isEmpty() ? QString() : sl.takeFirst(); };
  hello.accountName = take_next();
  hello.publicKey = take_next();
  hello.appVersion = take_next();
  hello.userHash = take_next();
  hello.color = take_next();
  hello.workgroups = take_next();
  hello.qtVersion = take_next();
  hello.datastreamVersion = take_next().toInt( &field_ok );
  if( !field_ok )
    hello.datastreamVersion = 0;
  hello.statusChangedIn = take_next();
  hello.domainName = take_next();
  hello.hostName = take_next();

  if( ok )
    *ok = true;
  return hello;
}

QString workgroupsFromCircles( const CircleList& circles )
{
  return circles.texts().join( c_workgroupSeparator );
}

CircleList circlesFromWorkgroups( const QString& workgroups )
{
  CircleList circles;
  for( const QString& workgroup : workgroups.split( c_workgroupSeparator, Qt::SkipEmptyParts ) )
  {
    CircleRefusal refusal = CircleRefusal::None;
    const CircleName fitted = CircleName::fitted( workgroup, &refusal );
    if( refusal == CircleRefusal::None )
      static_cast<void>( circles.add( fitted.text() ) ); // a repeat, or past the list's room: skipped
  }
  return circles;
}

QByteArray beepDatagram( quint16 listener_port, const QString& destination )
{
  // The old Protocol::broadcastMessage().
  LegacyMessage m;
  m.type = LegacyMessage::Type::Beep;
  m.id = LegacyMessage::c_idBeep;
  m.text = QString::number( listener_port );
  m.data = destination;
  m.timestamp = QDateTime::currentDateTimeUtc();
  return encode( m );
}

bool listenerPortFromBeepDatagram( const QByteArray& datagram, quint16& listener_port )
{
  bool ok = false;
  const LegacyMessage m = decode( datagram, &ok );
  if( !ok || m.type != LegacyMessage::Type::Beep )
    return false;

  const uint port = m.text.toUInt( &ok );
  if( !ok || port == 0 || port > 65535 )
    return false;

  listener_port = static_cast<quint16>( port );
  return true;
}

LegacyMessage fileMessage( const LegacyFileInfo& info, quint64 id, bool refused )
{
  QStringList sl;
  sl << QString::number( info.hostPort );
  sl << QString::number( info.size );
  sl << QString::number( info.id );
  sl << QString::fromUtf8( info.password );
  sl << info.fileHash;
  sl << info.shareFolder;
  sl << ( info.isInShareBox ? QStringLiteral( "1" ) : QStringLiteral( "0" ) );
  sl << info.chatPrivateId;
  sl << ( info.lastModified.isValid() ? info.lastModified.toUTC().toString( Qt::ISODate ) : QString() );
  sl << info.mimeType;
  sl << QString::number( static_cast<int>( info.contentType ) );
  sl << QString::number( info.startingPosition );
  sl << QString::number( info.durationMs );
  if( !info.contentSha256.isEmpty() )
    sl << QString::fromLatin1( info.contentSha256.toHex() );

  LegacyMessage m;
  m.type = LegacyMessage::Type::File;
  m.id = id;
  m.text = info.fileName;
  m.data = joinSubFields( sl );
  m.addFlag( LegacyMessage::Flag::Private );
  if( info.isVoiceMessage() )
    m.addFlag( LegacyMessage::Flag::VoiceMessage );
  if( refused )
    m.addFlag( LegacyMessage::Flag::Refused );
  m.timestamp = QDateTime::currentDateTimeUtc();
  return m;
}

LegacyFileInfo fileInfoFromMessage( const LegacyMessage& message, bool* ok )
{
  if( ok )
    *ok = false;

  if( message.type != LegacyMessage::Type::File )
    return LegacyFileInfo();

  QStringList sl = splitSubFields( message.data );
  if( sl.size() < c_minimumFileSubFields )
    return LegacyFileInfo();

  LegacyFileInfo info;
  info.fileName = message.text;

  bool field_ok = false;
  const uint host_port = sl.takeFirst().toUInt( &field_ok );
  if( field_ok && host_port <= 65535 )
    info.hostPort = static_cast<quint16>( host_port );

  info.size = sl.takeFirst().toLongLong( &field_ok );
  if( !field_ok || info.size < 0 )
    info.size = 0;

  info.id = sl.takeFirst().toULongLong( &field_ok );
  if( !field_ok )
    info.id = 0;

  info.password = sl.takeFirst().toUtf8();

  // Every sub-field from here on is optional, exactly as the old parser reads it.
  auto take_next = [&sl]() { return sl.isEmpty() ? QString() : sl.takeFirst(); };
  info.fileHash = take_next();
  if( info.fileHash.isEmpty() )
    info.fileHash = legacyFileHashTmp( info.id, info.fileName, info.size );
  info.shareFolder = take_next();
  info.isInShareBox = take_next() == QStringLiteral( "1" );
  info.chatPrivateId = take_next();

  const QString last_modified_text = take_next();
  if( !last_modified_text.isEmpty() )
  {
    QDateTime last_modified = QDateTime::fromString( last_modified_text, Qt::ISODate );
    if( last_modified.isValid() )
    {
      if( last_modified.timeSpec() == Qt::LocalTime )
        last_modified.setTimeZone( QTimeZone::UTC );
      info.lastModified = last_modified.toUTC();
    }
  }

  info.mimeType = take_next();

  const int content_type = take_next().toInt( &field_ok );
  if( field_ok && content_type >= 0 && content_type < static_cast<int>( LegacyFileInfo::ContentType::NumContentTypes ) )
    info.contentType = static_cast<LegacyFileInfo::ContentType>( content_type );

  const qint64 starting_position = take_next().toLongLong( &field_ok );
  if( field_ok && starting_position > 0 )
    info.startingPosition = qMin( starting_position, info.size );

  const qint64 duration_ms = take_next().toLongLong( &field_ok );
  info.durationMs = field_ok && duration_ms > 0 ? duration_ms : -1;

  const QString content_sha256_hex = take_next();
  if( content_sha256_hex.size() == c_contentSha256HexSize )
  {
    const QByteArray content_sha256 = QByteArray::fromHex( content_sha256_hex.toLatin1() );
    if( content_sha256.size() == c_contentSha256HexSize / 2 )
      info.contentSha256 = content_sha256;
  }

  // 5.9.1 sends this only in a Refused, and only to a new-generation peer; 5.8.6
  // sends nothing here. Anything we do not recognise is left empty and read as
  // the user's own refusal, exactly like a missing field.
  const QString refuse_reason = take_next();
  if( refuse_reason == c_refuseReasonUser || refuse_reason == c_refuseReasonPolicy )
    info.refuseReason = refuse_reason;

  if( !info.isValid() )
    return LegacyFileInfo();

  if( ok )
    *ok = true;
  return info;
}

QByteArray bytesArrivedConfirmation( qint64 bytes_arrived, qint64 total_bytes_arrived, bool pausing )
{
  QStringList sl;
  sl << QString::number( bytes_arrived );
  sl << QString::number( total_bytes_arrived );
  sl << ( pausing ? QString( c_confirmationPause ) : QString( c_confirmationContinue ) );
  sl << QString( c_confirmationEnd );
  QByteArray frame = joinSubFields( sl ).toUtf8();
  while( frame.size() % c_blockSize )
    frame.append( '0' );
  return frame;
}

bool parseBytesArrivedConfirmation( const QByteArray& frame, qint64* bytes_arrived, qint64* total_bytes_arrived, bool* pausing )
{
  QStringList sl = splitSubFields( QString::fromUtf8( frame.trimmed() ) );
  if( sl.size() < c_minimumConfirmationSubFields )
    return false;

  bool field_ok = false;
  const qint64 arrived = sl.takeFirst().toLongLong( &field_ok );
  if( !field_ok )
    return false;

  const qint64 total = sl.takeFirst().toLongLong( &field_ok );
  const bool total_ok = field_ok;
  const int command = sl.takeFirst().toInt( &field_ok );
  const bool command_ok = field_ok;

  *bytes_arrived = arrived;
  *total_bytes_arrived = total_ok ? total : -1;
  *pausing = command_ok && command == 2;
  return true;
}

QByteArray receivedFileIdentity( const QUuid& peer_uuid, const QString& file_hash )
{
  const QString seed = c_receivedFileIdentityPrefix + peer_uuid.toString( QUuid::WithoutBraces ) + QLatin1Char( ':' ) + file_hash;
  return QCryptographicHash::hash( seed.toUtf8(), QCryptographicHash::Sha256 );
}

QString legacyFileHash( const QString& file_name, qint64 size, const QDateTime& last_modified )
{
  QStringList sl;
  sl << file_name;
  sl << QString::number( size );
  sl << last_modified.toString( c_fileHashDateFormat );
  return sha256Hex( sl.join( QLatin1Char( '-' ) ) );
}

QString legacyFileHashTmp( quint64 id, const QString& file_name, qint64 size )
{
  QStringList sl;
  sl << QString::number( id );
  sl << file_name;
  sl << QString::number( size );
  return sha256Hex( sl.join( QLatin1Char( '-' ) ) );
}

QString defaultChatPrivateId()
{
  return QString::fromLatin1( QCryptographicHash::hash( QByteArray( c_defaultChatName.data(), c_defaultChatName.size() ), QCryptographicHash::Sha1 ).toHex() );
}

QByteArray newFilePassword()
{
  std::array<quint32, c_filePasswordBytes / sizeof( quint32 )> words{};
  QRandomGenerator::system()->fillRange( words.data(), words.size() );
  return QByteArray( reinterpret_cast<const char*>( words.data() ), c_filePasswordBytes ).toHex();
}

} // namespace LegacyCodec
