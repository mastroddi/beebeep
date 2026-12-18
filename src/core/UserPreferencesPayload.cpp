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

#include "UserPreferencesPayload.h"
#include "CircleSubjectToken.h"
#include "DeviceName.h"
#include "Log.h"
#include "WireString.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 3; // 2: the subject tokens; 3: the device's name

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

constexpr quint8 c_flagParticipatesInDefaultChat = 0x01;
constexpr quint8 c_flagAcceptsFileTransfers = 0x02;
constexpr quint8 c_flagAcceptsVoiceMessages = 0x04;

/**
 * The capabilities kept, and the most a writer sends: nobody has this many
 * plugins. **Deliberately not a refusal**: a later build with more writes
 * them all; the reader keeps the first ones and reads past the rest, so the
 * fields after the list (the node class, the circles, the app version's
 * neighbours) are never lost with it.
 */
constexpr qint32 c_maxPluginCapabilities = 256;

/** Bound on the readable picture types, both ways: a device's readers list about 20; the writer sends the first 256, the reader keeps the first 256 and reads past the rest, never the payload refused for the count. */
constexpr qint32 c_maxReadableImageTypes = 256;

} // anonymous namespace

UserPreferencesPayload::UserPreferencesPayload( const UserPreferences& preferences, const QString& app_version,
                                                const QString& operating_system )
  : m_preferences( preferences ), m_appVersion( app_version ), m_operatingSystem( operating_system )
{
}

void UserPreferencesPayload::setOsAccount( const QString& account_name, const QString& domain_name )
{
  m_accountName = account_name;
  m_domainName = domain_name;
}

void UserPreferencesPayload::setDeviceName( const QString& device_name )
{
  m_deviceName = device_name;
}

QByteArray UserPreferencesPayload::toByteArray() const
{
  quint8 flags = 0;
  if( m_preferences.participatesInDefaultChat() )
    flags |= c_flagParticipatesInDefaultChat;
  if( m_preferences.acceptsFileTransfers() )
    flags |= c_flagAcceptsFileTransfers;
  if( m_preferences.acceptsVoiceMessages() )
    flags |= c_flagAcceptsVoiceMessages;

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion << flags;
  WireString::writeId( stream, m_appVersion );
  stream << static_cast<quint8>( m_preferences.relayMode() );
  WireString::writeId( stream, m_accountName );
  WireString::writeId( stream, m_domainName );
  const qint32 capability_count = static_cast<qint32>( std::min<qsizetype>( m_preferences.pluginCapabilities().size(), c_maxPluginCapabilities ) );
  stream << capability_count;
  for( const PluginCapability& capability : m_preferences.pluginCapabilities().first( capability_count ) )
  {
    WireString::writeId( stream, capability.pluginId );
    stream << capability.pluginVersion;
  }
  stream << static_cast<quint8>( m_preferences.nodeClass() );
  m_preferences.circles().writeTo( stream );
  WireString::writeId( stream, m_operatingSystem );
  stream << m_preferences.linkCapabilities();
  const qint32 type_count = static_cast<qint32>( std::min<qsizetype>( m_preferences.readableImageTypes().size(), c_maxReadableImageTypes ) );
  stream << type_count;
  for( const QString& mime_type : m_preferences.readableImageTypes().first( type_count ) )
    WireString::writeId( stream, mime_type );
  CircleSubjectToken::writeTo( stream, m_preferences.subjectTokens() );
  WireString::writeId( stream, m_deviceName );

  return bytes;
}

UserPreferencesPayload UserPreferencesPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  if( bytes.size() > c_maxPayloadBytes )
    return UserPreferencesPayload();

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return UserPreferencesPayload();

  quint8 flags = 0;
  quint8 raw_relay_mode = 0;
  stream >> flags;
  const QString app_version = WireString::readId( stream );
  stream >> raw_relay_mode;

  if( stream.status() != QDataStream::Ok )
    return UserPreferencesPayload();
  // A newer peer's relay mode reads as Off (never picked as a next hop): the rest of its preferences stay.
  if( raw_relay_mode >= static_cast<quint8>( UserPreferences::RelayMode::NumRelayModes ) )
    raw_relay_mode = static_cast<quint8>( UserPreferences::RelayMode::Off );

  const QString account_name = WireString::readId( stream );
  const QString domain_name = WireString::readId( stream );
  if( stream.status() != QDataStream::Ok )
    return UserPreferencesPayload();

  QList<PluginCapability> capabilities;
  qint32 capability_count = 0;
  stream >> capability_count;
  if( stream.status() != QDataStream::Ok || capability_count < 0 )
    return UserPreferencesPayload();

  // Past the bound the entries are read and dropped: only a truncated stream ends the loop, never the count alone.
  capabilities.reserve( std::min( capability_count, c_maxPluginCapabilities ) );
  for( qint32 i = 0; i < capability_count; ++i )
  {
    PluginCapability capability;
    capability.pluginId = WireString::readId( stream );
    stream >> capability.pluginVersion;
    if( stream.status() != QDataStream::Ok )
      return UserPreferencesPayload();
    if( !capability.pluginId.isEmpty() && capabilities.size() < c_maxPluginCapabilities ) // an id-less entry names nothing: skipped, as User::fromJsonObject() skips it
      capabilities.append( capability );
  }

  NodeClass node_class = NodeClass::Standard;
  CircleList circles;
  quint8 raw_node_class = 0;
  stream >> raw_node_class;
  bool circles_ignored = false;
  circles = CircleList::readFrom( stream, &circles_ignored );
  if( stream.status() != QDataStream::Ok )
    return UserPreferencesPayload();
  if( raw_node_class < static_cast<quint8>( NodeClass::NumNodeClasses ) )
    node_class = static_cast<NodeClass>( raw_node_class );
  if( circles_ignored )
    qCDebug( lcNetwork ) << "UserPreferencesPayload ignores a circle list over" << CircleList::c_maxWireBytes << "bytes";

  const QString operating_system = WireString::readId( stream );
  quint32 link_capabilities = 0;
  stream >> link_capabilities;
  if( stream.status() != QDataStream::Ok )
    return UserPreferencesPayload();

  QStringList readable_image_types;
  qint32 type_count = 0;
  stream >> type_count;
  if( stream.status() != QDataStream::Ok || type_count < 0 )
    return UserPreferencesPayload();
  // Past the bound the entries are read and dropped, as the capabilities are: a field a later build appends after
  // the list is never read from inside it, and only a truncated stream ends the loop, never the count alone.
  if( type_count > c_maxReadableImageTypes )
    qCDebug( lcNetwork ) << "UserPreferencesPayload keeps the first" << c_maxReadableImageTypes << "of" << type_count << "readable picture types";
  readable_image_types.reserve( std::min( type_count, c_maxReadableImageTypes ) );
  for( qint32 i = 0; i < type_count; ++i )
  {
    const QString mime_type = WireString::readId( stream );
    if( stream.status() != QDataStream::Ok )
      return UserPreferencesPayload();
    if( readable_image_types.size() < c_maxReadableImageTypes )
      readable_image_types.append( mime_type );
  }

  QList<QByteArray> subject_tokens;
  if( version >= 2 )
  {
    subject_tokens = CircleSubjectToken::readFrom( stream );
    if( stream.status() != QDataStream::Ok )
      return UserPreferencesPayload();
  }

  QString device_name;
  if( version >= 3 )
  {
    device_name = WireString::readId( stream );
    if( stream.status() != QDataStream::Ok )
      return UserPreferencesPayload();
  }

  UserPreferences preferences;
  preferences.setParticipatesInDefaultChat( ( flags & c_flagParticipatesInDefaultChat ) != 0 );
  preferences.setAcceptsFileTransfers( ( flags & c_flagAcceptsFileTransfers ) != 0 );
  preferences.setAcceptsVoiceMessages( ( flags & c_flagAcceptsVoiceMessages ) != 0 );
  preferences.setRelayMode( static_cast<UserPreferences::RelayMode>( raw_relay_mode ) );
  preferences.setPluginCapabilities( capabilities );
  preferences.setCircles( circles );
  preferences.setNodeClass( node_class );
  preferences.setLinkCapabilities( link_capabilities ); // unknown bits kept: a newer peer's abilities
  preferences.setReadableImageTypes( readable_image_types );
  preferences.setSubjectTokens( subject_tokens );

  if( ok != nullptr )
    *ok = true;

  UserPreferencesPayload payload( preferences, app_version, operating_system );
  payload.setOsAccount( account_name, domain_name );
  payload.setDeviceName( DeviceName::cleaned( device_name ) );
  return payload;
}
