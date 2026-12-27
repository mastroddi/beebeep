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

// Core's side of the always-on Bluetooth: whose presence a read is, the
// Nearby claim of a contact heard near, and who a link no search opened
// is disclosed to.

#include "Core.h"
#include "BluetoothBeaconId.h"
#include "BluetoothMeshFraming.h"
#include "BluetoothRecognisedByWords.h"
#include "BluetoothTurnedOff.h"
#include "CompactTimeSlot.h"
#include "Log.h"
#include "PluginHost.h"
#include "SmartPresenceSlots.h"
#include "AnnouncerKey.h"
#include "BluetoothDefaults.h"

#include <QRandomGenerator>
#include <QSettings>

#include <algorithm>
#include <array>
#include <utility>

namespace
{

/** Local-only, never synced -- see isBluetoothAlwaysOnEnabled(). */
constexpr auto c_bluetoothAlwaysOnSettingsKey = "Network/BluetoothAlwaysOn";

/** Local-only, never synced -- see bluetoothRecognisedBy(). Not set: the device's default; a word that is none of ours: Contacts. */
constexpr auto c_recogniseMeSettingsKey = "Privacy/RecogniseMeOverBluetooth";
constexpr auto c_hearPeopleNearbySettingsKey = "Privacy/HearPeopleNearbyOverBluetooth";
constexpr auto c_showBusinessesSettingsKey = "Privacy/ShowBusinessesAnnouncements";
/** Local-only -- see earlierBeepsOverBluetooth(). Any other number reads as the default. */
constexpr auto c_earlierBeepsSettingsKey = "Privacy/EarlierBeepsOverBluetooth";
constexpr int c_earlierBeepsDefault = 10;
/** The person's four choices: none, or at most this many earlier BEEPs, both ways. */
constexpr std::array<int, 4> c_earlierBeepsChoices{ 0, 5, 10, 20 };

[[nodiscard]] bool isEarlierBeepsChoice( int beeps ) noexcept
{
  return std::find( c_earlierBeepsChoices.cbegin(), c_earlierBeepsChoices.cend(), beeps ) != c_earlierBeepsChoices.cend();
}
constexpr bool c_hearsPeopleNearbyByDefault = true;  // few limits at the start: the person narrows what they hear
constexpr bool c_showsBusinessesByDefault = false;        // commercial messages from strangers: only when asked for

/** Local-only -- see beepDistanceOverBluetooth(). Any other word reads as Normal. */
constexpr auto c_beepDistanceSettingsKey = "Privacy/BeepDistanceOverBluetooth";
constexpr auto c_beepDistanceDefault = "Normal";

/** The three words and the relays each gives a BEEP after its sender's radio. */
constexpr std::array<std::pair<const char*, int>, 3> c_beepDistances{ { { "Near", 1 }, { "Normal", 3 }, { "Far", 5 } } };

/** The relays for word; -1 for a word that is not one of the three. */
int beepDistanceHops( const QString& word )
{
  for( const auto& [ name, hops ] : c_beepDistances )
    if( word == QLatin1String( name ) )
      return hops;
  return -1;
}

} // anonymous namespace

bool Core::isNearby( VNumber user_id ) const
{
  const User user = m_userManager.findUser( user_id );
  return user.isValid() && m_leases.hasNearbyClaim( user.privateUuid() );
}

bool Core::isMeshReachable( VNumber user_id ) const
{
  const User user = m_userManager.findUser( user_id );
  return user.isValid() && m_leases.hasMeshClaim( user.privateUuid() );
}

bool Core::isReachableOnlyOverMesh( VNumber user_id ) const
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() || user.status() == User::Online || announcedRelayHopFor( user_id ) != ID_INVALID )
    return false; // a link or a relay carries the whole message
  return m_leases.hasMeshClaim( user.privateUuid() ) || m_leases.hasNearbyClaim( user.privateUuid() );
}

void Core::onBluetoothRecognitionRequested( const QUuid& peer_uuid, const QByteArray& peer_static_key, BluetoothConnection* connection,
                                            const QByteArray& peer_run_id, BluetoothLinkStart started_by )
{
  if( peer_uuid.isNull() || connection == Q_NULLPTR )
    return;

  // Another installation with this one's identity, or a copy of this one, is said, whatever else.
  if( const std::optional<IdentityInUseKind> kind = identityInUseKindOf( peer_uuid, peer_static_key, peer_run_id ) )
  {
    onIdentityInUseSeen( identityInUseTokenOf( peer_static_key, peer_run_id, *kind ), QStringLiteral( "Bluetooth" ), *kind );
    emit bluetoothIdentityResolved( connection, ID_INVALID );
    return;
  }

  // **Everyone: met as a search would meet them**, by the ordinary way: a Discovered row, the key rules of any
  // link. The choice is read here, again, so one made since the handshake began already counts.
  // **A blocked key never goes that way**, whichever uuid it comes under (a blocked uuid is refused on it, as on any
  // link): our name stays unsaid.
  if( started_by == BluetoothLinkStart::Stranger && bluetoothRecognisedBy() == BluetoothRecognisedBy::Everyone && !isBlockedKey( peer_static_key ) )
  {
    onBluetoothIdentityResolutionRequested( peer_uuid, peer_static_key, connection, peer_run_id );
    return;
  }

  // **No row is made from here**: whoever is not already known by the key
  // they proved learns nothing, and leaves nothing behind.
  const User user = m_userManager.findUserByUuid( peer_uuid );
  const bool is_allowed = user.isValid() && !user.isLocal() && !peer_static_key.isEmpty() && user.e2ePublicKey() == peer_static_key
                          && !isUserBlocked( peer_uuid )
                          && ( started_by == BluetoothLinkStart::Us || isAllowedToRecogniseMe( user ) ); // our own dial has said who we are
  if( !is_allowed )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "does not disclose itself over Bluetooth to" << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) )
                       << "-- not the key pinned for them, or not someone allowed to recognise this device";
    emit bluetoothIdentityResolved( connection, ID_INVALID );
    return;
  }
  onBluetoothIdentityResolutionRequested( peer_uuid, peer_static_key, connection, peer_run_id );
}

bool Core::isBlockedKey( const QByteArray& static_key ) const
{
  if( static_key.isEmpty() )
    return false;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.e2ePublicKey() == static_key && isUserBlocked( user.privateUuid() ) )
      return true;
  }
  return false;
}

void Core::onBluetoothPresenceRead( const QByteArray& key, const QByteArray& presence, int rssi )
{
  QUuid owner;
  if( mp_bluetoothRecognition )
    owner = mp_bluetoothRecognition->recognise( key, presence, bluetoothRecognisable(), CompactTimeSlot::at( m_clockGuard.nowUtc() ) );

  if( owner.isNull() )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "read a Bluetooth presence of nobody it recognises (" << rssi << "dBm)";
  else
    qCDebug( lcCore ) << qPrintable( objectName() ) << "recognised" << qPrintable( owner.toString( QUuid::WithoutBraces ) ) << "by a Bluetooth presence (" << rssi << "dBm)";
  emit bluetoothBeaconOwnerResolved( key, owner, owner.isNull() ? QByteArray() : m_userManager.findUserByUuid( owner ).e2ePublicKey() );
}

void Core::onBluetoothNearbyHeard( const QUuid& owner, const QByteArray& key, int rssi )
{
  const User user = m_userManager.findUserByUuid( owner );
  if( !user.isValid() || user.isLocal() || isUserBlocked( owner ) )
    return; // removed or blocked since its beacon id was recognised

  const qint64 expires_at_msecs = m_monotonicClock.elapsed() + qint64( m_meshConfig.bluetoothNearbyLeaseSecs ) * 1000;
  if( m_leases.noteNearby( owner, key, rssi, expires_at_msecs ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user.id() << "is nearby over Bluetooth (" << rssi << "dBm)";
    emit nearbyHeard( owner, user.id() );
  }
  // At every hearing, a renewal too: a dial that failed is tried again so.
  dialNearbyForQueuedMessages( user );
}

void Core::noteNearbyLost( const QList<QUuid>& uuids )
{
  for( const QUuid& uuid : uuids )
  {
    const User user = m_userManager.findUserByUuid( uuid );
    const VNumber user_id = user.isValid() ? user.id() : ID_INVALID;
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "is no longer nearby over Bluetooth";
    emit nearbyLost( uuid, user_id );
  }
}

void Core::noteMeshLost( const QList<QUuid>& uuids )
{
  for( const QUuid& uuid : uuids )
  {
    const User user = m_userManager.findUserByUuid( uuid );
    const VNumber user_id = user.isValid() ? user.id() : ID_INVALID;
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "is no longer heard over the Bluetooth mesh";
    emit meshLost( uuid, user_id );
  }
}

bool Core::isAllowedToRecogniseMe( const User& user ) const
{
  if( !user.isValid() || user.isLocal() || isUserBlocked( user.privateUuid() ) )
    return false;
  switch( bluetoothRecognisedBy() )
  {
  case BluetoothRecognisedBy::Nobody:                  return false;
  case BluetoothRecognisedBy::Contacts:                return effectiveRelationship( user.id() ) == User::Contact;
  case BluetoothRecognisedBy::ContactsAndGroupMembers: return isRelayContact( user.id() ); // a contact or a co-member of a group of ours
  case BluetoothRecognisedBy::Everyone:                return true; // whoever we met: they know our name already
  }
  return false;
}

bool Core::isOnlyMet( const User& user ) const
{
  return !isRelayContact( user.id() );
}

void Core::onBluetoothLinkPersonNearby( const QUuid& owner, const QByteArray& static_key )
{
  // The link proved static_key: near is whoever it is pinned to, never who else came under their uuid.
  if( static_key.isEmpty() || m_userManager.findUserByUuid( owner ).e2ePublicKey() != static_key )
    return;
  onBluetoothNearbyHeard( owner, QByteArray(), 0 );
}

void Core::noteMetOverBluetooth( const User& user )
{
  if( !m_bluetoothAlwaysOn || user.e2ePublicKey().isEmpty() || m_ownBluetoothPresenceSlots.contains( user.privateUuid() )
      || !isAllowedToRecogniseMe( user ) || !isOnlyMet( user ) )
    return;
  if( m_metWithoutSlot.isEmpty() )
    m_metRotationAtMsecs = m_monotonicClock.elapsed() + qint64( m_meshConfig.bluetoothMetRotateSecs ) * 1000;
  m_metWithoutSlot.insert( user.privateUuid() );
}

QList<SmartPresenceSlots::Candidate> Core::bluetoothPresenceCandidates() const
{
  QList<SmartPresenceSlots::Candidate> candidates;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.e2ePublicKey().isEmpty() || !isAllowedToRecogniseMe( user ) )
      continue;
    const qint64 last_connection_msecs = user.lastConnection().isValid() ? user.lastConnection().toMSecsSinceEpoch() : 0;
    candidates.append( SmartPresenceSlots::Candidate{ user.privateUuid(), m_outbox.countFor( user.id() ) > 0, user.isFavorite(), isOnlyMet( user ), last_connection_msecs } );
  }
  return candidates;
}

QList<BluetoothRecognition::Contact> Core::bluetoothRecognisable() const
{
  QList<BluetoothRecognition::Contact> contacts;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.isLocal() || user.e2ePublicKey().isEmpty() || isUserBlocked( user.privateUuid() ) )
      continue;
    contacts.append( BluetoothRecognition::Contact{ user.privateUuid(), user.e2ePublicKey() } );
  }
  return contacts;
}

void Core::forgetNearby( const User& user )
{
  if( !user.isValid() )
    return;

  const QUuid uuid = user.privateUuid();
  if( mp_bluetoothRecognition )
    mp_bluetoothRecognition->forget( uuid );
  m_compactAckQueue.forget( uuid ); // an ack sealed for the old key, or for somebody gone, would reach nobody
  m_compactOutbox.removeUser( uuid ); // the same for a text: sealed again, under the new key, at the next wake
  m_meshGivenUpIds.remove( uuid );
  m_compactInboxContactsDirty = true;
  m_bluetoothAnswerableKeysDirty = true;
  emit bluetoothBeaconOwnerForgotten( uuid );
  endBluetoothClaims( uuid );
}

void Core::endBluetoothClaims( const QUuid& uuid )
{
  bool nearby_gone = false;
  const bool was_nearby = m_leases.endNearby( uuid, &nearby_gone );
  bool mesh_gone = false;
  const bool was_over_mesh = m_leases.endMesh( uuid, &mesh_gone );
  if( was_nearby )
    noteNearbyLost( { uuid } );
  if( was_over_mesh )
    noteMeshLost( { uuid } );
  if( nearby_gone || mesh_gone )
    noteLeasesGone( { uuid } );
}

bool Core::setBluetoothUsed( bool used )
{
  if( isBluetoothUseLocked() )
    return false;
  if( used != isBluetoothTurnedOff() )
    return true; // as it is already
  if( mp_settings )
    mp_settings->setValue( QLatin1String( BluetoothTurnedOff::c_settingsKey ), used );
  if( used )
  {
    m_bluetoothSearchProblem = BluetoothSearchProblem::None;
    qCDebug( lcCore ) << qPrintable( objectName() ) << "Bluetooth is used again in this BeeBEEP: the person turned it on";
    emit bluetoothSearchProblemChanged();
    emit searchMechanismsChanged();
    emit bluetoothAlwaysOnSettingsChanged();
  }
  else
  {
    applySearchDue( m_searchProgress.endBluetooth() ); // nobody would ever say it is over
    turnBluetoothOff( BluetoothSearchProblem::TurnedOffByPerson );
  }
  emit bluetoothUseChanged( used );
  reconsiderBluetoothAlwaysOn();
  noteDefaultChatTextLimit();
  return true;
}

void Core::forgetBluetoothPeople()
{
  const QSet<VNumber> linked = m_bluetoothReachableUsers; // a copy: each one leaves it
  for( const VNumber user_id : linked )
    onBluetoothPeerDisconnected( user_id );
  const QList<QUuid> heard = m_leases.heardOverBluetooth();
  for( const QUuid& uuid : heard )
    endBluetoothClaims( uuid );
  if( !linked.isEmpty() || !heard.isEmpty() )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "Bluetooth is gone:" << linked.size() << "still linked," << heard.size() << "only heard, all forgotten";
}

void Core::onBluetoothContactDialFailed( const QUuid& owner )
{
  qCDebug( lcCore ) << qPrintable( objectName() ) << "the Bluetooth dial to" << qPrintable( owner.toString( QUuid::WithoutBraces ) ) << "did not become a link";
  // Near, yet no link: what waits for them goes in the compact form.
  wakeMeshOutbox( m_userManager.findUserByUuid( owner ), true );
}

void Core::setBluetoothPermissionGranted( bool granted )
{
  if( granted == m_bluetoothPermissionGranted )
    return;
  m_bluetoothPermissionGranted = granted;
  reconsiderBluetoothAlwaysOn();
}

void Core::setBluetoothServicesStarted( bool started )
{
  if( started == m_bluetoothServicesStarted )
    return;
  m_bluetoothServicesStarted = started;
  reconsiderBluetoothAlwaysOn();
}

void Core::setApplicationForeground( bool in_front )
{
  if( in_front == m_applicationForeground )
    return;
  m_applicationForeground = in_front;
  reconsiderBluetoothAlwaysOn();
}

bool Core::isBluetoothAlwaysOnEnabled() const
{
  if( isBluetoothTurnedOff() )
    return false;
  if( !mp_settings )
    return BluetoothDefaults::c_alwaysOnByDefault;
  return mp_settings->value( QLatin1String( c_bluetoothAlwaysOnSettingsKey ), BluetoothDefaults::c_alwaysOnByDefault ).toBool();
}

void Core::setBluetoothAlwaysOnEnabled( bool enabled )
{
  if( !mp_settings || isBluetoothTurnedOff() || isBluetoothAlwaysOnEnabled() == enabled )
    return; // turned off: the choice kept is not written over
  mp_settings->setValue( QLatin1String( c_bluetoothAlwaysOnSettingsKey ), enabled );
  reconsiderBluetoothAlwaysOn();
  noteDefaultChatTextLimit();
  emit bluetoothAlwaysOnSettingsChanged();
}

BluetoothRecognisedBy Core::bluetoothRecognisedBy() const
{
  if( !mp_settings || !mp_settings->contains( QLatin1String( c_recogniseMeSettingsKey ) ) )
    return BluetoothDefaults::c_recognisedByDefault;
  // **A word that is none of ours reads as Contacts, not as a phone's Everyone**: somebody chose, and the narrower reading never shows them to more people.
  BluetoothRecognisedBy recognised_by = BluetoothRecognisedBy::Contacts;
  (void)BluetoothRecognisedByWords::recognisedByFromWord( mp_settings->value( QLatin1String( c_recogniseMeSettingsKey ) ).toString(), &recognised_by );
  return recognised_by;
}

void Core::setBluetoothRecognisedBy( BluetoothRecognisedBy recognised_by )
{
  if( !mp_settings )
    return;
  // **Kept even when it is what the default gives**: a choice made stays the person's if the default changes one day.
  const bool is_change = bluetoothRecognisedBy() != recognised_by;
  mp_settings->setValue( QLatin1String( c_recogniseMeSettingsKey ), BluetoothRecognisedByWords::recognisedByWord( recognised_by ) );
  if( !is_change )
    return;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "may be recognised over Bluetooth by:" << qPrintable( BluetoothRecognisedByWords::recognisedByWord( recognised_by ) );
  // At once, not at the next rotation: "nobody" must leave the air now.
  renewWhoRecognisesMe();
  m_bluetoothAnswerableKeysDirty = true;
  publishBluetoothAnswerableKeys();
  emit bluetoothAnswersStrangersChanged( recognised_by == BluetoothRecognisedBy::Everyone );
  emit bluetoothAlwaysOnSettingsChanged();
}

void Core::setPublicAnnouncementsPolicy( const PublicAnnouncementsPolicy& policy )
{
  const bool showed = showsBusinessesAnnouncements();
  m_publicAnnouncementsPolicy = policy;
  applyPublicListening();
  if( showsBusinessesAnnouncements() != showed )
    emit meshRelaysVenuesChanged( showsBusinessesAnnouncements() );
  emit bluetoothAlwaysOnSettingsChanged();
}

QString Core::beepDistanceOverBluetooth() const
{
  for( const auto& [ name, hops ] : c_beepDistances )
    if( m_meshConfig.meshPublicBeepHopLimit == hops )
      return QLatin1String( name );
  return QString();
}

bool Core::setBeepDistanceOverBluetooth( const QString& word )
{
  const int hops = beepDistanceHops( word );
  if( hops < 0 )
    return false;
  if( isBeepDistanceLocked() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refuses to change how far BEEPs travel over Bluetooth: the administrator sets it";
    return false;
  }
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_beepDistanceSettingsKey ), word );
  if( m_meshConfig.meshPublicBeepHopLimit == hops )
    return true;
  MeshConfig mesh_config = m_meshConfig;
  mesh_config.meshPublicBeepHopLimit = hops;
  setMeshConfig( mesh_config );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "BEEPs travel" << qPrintable( word ) << "over Bluetooth:" << hops << "relay(s)";
  emit bluetoothAlwaysOnSettingsChanged();
  return true;
}

void Core::applyBeepDistanceOverBluetooth()
{
  if( !mp_settings )
    return;
  int hops = beepDistanceHops( mp_settings->value( QLatin1String( c_beepDistanceSettingsKey ), QLatin1String( c_beepDistanceDefault ) ).toString() );
  if( hops < 0 )
    hops = beepDistanceHops( QLatin1String( c_beepDistanceDefault ) );
  if( m_meshConfig.meshPublicBeepHopLimit == hops )
    return;
  MeshConfig mesh_config = m_meshConfig;
  mesh_config.meshPublicBeepHopLimit = hops;
  setMeshConfig( mesh_config );
}

int Core::earlierBeepsOverBluetooth() const
{
  return m_meshConfig.meshSquareHistoryBeeps;
}

bool Core::setEarlierBeepsOverBluetooth( int beeps )
{
  if( !isEarlierBeepsChoice( beeps ) )
    return false;
  if( isEarlierBeepsLocked() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refuses to change the earlier BEEPs over Bluetooth: the administrator sets them";
    return false;
  }
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_earlierBeepsSettingsKey ), beeps );
  if( m_meshConfig.meshSquareHistoryBeeps == beeps )
    return true;
  MeshConfig mesh_config = m_meshConfig;
  mesh_config.meshSquareHistoryBeeps = beeps;
  setMeshConfig( mesh_config );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "takes and hands on at most" << beeps << "earlier BEEPs over Bluetooth";
  emit bluetoothAlwaysOnSettingsChanged();
  return true;
}

void Core::applyEarlierBeepsOverBluetooth()
{
  if( !mp_settings )
    return;
  bool ok = false;
  int beeps = mp_settings->value( QLatin1String( c_earlierBeepsSettingsKey ), c_earlierBeepsDefault ).toInt( &ok );
  if( !ok || !isEarlierBeepsChoice( beeps ) )
    beeps = c_earlierBeepsDefault;
  if( m_meshConfig.meshSquareHistoryBeeps == beeps )
    return;
  MeshConfig mesh_config = m_meshConfig;
  mesh_config.meshSquareHistoryBeeps = beeps;
  setMeshConfig( mesh_config );
}

bool Core::hearsPeopleNearbyOverBluetooth() const
{
  if( m_publicAnnouncementsPolicy.hearsPeopleNearby.has_value() )
    return *m_publicAnnouncementsPolicy.hearsPeopleNearby;
  return mp_settings ? mp_settings->value( QLatin1String( c_hearPeopleNearbySettingsKey ), c_hearsPeopleNearbyByDefault ).toBool() : c_hearsPeopleNearbyByDefault;
}

bool Core::setHearsPeopleNearbyOverBluetooth( bool hears )
{
  if( isHearPeopleNearbyLocked() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refuses to change whether people nearby are heard over Bluetooth: the administrator sets it";
    return false;
  }
  if( hearsPeopleNearbyOverBluetooth() == hears )
    return true;
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_hearPeopleNearbySettingsKey ), hears );
  qCDebug( lcCore ) << qPrintable( objectName() ) << ( hears ? "hears" : "does not hear" ) << "people nearby over Bluetooth";
  applyPublicListening();
  emit bluetoothAlwaysOnSettingsChanged();
  return true;
}

bool Core::showsBusinessesAnnouncements() const
{
  if( m_publicAnnouncementsPolicy.showsBusinesses.has_value() )
    return *m_publicAnnouncementsPolicy.showsBusinesses;
  return mp_settings ? mp_settings->value( QLatin1String( c_showBusinessesSettingsKey ), c_showsBusinessesByDefault ).toBool() : c_showsBusinessesByDefault;
}

bool Core::setShowsBusinessesAnnouncements( bool shows )
{
  if( isShowBusinessesLocked() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refuses to change whether businesses' announcements are shown: the administrator sets it";
    return false;
  }
  if( showsBusinessesAnnouncements() == shows )
    return true;
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_showBusinessesSettingsKey ), shows );
  qCDebug( lcCore ) << qPrintable( objectName() ) << ( shows ? "shows and relays" : "neither shows nor relays" ) << "businesses' announcements";
  applyPublicListening();
  emit meshRelaysVenuesChanged( shows );
  emit bluetoothAlwaysOnSettingsChanged();
  return true;
}

void Core::applyPublicListening()
{
  if( !mp_compactInbox )
    return; // made with the identity, which applies it then
  CompactInbox::PublicListening listening;
  listening.hearsStrangers = hearsPeopleNearbyOverBluetooth();
  listening.hearsSos = hearsSosOverBluetooth();
  listening.hearsVenues = showsBusinessesAnnouncements();
  listening.announcerKey = AnnouncerKey::publicKey(); // none in a released build until BeeBEEP's is made: no venue then
  mp_compactInbox->setPublicListening( listening );
}

void Core::reconsiderBluetoothAlwaysOn()
{
  const bool always_on = m_bluetoothServicesStarted && m_bluetoothPermissionGranted && m_applicationForeground && isBluetoothAlwaysOnEnabled() && !m_systemSuspended;
  if( always_on == m_bluetoothAlwaysOn )
    return;

  m_bluetoothAlwaysOn = always_on;
  qCDebug( lcCore ) << qPrintable( objectName() ) << ( always_on ? "goes on the air over Bluetooth between searches" : "leaves the air over Bluetooth between searches" )
                     << "(services" << m_bluetoothServicesStarted << "permission" << m_bluetoothPermissionGranted << "in front" << m_applicationForeground << "switched on" << isBluetoothAlwaysOnEnabled()
                     << "suspended" << m_systemSuspended << ")";
  // A fresh beacon id each time on the air: the last one may have been
  // heard by anyone before it left.
  if( always_on )
    rotateOwnBluetoothPresence();
  emit bluetoothAlwaysOnRequested( always_on );
  // **Off the air, nothing left to be recognised by**: kept, a search made later in this run would put the old beacon
  // id on the air and serve the old presence. After the request: a beacon id changed while still advertising restarts
  // the advertisement, only to end it.
  if( !always_on )
    clearOwnBluetoothPresence();
}

void Core::clearOwnBluetoothPresence()
{
  m_ownBluetoothBeaconId.clear();
  m_ownBluetoothPresence.clear();
  m_ownMeshPresenceRecipients.clear();
  m_ownBluetoothPresenceSlots.clear();
  m_metWithoutSlot.clear();
  mp_bluetoothSessionKey.reset(); // as at a rotation: a beep sent from now on is not tied to those before
  emit bluetoothOwnPresenceChanged( m_ownBluetoothBeaconId, m_ownBluetoothPresence );
}

QList<BluetoothRecognition::Contact> Core::bluetoothPresenceRecipients( const QList<SmartPresenceSlots::Candidate>& candidates ) const
{
  QList<BluetoothRecognition::Contact> recipients;
  for( const QUuid& uuid : SmartPresenceSlots::choose( candidates, m_ownBluetoothPresenceRotation ) )
    recipients.append( BluetoothRecognition::Contact{ uuid, m_userManager.findUserByUuid( uuid ).e2ePublicKey() } );
  return recipients;
}

QByteArray Core::bluetoothPresenceFor( const QByteArray& beacon_id, const QList<BluetoothRecognition::Contact>& recipients )
{
  const quint16 validity_minutes = static_cast<quint16>( std::clamp( ( m_meshConfig.bluetoothBeaconRotateSecs + 59 ) / 60, 1, 0xffff ) );
  return mp_bluetoothRecognition->presenceFor( beacon_id, CompactTimeSlot::at( m_clockGuard.nowUtc() ), validity_minutes, recipients );
}

void Core::renewBluetoothSearchPresence()
{
  if( !mp_bluetoothRecognition )
    return; // no identity yet: nobody could recognise it
  const QList<SmartPresenceSlots::Candidate> candidates = bluetoothPresenceCandidates();
  ++m_ownBluetoothPresenceRotation; // more contacts than slots take turns, a search at a time
  const QList<BluetoothRecognition::Contact> recipients = candidates.isEmpty() ? QList<BluetoothRecognition::Contact>() : bluetoothPresenceRecipients( candidates );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "Bluetooth presence for a search:" << recipients.size() << "slot(s) among" << candidates.size() << "who may recognise this device";
  emit bluetoothSearchPresenceChanged( bluetoothPresenceFor( BluetoothBeaconId::fresh(), recipients ) );
}

void Core::renewWhoRecognisesMe()
{
  if( m_bluetoothAlwaysOn )
    rotateOwnBluetoothPresence();
  renewBluetoothSearchPresence();
}

void Core::rotateOwnBluetoothPresence()
{
  m_ownBluetoothPresenceAtMsecs = m_monotonicClock.elapsed();
  ++m_ownBluetoothPresenceRotation;
  m_ownBluetoothBeaconId.clear();
  m_ownBluetoothPresence.clear();
  mp_bluetoothSessionKey.reset(); // the beeps' key goes with the beacon id: a new one at the next beep

  const QList<SmartPresenceSlots::Candidate> candidates = mp_bluetoothRecognition ? bluetoothPresenceCandidates() : QList<SmartPresenceSlots::Candidate>();

  // **Nobody, or nobody to recognise this device: nothing on the air** --
  // a presence no slot of which is real would only say a BeeBEEP is here.
  QList<BluetoothRecognition::Contact> recipients;
  QList<BluetoothRecognition::Contact> mesh_recipients;
  m_ownMeshPresenceRecipients.clear();
  m_ownBluetoothPresenceSlots.clear();
  m_metWithoutSlot.clear(); // whoever waited for a slot was a candidate of this one
  if( !candidates.isEmpty() )
  {
    recipients = bluetoothPresenceRecipients( candidates );
    for( const BluetoothRecognition::Contact& recipient : std::as_const( recipients ) )
    {
      if( !isOnlyMet( m_userManager.findUserByUuid( recipient.user ) ) )
        mesh_recipients.append( recipient );
    }
    m_ownBluetoothBeaconId = BluetoothBeaconId::fresh();
    m_ownBluetoothPresence = bluetoothPresenceFor( m_ownBluetoothBeaconId, recipients );
    if( m_ownBluetoothPresence.isEmpty() )
      m_ownBluetoothBeaconId.clear();
    else
    {
      m_ownMeshPresenceRecipients = mesh_recipients;
      for( const BluetoothRecognition::Contact& recipient : std::as_const( recipients ) )
        m_ownBluetoothPresenceSlots.insert( recipient.user );
    }
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "Bluetooth presence rotated:" << ( m_ownBluetoothBeaconId.isEmpty() ? 0 : recipients.size() )
                     << "slot(s) among" << candidates.size() << "who may recognise this device";
  emit bluetoothOwnPresenceChanged( m_ownBluetoothBeaconId, m_ownBluetoothPresence );
  if( m_bluetoothAlwaysOn )
    floodOwnMeshPresence(); // the new beacon id is known over the mesh at once, not a minute later
}

void Core::floodOwnMeshPresence()
{
  m_ownMeshPresenceAtMsecs = m_monotonicClock.elapsed();
  if( !mp_bluetoothRecognition || m_ownBluetoothBeaconId.isEmpty() || m_ownMeshPresenceRecipients.isEmpty() )
    return; // nobody may recognise this device: nothing on the air, as for the beacon

  // **Never for those only met**: the mesh tells it hops away, and carries
  // no text between strangers. The beacon's presence is for who is near.
  //
  // **Otherwise the beacon's presence's slots, a new time slot and new
  // filler each time**: new bytes, so no relay's seen-set takes it for the
  // last one. Flooded under power saving too: a contact far away learns
  // this device is reachable only this way.
  const quint16 validity_minutes = static_cast<quint16>( std::clamp( ( m_meshConfig.meshPresenceValiditySecs + 59 ) / 60, 1, 0xffff ) );
  const QByteArray presence = mp_bluetoothRecognition->presenceFor( m_ownBluetoothBeaconId, CompactTimeSlot::at( m_clockGuard.nowUtc() ), validity_minutes,
                                                                    m_ownMeshPresenceRecipients,
                                                                    static_cast<quint8>( std::clamp( m_meshConfig.meshPresenceHopLimit, 0, 15 ) ) );
  if( !presence.isEmpty() )
    emit meshEnvelopeSendRequested( presence, m_meshConfig.meshPresenceHopLimit );
}

void Core::floodOwnMeshPresenceWhenDue( qint64 now_msecs )
{
  if( m_bluetoothAlwaysOn && now_msecs - m_ownMeshPresenceAtMsecs >= qint64( m_meshConfig.meshPresenceSecs ) * 1000 )
    floodOwnMeshPresence();
}

void Core::rotateOwnBluetoothPresenceWhenDue( qint64 now_msecs )
{
  if( m_bluetoothAlwaysOn && now_msecs - m_ownBluetoothPresenceAtMsecs >= qint64( m_meshConfig.bluetoothBeaconRotateSecs ) * 1000 )
    rotateOwnBluetoothPresence();

  // **A rotation early, for whoever was just met**: a device reads a
  // presence once per beacon id, so only a new id gives them a slot. Only
  // when the next choice has one for them -- sixteen contacts leave none.
  if( m_metWithoutSlot.isEmpty() || now_msecs < m_metRotationAtMsecs )
    return;
  const QList<QUuid> next = m_bluetoothAlwaysOn ? SmartPresenceSlots::choose( bluetoothPresenceCandidates(), m_ownBluetoothPresenceRotation + 1 ) : QList<QUuid>();
  if( std::ranges::any_of( next, [ this ]( const QUuid& uuid ) { return m_metWithoutSlot.contains( uuid ); } ) )
    rotateOwnBluetoothPresence();
  m_metWithoutSlot.clear();
}

void Core::dialNearbyForQueuedMessages( const User& user )
{
  if( m_systemSuspended || !user.isValid() || user.status() == User::Online || !m_leases.hasNearbyClaim( user.privateUuid() ) )
    return;
  const bool for_transfer = hasTransferAwaitingBluetooth( user );
  if( !for_transfer && !hasDeliveriesAwaitingFor( user.id() ) )
    return;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "dialing user id" << user.id() << "over Bluetooth for" << deliveriesAwaitingCount( user.id() ) << "item(s) awaiting delivery"
                     << ( for_transfer ? "and a file transfer its lost link paused" : "" );
  emit bluetoothContactDialRequested( user.privateUuid(), user.e2ePublicKey() );
}

bool Core::hasDeliveriesAwaitingFor( VNumber user_id ) const
{
  if( m_outbox.countFor( user_id ) > 0 )
    return true;
  const auto owed_in = []( const QHash<QUuid, QHash<VNumber, int>>& ticks_by_item, VNumber recipient_id )
  {
    return std::ranges::any_of( ticks_by_item, [ recipient_id ]( const QHash<VNumber, int>& ticks ) { return ticks.contains( recipient_id ); } );
  };
  if( owed_in( m_pendingVoteTicksSinceAttempt, user_id ) || owed_in( m_pendingChangeTicksSinceAttempt, user_id ) )
    return true;
  const User user = m_userManager.findUser( user_id );
  if( user.isValid() && mp_pluginHost->hasPendingDataFor( user.privateUuid() ) )
    return true;
  return std::ranges::any_of( m_pendingDeliveryAcks, [ user_id ]( const ChatMessage& message ) { return message.recipientState( user_id ) == ReceiptState::Sent; } );
}

int Core::deliveriesAwaitingCount( VNumber user_id ) const
{
  int count = m_outbox.countFor( user_id );
  for( const QHash<VNumber, int>& ticks : m_pendingVoteTicksSinceAttempt )
    count += ticks.contains( user_id ) ? 1 : 0;
  for( const QHash<VNumber, int>& ticks : m_pendingChangeTicksSinceAttempt )
    count += ticks.contains( user_id ) ? 1 : 0;
  const User user = m_userManager.findUser( user_id );
  if( user.isValid() && mp_pluginHost->hasPendingDataFor( user.privateUuid() ) )
    ++count; // the plugin's data as one item: its count is the host's
  for( const ChatMessage& message : m_pendingDeliveryAcks )
    count += message.recipientState( user_id ) == ReceiptState::Sent ? 1 : 0;
  return count;
}

void Core::forceBluetoothMeshOrderForTest( int order )
{
  emit bluetoothMeshOrderForced( std::clamp( order, -1, 1 ) );
}

bool Core::sendMeshFrameForTest( VNumber user_id, int frame_bytes )
{
  if( frame_bytes < 2 || frame_bytes > BluetoothMeshFraming::c_maxFrameSize )
    return false;
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  const auto link = std::ranges::find_if( links, []( const PeerLink& peer_link ) { return peer_link.linkClass == PeerLink::Class::Bluetooth; } );
  if( link == links.cend() )
    return false;

  QByteArray frame( frame_bytes, '\0' );
  for( qsizetype index = 1; index < frame.size(); ++index )
    frame[ index ] = static_cast<char>( QRandomGenerator::global()->bounded( 256 ) );
  emit bluetoothMeshFrameRequested( user_id, frame, link->linkId );
  return true;
}

void Core::publishBluetoothAnswerableKeys()
{
  if( !m_bluetoothAnswerableKeysDirty )
    return;
  m_bluetoothAnswerableKeysDirty = false;
  // The rule a Bluetooth link's Identity meets (onBluetoothRecognitionRequested()), taken one message earlier:
  // an IK handshake from any other key is not answered at all.
  QHash<QByteArray, quint64> records;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.isLocal() || user.e2ePublicKey().isEmpty() || isUserBlocked( user.privateUuid() ) || !isAllowedToRecogniseMe( user ) )
      continue;
    records.insert( user.e2ePublicKey(), user.bluetoothHelloStamp() );
  }
  emit bluetoothAnswerableKeysChanged( records );
}

void Core::onBluetoothHelloStampAdmitted( const QByteArray& static_key, quint64 stamp )
{
  for( User user : m_userManager.remoteUsers() )
  {
    if( user.isLocal() || user.e2ePublicKey() != static_key )
      continue;
    if( stamp <= user.bluetoothHelloStamp() )
      return;
    user.raiseBluetoothHelloStamp( stamp );
    m_userManager.setUser( user );
    emit userSaveRequested( user.id() ); // the row only: nothing to redraw
    return;
  }
}
