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

#include "User.h"

#include "X25519Utils.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QTimeZone>

#include <limits>

namespace
{
/** Same null-as-zero convention as UserProfilePayload's own lastModified() encoding. */
constexpr qint64 c_neverModifiedMarker = 0;
/** A replaced key is remembered by its SHA-256. */
constexpr qsizetype c_keyHashBytes = 32;

[[nodiscard]] QByteArray keyHashOf( const QByteArray& key )
{
  return QCryptographicHash::hash( key, QCryptographicHash::Sha256 );
}
}

User::User( VNumber id, const QUuid& user_private_uuid )
 : m_id( id ), m_privateUuid( user_private_uuid )
{
}

std::weak_ordering User::operator<=>( const User& other ) const noexcept
{
  // First, compare by profile details (last name, first name, display name)
  if( const std::weak_ordering cmp = m_profile <=> other.m_profile; cmp != 0 )
  {
    return cmp;
  }

  // Fallback to user ID as a tie-breaker if profiles are identical
  return m_id <=> other.m_id;
}

void User::setE2ePublicKey( const QByteArray& key )
{
  if( key == m_e2ePublicKey )
    return;

  // The counters belong to the key that sealed them: the replaced one's are remembered for it, and the new key
  // resumes from its own when it was pinned here before -- a first pin keeps the row's (counted before any key).
  const QByteArray new_hash = key.isEmpty() ? QByteArray() : keyHashOf( key );
  quint64 resumed = m_e2ePublicKey.isEmpty() ? m_relayReplayHighest : 0;
  m_relayReplayOfReplacedKeys.removeIf( [ & ]( const std::pair<QByteArray, quint64>& entry )
  {
    if( entry.first != new_hash )
      return false;
    resumed = qMax( resumed, entry.second );
    return true;
  } );
  if( !m_e2ePublicKey.isEmpty() && m_relayReplayHighest != 0 )
  {
    const QByteArray replaced_hash = keyHashOf( m_e2ePublicKey );
    m_relayReplayOfReplacedKeys.removeIf( [ &replaced_hash ]( const std::pair<QByteArray, quint64>& entry ) { return entry.first == replaced_hash; } );
    m_relayReplayOfReplacedKeys.append( { replaced_hash, m_relayReplayHighest } );
    while( m_relayReplayOfReplacedKeys.size() > c_relayReplayKeysRemembered )
      m_relayReplayOfReplacedKeys.removeFirst();
  }
  m_relayReplayHighest = resumed;
  m_e2ePublicKey = key;
}

QJsonObject User::toJsonObject() const
{
  const qint64 last_modified_msecs = m_profile.lastModified().isValid()
    ? m_profile.lastModified().toMSecsSinceEpoch() : c_neverModifiedMarker;

  QJsonObject profile_json;
  profile_json["displayName"] = m_profile.displayName();
  profile_json["firstName"] = m_profile.firstName();
  profile_json["lastName"] = m_profile.lastName();
  profile_json["birthDate"] = m_profile.birthDate().toString( Qt::ISODate );
  profile_json["email"] = m_profile.email();
  profile_json["phoneNumber"] = m_profile.phoneNumber();
  profile_json["location"] = m_profile.location();
  profile_json["info"] = m_profile.info();
  profile_json["color"] = m_profile.color();
  profile_json["lastModified"] = last_modified_msecs;
  profile_json["detailsLastModified"] = m_profile.detailsLastModified().isValid()
    ? m_profile.detailsLastModified().toMSecsSinceEpoch() : c_neverModifiedMarker;

  QJsonObject preferences_json;
  preferences_json["participatesInDefaultChat"] = m_preferences.participatesInDefaultChat();
  preferences_json["acceptsFileTransfers"] = m_preferences.acceptsFileTransfers();
  preferences_json["acceptsVoiceMessages"] = m_preferences.acceptsVoiceMessages();
  preferences_json["relayMode"] = UserPreferences::relayModeToString( m_preferences.relayMode() );
  QJsonArray capabilities_json;
  for( const PluginCapability& capability : m_preferences.pluginCapabilities() )
  {
    QJsonObject capability_json;
    capability_json["id"] = capability.pluginId;
    capability_json["version"] = static_cast<qint64>( capability.pluginVersion );
    capabilities_json.append( capability_json );
  }
  preferences_json["pluginCapabilities"] = capabilities_json;
  preferences_json["circles"] = QJsonArray::fromStringList( m_preferences.circles().texts() );
  preferences_json["nodeClass"] = static_cast<int>( m_preferences.nodeClass() );
  preferences_json["linkCapabilities"] = static_cast<qint64>( m_preferences.linkCapabilities() );
  preferences_json["readableImageTypes"] = QJsonArray::fromStringList( m_preferences.readableImageTypes() );

  QJsonObject json;
  json["id"] = static_cast<VNumberToJson>( m_id );
  json["uuid"] = m_privateUuid.toString( QUuid::WithoutBraces );
  json["profile"] = profile_json;
  json["preferences"] = preferences_json;
  if( !m_systemInfo.localHostName().isEmpty() )
    json["deviceName"] = m_systemInfo.localHostName(); // the last device they were on, for when they are offline
  json["lastConnection"] = m_lastConnection.isValid()
    ? m_lastConnection.toMSecsSinceEpoch() : c_neverModifiedMarker;
  json["lastSeenActiveDay"] = m_lastSeenActiveDay;
  json["hiddenSinceActiveDay"] = m_hiddenSinceActiveDay;
  json["appearsInHistory"] = m_appearsInHistory;
  if( !m_cardMintedBy.isNull() )
    json["cardMintedBy"] = m_cardMintedBy.toString( QUuid::WithoutBraces );
  if( m_relayReplayHighest != 0 )
    json["relayReplayHighest"] = QString::number( m_relayReplayHighest ); // a string: a JSON number is a double, exact only to 2^53
  if( !m_relayReplayOfReplacedKeys.isEmpty() )
  {
    QJsonArray replaced_keys;
    for( const auto& [ key_hash, highest ] : m_relayReplayOfReplacedKeys )
      replaced_keys.append( QJsonObject{ { "key", QString::fromLatin1( key_hash.toBase64() ) }, { "highest", QString::number( highest ) } } );
    json["relayReplayOfReplacedKeys"] = replaced_keys;
  }
  json["relationship"] = static_cast<int>( m_relationship );
  json["relationshipOrigin"] = static_cast<int>( m_relationshipOrigin );
  json["contactSuspendedByKeyChange"] = m_contactSuspendedByKeyChange;
  json["isFavorite"] = m_isFavorite;
  QJsonArray kept_apart_json;
  for( const QUuid& contact_uuid : m_keptApartFrom )
    kept_apart_json.append( contact_uuid.toString( QUuid::WithoutBraces ) );
  json["keptApartFrom"] = kept_apart_json;
  json["e2ePublicKey"] = QString::fromLatin1( m_e2ePublicKey.toBase64() );
  json["signingPublicKey"] = QString::fromLatin1( m_signingPublicKey.toBase64() );
  json["introducedBy"] = m_introducedBy.isNull() ? QString() : m_introducedBy.toString( QUuid::WithoutBraces );
  json["identityCard"] = QString::fromLatin1( m_identityCard.toBase64() );
  json["trustLevel"] = static_cast<int>( m_trustLevel );
  json["e2eKeyChangePending"] = m_e2eKeyChangePending;
  json["e2eKeyChangeUnconfirmed"] = m_e2eKeyChangeUnconfirmed;
  json["nativeProofAt"] = m_nativeProofAt.isValid() ? m_nativeProofAt.toMSecsSinceEpoch() : qint64( 0 );
  if( m_bluetoothHelloStamp != 0 )
    json["bluetoothHelloStamp"] = QString::number( m_bluetoothHelloStamp ); // a string: a JSON number is a double, exact only to 2^53
  if( !m_refusedE2eKeys.isEmpty() )
  {
    QJsonArray refused;
    for( const QByteArray& key : m_refusedE2eKeys )
      refused.append( QString::fromLatin1( key.toBase64() ) );
    json["refusedE2eKeys"] = refused;
  }
  // Written only while a key waits: nothing of its time and place stays once it is answered.
  if( m_keyToConfirmSince.isValid() )
    json["keyToConfirmSince"] = QString::number( m_keyToConfirmSince.toMSecsSinceEpoch() );
  if( !m_keyToConfirmFrom.isEmpty() )
    json["keyToConfirmFrom"] = m_keyToConfirmFrom;
  if( m_keyToConfirmOverBluetooth )
    json["keyToConfirmOverBluetooth"] = true;
  return json;
}

void User::fromJsonObject( const QJsonObject& json )
{
  m_id = static_cast<VNumber>( json["id"].toVariant().toULongLong() );
  m_privateUuid = QUuid::fromString( json["uuid"].toString() );

  const QJsonObject profile_json = json["profile"].toObject();
  m_profile.setDisplayName( profile_json["displayName"].toString() );
  m_profile.setFirstName( profile_json["firstName"].toString() );
  m_profile.setLastName( profile_json["lastName"].toString() );
  m_profile.setBirthDate( QDate::fromString( profile_json["birthDate"].toString(), Qt::ISODate ) );
  m_profile.setEmail( profile_json["email"].toString() );
  m_profile.setPhoneNumber( profile_json["phoneNumber"].toString() );
  m_profile.setLocation( profile_json["location"].toString() );
  m_profile.setInfo( profile_json["info"].toString() );
  m_profile.setColor( profile_json["color"].toString() );

  const qint64 last_modified_msecs = profile_json["lastModified"].toVariant().toLongLong();
  m_profile.setLastModified( last_modified_msecs == c_neverModifiedMarker
    ? QDateTime() : QDateTime::fromMSecsSinceEpoch( last_modified_msecs ) );
  // Absent in a row saved before it existed: read as 0, "never
  // received", so such a peer is asked once for its extended fields.
  const qint64 details_last_modified_msecs = profile_json["detailsLastModified"].toVariant().toLongLong();
  m_profile.setDetailsLastModified( details_last_modified_msecs == c_neverModifiedMarker
    ? QDateTime() : QDateTime::fromMSecsSinceEpoch( details_last_modified_msecs ) );

  const QJsonObject preferences_json = json["preferences"].toObject();
  m_preferences.setParticipatesInDefaultChat( preferences_json["participatesInDefaultChat"].toBool( true ) );
  m_preferences.setAcceptsFileTransfers( preferences_json["acceptsFileTransfers"].toBool( true ) );
  m_preferences.setAcceptsVoiceMessages( preferences_json["acceptsVoiceMessages"].toBool( true ) );
  m_preferences.setRelayMode( UserPreferences::relayModeFromString( preferences_json["relayMode"].toString() ) ); // absent/unknown: the class default
  QList<PluginCapability> capabilities;
  const QJsonArray capabilities_json = preferences_json["pluginCapabilities"].toArray(); // absent in an older build's row: empty
  for( const QJsonValue& value : capabilities_json )
  {
    const QJsonObject capability_json = value.toObject();
    PluginCapability capability;
    capability.pluginId = capability_json["id"].toString();
    capability.pluginVersion = static_cast<quint32>( capability_json["version"].toInteger() );
    if( !capability.pluginId.isEmpty() ) // as UserPreferencesPayload::fromByteArray() skips it: the reloaded list equals the announced one
      capabilities.append( capability );
  }
  m_preferences.setPluginCapabilities( capabilities );
  // Absent in an older build's row: no circles. A name the
  // rules refuse now is left out, as a peer's would be on the wire.
  CircleList circles;
  for( const QJsonValue& value : preferences_json["circles"].toArray() )
    circles.add( value.toString() );
  m_preferences.setCircles( circles );
  const int node_class = preferences_json["nodeClass"].toInt( static_cast<int>( NodeClass::Standard ) ); // absent or unknown: Standard
  m_preferences.setNodeClass( node_class >= 0 && node_class < static_cast<int>( NodeClass::NumNodeClasses ) ? static_cast<NodeClass>( node_class ) : NodeClass::Standard );
  const qint64 link_capabilities = preferences_json["linkCapabilities"].toInteger( 0 ); // absent in an older build's row: none
  m_preferences.setLinkCapabilities( link_capabilities >= 0 && link_capabilities <= std::numeric_limits<quint32>::max() ? static_cast<quint32>( link_capabilities ) : 0 );
  QStringList readable_image_types; // absent in an older build's row: unknown
  for( const QJsonValue& value : preferences_json["readableImageTypes"].toArray() )
    readable_image_types.append( value.toString() );
  m_preferences.setReadableImageTypes( readable_image_types );

  m_systemInfo.setLocalHostName( json["deviceName"].toString() ); // absent: none told

  const qint64 last_connection_msecs = json["lastConnection"].toVariant().toLongLong();
  m_lastConnection = last_connection_msecs == c_neverModifiedMarker
    ? QDateTime() : QDateTime::fromMSecsSinceEpoch( last_connection_msecs );
  m_lastSeenActiveDay = qMax( 0, json["lastSeenActiveDay"].toInt( 0 ) ); // absent in a row saved before it existed: 0, "never stamped"
  m_hiddenSinceActiveDay = qMax( 0, json["hiddenSinceActiveDay"].toInt( 0 ) ); // absent: shown
  m_appearsInHistory = json["appearsInHistory"].toBool( true ); // absent: perhaps it does -- hidden, never erased
  m_cardMintedBy = QUuid::fromString( json["cardMintedBy"].toString() ); // absent: a row made any other way
  m_relayReplayHighest = json["relayReplayHighest"].toString().toULongLong(); // absent or unreadable: 0, nothing accepted yet
  m_relayReplayOfReplacedKeys.clear(); // absent: none remembered
  for( const QJsonValue& entry : json["relayReplayOfReplacedKeys"].toArray() )
  {
    const QByteArray key_hash = QByteArray::fromBase64( entry["key"].toString().toLatin1() );
    const quint64 highest = entry["highest"].toString().toULongLong();
    if( key_hash.size() == c_keyHashBytes && highest != 0 && m_relayReplayOfReplacedKeys.size() < c_relayReplayKeysRemembered )
      m_relayReplayOfReplacedKeys.append( { key_hash, highest } );
  }

  // Hand-edited or corrupted data never yields an out-of-range enum: it
  // falls back to a stranger nobody decided about. An origin this build
  // does not know -- the retired 1 of a network's promotion included --
  // leaves the relationship as it is and says nothing of who decided it.
  const int relationship = json["relationship"].toInt( static_cast<int>( User::Discovered ) );
  const int relationship_origin = json["relationshipOrigin"].toInt( static_cast<int>( User::Undecided ) );
  const bool relationship_is_valid = relationship >= 0 && relationship < User::NumRelationships;
  m_relationship = relationship_is_valid ? static_cast<Relationship>( relationship ) : User::Discovered;
  m_relationshipOrigin = relationship_is_valid && relationship_origin == User::Manual ? User::Manual : User::Undecided;
  m_contactSuspendedByKeyChange = json["contactSuspendedByKeyChange"].toBool( false );

  m_isFavorite = json["isFavorite"].toBool( false );
  m_keptApartFrom.clear();
  for( const QJsonValue& value : json["keptApartFrom"].toArray() ) // absent: none
    addKeptApartFrom( QUuid::fromString( value.toString() ) );

  m_e2ePublicKey = QByteArray::fromBase64( json["e2ePublicKey"].toString().toLatin1() );
  m_signingPublicKey = QByteArray::fromBase64( json["signingPublicKey"].toString().toLatin1() ); // absent in a row saved before it existed: none pinned
  m_introducedBy = QUuid::fromString( json["introducedBy"].toString() ); // absent in a row saved before it existed: not introduced
  m_identityCard = QByteArray::fromBase64( json["identityCard"].toString().toLatin1() ); // absent in a row saved before it existed: none held
  m_trustLevel = static_cast<TrustLevel>( json["trustLevel"].toInt( static_cast<int>( User::Unverified ) ) );
  m_e2eKeyChangePending = json["e2eKeyChangePending"].toBool( false );
  m_e2eKeyChangeUnconfirmed = json["e2eKeyChangeUnconfirmed"].toBool( false ); // absent in a row saved before it existed: nothing to confirm
  const qint64 native_proof_msecs = json["nativeProofAt"].toInteger( 0 ); // absent in a row saved before it existed: never proven
  m_nativeProofAt = native_proof_msecs > 0 ? QDateTime::fromMSecsSinceEpoch( native_proof_msecs, QTimeZone::UTC ) : QDateTime();
  m_bluetoothHelloStamp = json["bluetoothHelloStamp"].toString().toULongLong(); // absent or unreadable: 0, none answered yet
  m_refusedE2eKeys.clear(); // absent in a row saved before it existed: none refused
  for( const QJsonValue& value : json["refusedE2eKeys"].toArray() )
  {
    const QByteArray key = QByteArray::fromBase64( value.toString().toLatin1() );
    if( X25519Utils::isPublicKeySized( key ) )
      addRefusedE2eKey( key );
  }
  // Absent in a row with no key waiting, or saved before they existed: none.
  bool since_ok = false;
  const qint64 since_msecs = json["keyToConfirmSince"].toString().toLongLong( &since_ok );
  m_keyToConfirmSince = since_ok && since_msecs > 0 ? QDateTime::fromMSecsSinceEpoch( since_msecs, QTimeZone::UTC ) : QDateTime();
  m_keyToConfirmFrom = json["keyToConfirmFrom"].toString();
  m_keyToConfirmOverBluetooth = json["keyToConfirmOverBluetooth"].toBool( false );
}

void User::addRefusedE2eKey( const QByteArray& key )
{
  if( key.isEmpty() || m_refusedE2eKeys.contains( key ) )
    return;
  m_refusedE2eKeys.append( key );
  while( m_refusedE2eKeys.size() > c_maxRefusedE2eKeys )
    m_refusedE2eKeys.removeFirst();
}
