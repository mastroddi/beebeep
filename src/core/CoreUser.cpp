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

/**
 * @file CoreUser.cpp
 * @brief Core member implementations for local/remote User identity: profile,
 * preferences, avatar, and the inactive-user cleanup sweep.
 *
 * Split out of Core.cpp purely by topic -- same single Core class, same
 * Core.h, no behavior change. See
 * CoreGroup.cpp/CoreConnection.cpp/CoreChat.cpp for the other three slices.
 */

#include "Core.h"
#include "X25519Utils.h"
#include "ReleaseFile.h"
#include "SecretBytes.h"
#include "SeparateIdentity.h"
#include "AnnounceConfigStore.h"
#include "ColorPalette.h"
#include "PluginConfigStore.h"
#include "ConsoleConfigStore.h"
#include "PluginHost.h"
#include "DatabasePasswordStore.h"
#include "ConnectionTestConfigStore.h"
#include "GroupsConfigStore.h"
#include "MessageChangeConfigStore.h"
#include "StrangerChatConfigStore.h"
#include "MeshConfigStore.h"
#include "NetworkClassifierConfigStore.h"
#include "DatabaseConfigStore.h"
#include "DefaultChatConfigStore.h"
#include "DiagnosticsConfigStore.h"
#include "DialConfigStore.h"
#include "NetworkLimitsConfigStore.h"
#include "GossipConfigStore.h"
#include "KeepaliveConfigStore.h"
#include "E2EIdentityStore.h"
#include "Ed25519Utils.h"
#include "LocalIdentity.h"
#include "LocalUserStore.h"
#include "LastWriterStamp.h"
#include "IdentityBinding.h"
#include "IdentityCardRequestPayload.h"
#include "IdentityCardsPayload.h"
#include "Log.h"
#include "LogText.h"
#include "MutedChatStore.h"
#include "ArchivedChatStore.h"
#include "PinnedMessageStore.h"
#include "PngImage.h"
#include "SmartIdentityJudge.h"
#include "SmartKeyChangeHold.h"
#include "TextRules.h"
#include "UserAvatarPayload.h"
#include "UserAvatarRequestPayload.h"
#include "UserIdentityPayload.h"
#include "UserIdentityRequestPayload.h"
#include "PreferencesExchange.h"
#include "UserPreferencesPayload.h"
#include "UserProfilePayload.h"
#include "UserProfileRequestPayload.h"
#include "WakeConfigStore.h"
#include "UpdateConfigStore.h"

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  #include "LegacyCodec.h"
#endif

#include <QDateTime>
#include <QDebug>
#include <QVersionNumber>
#include <QSettings>

#include <algorithm>

namespace
{

/** Where each chat's last reaction was kept before the database answered it: removed at every start, nothing reads it. */
constexpr auto c_retiredLastReactionsSettingsKey = "Chat/LastReactions";
/** A local-only preference, never synced -- see inactiveUserDays(). */
constexpr auto c_inactiveUserDaysSettingsKey = "Cleanup/InactiveUserDays";
/** A local-only preference, never synced -- see groupMemberDays(). */
constexpr auto c_groupMemberDaysSettingsKey = "Cleanup/GroupMemberDays";

/**
 * Local-only sharing-mode settings (never UserPreferences -- see
 * canShareProfileWith()'s own doc comment). Values are "Everyone" or
 * "ContactsOnly"; anything else read back from a hand-edited ini file
 * counts as the default, ContactsOnly -- the stricter reading.
 */
constexpr auto c_shareProfileWithSettingsKey = "Privacy/ShareProfileWith";
constexpr auto c_shareModeContactsOnly = "ContactsOnly";
constexpr auto c_shareModeEveryone = "Everyone";

/** Local-only, never UserPreferences: who is told our presence status (isStatusSharedWithContacts()). */
constexpr auto c_shareStatusWithSettingsKey = "Privacy/ShareStatusWith";
constexpr auto c_shareStatusContacts = "Contacts";
constexpr auto c_shareStatusNobody = "Nobody";

/** Local-only preference, never synced -- see notificationsEnabled(). */
constexpr auto c_notificationsEnabledSettingsKey = "Notifications/Enabled";
/** Local-only preference, never synced -- see notificationSoundEnabled(). */
constexpr auto c_notificationSoundSettingsKey = "Notifications/Sound";
/** Local-only preference, never synced -- see windowAlertEnabled(). */
constexpr auto c_windowAlertSettingsKey = "Notifications/FlashWindow";

/** Local-only policy, never synced -- see dropsGroupInvitationsFromNonContacts(). */
constexpr auto c_dropGroupInvitationsFromNonContactsSettingsKey = "Privacy/DropGroupInvitationsFromNonContacts";
/** Local-only policy, never synced -- see acceptsGroupInvitationsFromContacts(). */
constexpr auto c_acceptGroupInvitationsFromContactsSettingsKey = "Privacy/AcceptGroupInvitationsFromContacts";

/** Local-only trust policy, never synced -- see autoAcceptsE2EKeyChanges(). */
constexpr auto c_autoAcceptE2EKeyChangesSettingsKey = "Security/AutoAcceptKeyChanges";
constexpr auto c_alwaysDeleteSecurelySettingsKey = "Security/AlwaysDeleteSecurely";

/** Local-only download limit, never synced -- see autoAcceptMaxSizeMiB(). */
constexpr auto c_autoAcceptMaxSizeMiBSettingsKey = "FileTransfer/AutoAcceptMaxSizeMiB";

#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
/** The Android/iOS default for autoAcceptMaxSizeMiB() -- see defaultAutoAcceptMaxSizeMiB(). */
constexpr int c_mobileAutoAcceptMaxSizeMiB = 20;
#else
/** The desktop default for autoAcceptMaxSizeMiB() -- see defaultAutoAcceptMaxSizeMiB(). */
constexpr int c_desktopAutoAcceptMaxSizeMiB = 100;
#endif

/** Names a user in a log line, the name quoted (LogText::quoted()): `"Anna" (user id 1003)`. */
QString userLogLabel( const User& user )
{
  return QStringLiteral( "%1 (user id %2)" ).arg( LogText::quoted( user.profile().displayName() ) ).arg( user.id() );
}

/** Names a User::Relationship in a log line. */
const char* relationshipLogText( User::Relationship relationship )
{
  return relationship == User::Contact ? "Contact" : "Discovered";
}

/** Names a User::RelationshipOrigin in a log line. */
const char* relationshipOriginLogText( User::RelationshipOrigin origin )
{
  switch( origin )
  {
  case User::PrivateNetwork:
    return "by a private network";
  case User::Manual:
    return "by hand";
  default:
    return "undecided";
  }
}

} // anonymous namespace

void Core::initializeLocalUser( QSettings& settings, SecretStoreInterface& secret_store, const QUuid& identity_override,
                                 const QString& app_version, qint64 build_epoch_secs )
{
  mp_settings = &settings;
  mp_secretStore = &secret_store;
  registerLogFolders();

  // First of everything: from here on nothing in Core reads the system clock
  // directly, so the floors must already be in place. The newest message
  // this installation holds joins the stored floor later, in
  // loadLastMessages(), once the database thread has answered.
  m_clockGuard.setBuildEpochSecs( build_epoch_secs );
  m_clockGuard.load( settings );
  m_clockGuard.start();
  m_networkClassifier.setClockGuard( &m_clockGuard ); // its firstSeen/lastSeen stamps come from here too
  emitClockStateIfChanged(); // says something exactly once, and only if there is something to say

  m_activeDayCalendar.load( settings );
  noteActiveDay();

  // The pinned-message cache is seeded here, alongside every other
  // mp_settings-backed local fact this method already loads, rather than
  // lazily on first pinnedMessageUuid() call: that getter is a hot per-row
  // lookup (ChatMessageListModel::data()'s own IsPinnedRole) and must
  // never itself touch mp_settings/re-parse JSON.
  m_pinnedMessageByChatId = PinnedMessageStore::loadAll( settings );
  if( !m_dataFolderReadOnly )
    settings.remove( QLatin1String( c_retiredLastReactionsSettingsKey ) ); // the database answers it now (loadLastReactions())
  m_mutedChatIds = MutedChatStore::loadAll( settings ); // the same
  m_archivedChatIds = ArchivedChatStore::loadAll( settings ); // and again
  m_archivedChatIds.remove( ID_DEFAULT_CHAT ); // a hand-edited rc cannot archive it either
  m_archivedChatIds.remove( ID_LOCAL_USER );
  m_notificationsEnabled = settings.value( QLatin1String( c_notificationsEnabledSettingsKey ), true ).toBool();
  m_notificationSoundEnabled = settings.value( QLatin1String( c_notificationSoundSettingsKey ), true ).toBool();
  loadBeepSound( settings );
  m_windowAlertEnabled = settings.value( QLatin1String( c_windowAlertSettingsKey ), true ).toBool();
  m_autoAcceptE2EKeyChanges = settings.value( QLatin1String( c_autoAcceptE2EKeyChangesSettingsKey ), true ).toBool();
  m_deletesSecurely = settings.value( QLatin1String( c_alwaysDeleteSecurelySettingsKey ), true ).toBool(); // on for the beta, to be tried in the field
  m_dropGroupInvitationsFromNonContacts = settings.value( QLatin1String( c_dropGroupInvitationsFromNonContactsSettingsKey ), false ).toBool();
  m_acceptGroupInvitationsFromContacts = settings.value( QLatin1String( c_acceptGroupInvitationsFromContactsSettingsKey ), false ).toBool();
  m_inactiveUserDays = std::clamp( settings.value( QLatin1String( c_inactiveUserDaysSettingsKey ), c_defaultInactiveUserDays ).toInt(), 0, c_maxInactiveUserDays );
  m_groupMemberDays = std::clamp( settings.value( QLatin1String( c_groupMemberDaysSettingsKey ), c_defaultGroupMemberDays ).toInt(), 0, c_maxInactiveUserDays );
  loadUpdateSettings( settings );
  m_autoAcceptMaxSizeMiB = std::clamp( settings.value( QLatin1String( c_autoAcceptMaxSizeMiBSettingsKey ), defaultAutoAcceptMaxSizeMiB() ).toInt(),
                                       0, c_maxAutoAcceptMaxSizeMiB );
  restoreOwnPresence( settings );

  // No number of the scaling code is a literal: the `[Scaling]` section
  // overrides GossipConfig's own defaults, and --param=/set_parameter
  // override this in turn.
  m_gossipConfig = GossipConfigStore::load( settings );
  KeepaliveConfigStore::load( settings, m_keepaliveConfig, m_outboxConfig );
  setKeepaliveConfig( m_keepaliveConfig, m_outboxConfig ); // announce them: the sockets are built elsewhere
  setDialConfig( DialConfigStore::load( settings ) ); // announced the same way: the dialer lives on the network thread
  setNetworkLimitsConfig( NetworkLimitsConfigStore::load( settings ) ); // and so are the link limits
  setAnnounceConfig( AnnounceConfigStore::load( settings ) ); // and so is the lease's sender
  setDefaultChatConfig( DefaultChatConfigStore::load( settings ) );
  setStrangerChatConfig( StrangerChatConfigStore::load( settings ) );
  setGroupsConfig( GroupsConfigStore::load( settings ) );
  setMessageChangeConfig( MessageChangeConfigStore::load( settings ) );
  setConnectionTestConfig( ConnectionTestConfigStore::load( settings ) );
  setDatabaseConfig( DatabaseConfigStore::load( settings ) );
  m_networkClassifier.setConfig( NetworkClassifierConfigStore::load( settings ) );
  m_circlesOnEveryNetwork = LocalUserStore::loadCirclesOnEveryNetwork( settings );
  takeCircleNetworkRule();
  setPluginConfig( PluginConfigStore::load( settings ) ); // the plugin host's own [Plugins] section
  setConsoleConfig( ConsoleConfigStore::load( settings ) ); // the console's own [Console] section
  setMeshConfig( MeshConfigStore::load( settings ) );
  applyBeepDistanceOverBluetooth(); // the person's word over the file's number; a --param and the rc come after
  applyEarlierBeepsOverBluetooth(); // the same for the square's history
  setWakeConfig( WakeConfigStore::load( settings ) );
  setUpdateConfig( UpdateConfigStore::load( settings ) );
  setDiagnosticsConfig( DiagnosticsConfigStore::load( settings ) ); // the health checks' own [Diagnostics] section

  User local_user = LocalUserStore::loadOrCreate( settings, m_clockGuard.now(), []() { return LocalIdentity::suggestLocalUser(); },
                                                  LocalIdentity::tryDeriveFromOsAccount, !m_dataFolderReadOnly );
  if( !identity_override.isNull() )
    local_user.setPrivateUuid( identity_override );

  // The local profile must never end up nameless, and every path into it
  // can produce one: an OS account name that cleans away to nothing
  // (LocalIdentity::suggestLocalUser()), no OS account name at all, a
  // saved name that cleans away (LocalUserStore::loadOrCreate()), or a
  // User read back from a database row written before any of these rules
  // existed (User::fromJsonObject()). Done here, after the identity
  // override, because that is the first moment the uuid the fallback is
  // built from is final. It is an ordinary name from here on -- saved,
  // announced and renameable like any other -- and FirstRunScreen.qml
  // still asks the user for a real one.
  if( local_user.profile().displayName().isEmpty() )
  {
    UserProfile named_profile = local_user.profile();
    named_profile.setDisplayName( TextRules::fallbackName( local_user.privateUuid() ) );
    local_user.setProfile( named_profile );
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the local profile had no display name -- falling back to"
                        << qPrintable( LogText::quoted( named_profile.displayName() ) );
  }

  // Not persisted (see User's own doc comment on systemInfo() staying out
  // of toJsonObject()) -- recomputed fresh every run from whatever build
  // is actually running right now, the same reasoning a remote peer's own
  // copy is relearned fresh every connect rather than cached
  // (onUserPreferencesMessageReceived()).
  UserSystemInfo local_system_info = local_user.systemInfo();
  local_system_info.setAppVersion( app_version );
  local_system_info.setOperatingSystem( m_localOperatingSystem );
  local_user.setSystemInfo( local_system_info );

  // A freshly generated E2E identity (first ever run of this code on this
  // installation, or a first run of BeeBEEP altogether) is exactly the
  // kind of change that must reach every already-known peer, not just
  // ones met from now on -- bumping the local profile's lastModified()
  // here is enough to make that happen automatically, through the exact
  // mechanism that already exists for it: every peer's own
  // UserIdentityRequest (sent at every reconnect, see onPeerConnected())
  // declares what lastModified() it already has cached for us, and
  // onUserIdentityRequestReceived() already resends whenever ours is
  // newer. No separate "push my new key to everyone" path needed --
  // otherwise a freshly-generated key could go unnoticed by a peer who
  // already cached our identity from before this installation ever had
  // one. A loaded (not freshly generated) key changes nothing here: it is
  // by definition the same key every peer that has ever talked to us
  // already knows about.
  bool e2e_identity_freshly_generated = false;
  mp_compactInbox.reset(); // they refer to the identity replaced here
  mp_bluetoothRecognition.reset();
  mp_compactPairKeys.reset();
  mp_e2eIdentity = std::make_unique<E2EIdentityKeyExchange>(
    E2EIdentityStore::loadOrCreate( secret_store, local_user.privateUuid(), &e2e_identity_freshly_generated ) );
  if( !mp_e2eIdentity->privateKey().isEmpty() )
  {
    mp_compactPairKeys = std::make_unique<CompactPairKeysCache>( *mp_e2eIdentity );
    mp_bluetoothRecognition = std::make_unique<BluetoothRecognition>( *mp_compactPairKeys );
  }
  if( m_bluetoothAlwaysOn )
    rotateOwnBluetoothPresence(); // a presence needs the identity: none could be made before

  // Derived, never stored: the same E2E key gives the same signing key at every start (SigningIdentity).
  // No E2E key (the secret store unavailable, already logged by E2EIdentityStore) means no signing key either.
  mp_signingIdentity.reset();
  if( !mp_e2eIdentity->privateKey().isEmpty() )
  {
    bool signing_identity_ok = false;
    SigningIdentity signing_identity = SigningIdentity::fromE2EIdentity( *mp_e2eIdentity, &signing_identity_ok );
    if( signing_identity_ok )
      mp_signingIdentity = std::make_unique<SigningIdentity>( std::move( signing_identity ) );
    else
      qCWarning( lcCore ) << qPrintable( objectName() ) << "has no signing identity: its E2E identity could not be derived into one";
  }

  // The mesh's inbox needs both: the pair keys open a Sealed envelope, the
  // signing key says which Signed one is addressed here.
  if( mp_compactPairKeys && mp_signingIdentity )
  {
    mp_compactInbox = std::make_unique<CompactInbox>( *mp_compactPairKeys, mp_signingIdentity->publicKey(), CompactMeshRouter::c_maxPieces );
    applyPublicListening();
    mp_compactInbox->setReassemblyLimits( m_meshConfig.compactReassemblyMsecs, m_meshConfig.compactReassemblyGroups );
    m_compactInboxContactsDirty = true;
    m_bluetoothAnswerableKeysDirty = true;
  }

  // Signed once here, where the uuid and both keys are last set, and sent
  // in every identity answer (localIdentityPayload()).
  m_localBindingSignature.clear();
  if( mp_signingIdentity && !IdentityBinding::sign( *mp_signingIdentity, local_user.privateUuid(), mp_e2eIdentity->publicKey(), m_localBindingSignature ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "could not sign the binding of its signing key -- it is not sent";
    m_localBindingSignature.clear();
  }

  if( e2e_identity_freshly_generated )
  {
    UserProfile profile = local_user.profile();
    // LastWriterStamp, never the bare clock -- see updateLocalProfile() below.
    profile.setLastModified( LastWriterStamp::next( m_clockGuard.now(), profile.lastModified() ) );
    local_user.setProfile( profile );
    if( !m_dataFolderReadOnly )
      LocalUserStore::save( settings, local_user ); // persist the bump itself -- loadOrCreate() already saved the identity fields, this is a mutation made after it returned
    qCDebug( lcCore ) << qPrintable( objectName() ) << "generated a fresh E2E identity -- local profile lastModified bumped so every already-known peer learns it on next reconnect";
  }

  local_user.setPreferences( withCirclesPolicy( local_user.preferences() ) ); // the administrator's circles over the user's own, never saved over them
  m_userManager.setLocalUser( local_user );
  mp_pluginHost->announceCapabilities(); // a plugin registered before this point: the loaded preferences would not know it

  qCDebug( lcCore ) << qPrintable( objectName() ) << "local user is"
                     << qPrintable( m_userManager.localUser().profile().displayName() )
                     << qPrintable( m_userManager.localUser().privateUuid().toString( QUuid::WithoutBraces ) );
}

bool Core::updateLocalProfile( const UserProfile& new_profile )
{
  User local_user = m_userManager.localUser();
  UserProfile profile = TextRules::cleanProfile( new_profile );
  if( profile == local_user.profile() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "local profile update requested but nothing actually changed";
    return false;
  }

  // The first-character/length rules only for a name the user is changing:
  // one saved before they existed (an OS account like "_marco") must not
  // block editing an email.
  if( profile.displayName() != local_user.profile().displayName() && TextRules::validateName( new_profile.displayName() ) != TextRules::NameProblem::None )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing a local profile update -- the new display name breaks TextRules::validateName()";
    return false;
  }

  const UserProfile previous_profile = local_user.profile();
  // LastWriterStamp, never the bare clock: a peer's conditional fetch
  // (UserProfileRequest, onPeerConnected()) compares what it already has
  // against this, so a profile edited from a machine whose clock is behind
  // would otherwise never be fetched again, and one edited under a date in
  // the future would freeze.
  profile.setLastModified( LastWriterStamp::next( m_clockGuard.now(), previous_profile.lastModified() ) );
  local_user.setProfile( profile );
  m_userManager.setLocalUser( local_user );

  if( mp_settings && !m_dataFolderReadOnly )
    LocalUserStore::save( *mp_settings, local_user );

  const bool identity_changed = profile.displayName() != previous_profile.displayName() || profile.color() != previous_profile.color();

  const UserProfilePayload payload( profile );
  broadcastToAuthorizedOnlinePeers( Message( Message::Type::UserProfile, payload.toByteArray() ) );

  // displayName and color are never gated: every other online peer gets
  // the identity alone. **Deliberately to the authorized ones too, at every
  // edit, when there is a card**: the new profile version re-signed it, a
  // UserProfile carries none, and every group digest hashes the members'
  // cards -- without it they would keep the old one, and every connect's
  // digests would differ for the rest of the run.
  const bool has_card = localIdentityCard().isWellFormed();
  if( identity_changed || has_card )
  {
    const Message identity_message( Message::Type::UserIdentity, localIdentityPayload().toByteArray() );
    for( const User& user : m_userManager.remoteUsers() )
    {
      if( user.status() != User::Online )
        continue;
      const bool authorized = canShareProfileWith( user.id() );
      if( ( authorized && has_card ) || ( !authorized && identity_changed ) )
        post( user.id(), identity_message, SmartOutbox::Kind::FanOut );
    }
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "local profile updated and re-announced to every online peer (the full profile to authorized ones, the identity to the others)";
  postAnnounceBindingsToLinkedPeers(); // a new profile version: every linked peer is told at once
  emit userUpdated( ID_LOCAL_USER );
  return true;
}

bool Core::updateLocalPreferences( const UserPreferences& new_preferences )
{
  // The circles change only through setCircles(), where the
  // administrator's lock is checked: a caller's copy never moves them.
  UserPreferences preferences = new_preferences;
  preferences.setCircles( m_userManager.localUser().preferences().circles() );
  return replaceLocalPreferences( preferences );
}

bool Core::replaceLocalPreferences( const UserPreferences& new_preferences )
{
  User local_user = m_userManager.localUser();
  if( new_preferences == local_user.preferences() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "local preferences update requested but nothing actually changed";
    return false;
  }

  const bool relaying_turned_on = local_user.preferences().relayMode() == UserPreferences::RelayMode::Off
                                  && new_preferences.relayMode() != UserPreferences::RelayMode::Off;
  local_user.setPreferences( new_preferences );
  m_userManager.setLocalUser( local_user );

  if( mp_settings && !m_dataFolderReadOnly )
    LocalUserStore::save( *mp_settings, local_user );

  offerLocalPreferencesToOnlinePeers();

  // Peers ignored our earlier gossip as a route while we didn't relay
  // (onGossipMessageReceived()); announce every direct link again right
  // behind the new preferences, same outbox, so they arrive in that order.
  // Turning relaying off needs no counterpart: the preferences alone make
  // every peer drop us as a hop (onUserPreferencesMessageReceived()).
  if( relaying_turned_on )
  {
    for( VNumber peer_id : std::as_const( m_networkReachableUsers ) )
    {
      sendPeerListTo( peer_id );
      m_ticksSinceGossipDigest[ peer_id ] = 0;
    }
  }

  refreshDefaultChatCap(); // leaving or joining the room changes its reach

  qCDebug( lcCore ) << qPrintable( objectName() ) << "local preferences updated and re-announced to every online peer";
  emit userUpdated( ID_LOCAL_USER );
  return true;
}

void Core::setCirclesPolicy( const CirclesPolicy& policy )
{
  m_circlesPolicy = policy;
  if( policy.circles )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "has its circles set by the administrator:" << policy.circles->texts();
  if( policy.onEveryNetwork )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "has where its circles count set by the administrator: on every network" << *policy.onEveryNetwork;
  takeCircleNetworkRule();

  // Before initializeLocalUser() there is nothing to apply it to yet: it applies it itself.
  if( m_userManager.localUser().isValid() )
  {
    User local_user = m_userManager.localUser();
    local_user.setPreferences( withCirclesPolicy( local_user.preferences() ) );
    m_userManager.setLocalUser( local_user );
  }
  emit circlesChanged();
}

void Core::setLocalNodeClass( NodeClass node_class ) noexcept
{
  m_localNodeClass = node_class;
}

void Core::setLocalOperatingSystem( const QString& operating_system )
{
  m_localOperatingSystem = operating_system;
}

void Core::setLocalReadableImageTypes( const QStringList& mime_types )
{
  m_localReadableImageTypes = mime_types;
}

quint32 Core::localLinkCapabilities() const noexcept
{
  return static_cast<quint32>( LinkCapability::LanEndpoints ) | static_cast<quint32>( LinkCapability::ReducedPhotos );
}

CircleList Core::circles() const
{
  return m_userManager.localUser().preferences().circles();
}

CircleRefusal Core::setCircles( const CircleList& circles )
{
  if( isCirclesLocked() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refuses to change its circles: the administrator sets them";
    return CircleRefusal::Locked;
  }

  UserPreferences preferences = m_userManager.localUser().preferences();
  preferences.setCircles( circles );
  if( replaceLocalPreferences( preferences ) )
  {
    if( mp_settings && !m_dataFolderReadOnly )
      LocalUserStore::saveCircles( *mp_settings, circles );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "has new circles:" << circles.texts();
    circlesSightChanged();
  }
  return CircleRefusal::None;
}

bool Core::circlesOnEveryNetwork() const noexcept
{
  return m_circlesPolicy.onEveryNetwork.value_or( m_circlesOnEveryNetwork );
}

CircleRefusal Core::setCirclesOnEveryNetwork( bool on_every_network )
{
  if( isCirclesOnEveryNetworkLocked() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refuses to change where its circles count: the administrator sets it";
    return CircleRefusal::Locked;
  }
  if( m_circlesOnEveryNetwork == on_every_network )
    return CircleRefusal::None;

  m_circlesOnEveryNetwork = on_every_network;
  if( mp_settings && !m_dataFolderReadOnly )
    LocalUserStore::saveCirclesOnEveryNetwork( *mp_settings, on_every_network );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "circles count" << ( on_every_network ? "on every network" : "on private networks only" );
  takeCircleNetworkRule();
  if( !on_every_network )
  {
    // What was taken only because circles counted everywhere judges no longer: a link's declaration where they no
    // longer count, and the circles heard. **Deliberately every circle heard**: the list keeps no interface, and a
    // Private network's peers are noted again at their next Announce.
    const QList<VNumber> declared = m_circlesDeclaredOnLink.keys();
    for( VNumber user_id : declared )
    {
      if( !circlesCountWith( user_id ) )
        m_circlesDeclaredOnLink.remove( user_id );
    }
    const QList<QUuid> heard = m_circlesHeard.uuids();
    for( const QUuid& uuid : heard )
      m_circlesHeard.forget( uuid );
  }
  // Our circles now go, or no longer go, where they did not: each link's preferences say so first.
  offerLocalPreferencesToOnlinePeers();
  circlesSightChanged();
  return CircleRefusal::None;
}

void Core::circlesSightChanged()
{
  // At once, without restarting anything: an Announce saying so, then
  // every claim, held peer and link judged again.
  emit localAnnounceChanged( localAnnounce() );
  judgeSightAgain();
  emit circlesChanged();
}

void Core::offerLocalPreferencesToOnlinePeers()
{
  // Each its own: our circles only where they count with it.
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.status() == User::Online )
      post( user.id(), Message( Message::Type::UserPreferences, localPreferencesFor( user.id() ) ), SmartOutbox::Kind::FanOut );
  }
}

UserPreferences Core::withCirclesPolicy( UserPreferences preferences ) const
{
  if( m_circlesPolicy.circles )
    preferences.setCircles( *m_circlesPolicy.circles );
  return preferences;
}

bool Core::updateLocalAvatar( const QByteArray& png_bytes )
{
  if( !PngImage::isAcceptableAvatar( png_bytes ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing a local avatar that is not a PNG of at most"
                        << PngImage::c_maxAvatarDimension << "x" << PngImage::c_maxAvatarDimension << "pixels and" << PngImage::c_maxAvatarBytes << "bytes";
    return false;
  }

  User local_user = m_userManager.localUser();
  UserAvatar avatar = local_user.avatar();
  const UserMedia previous_avatar = avatar.avatar();
  avatar.setAvatarPng( png_bytes );
  if( avatar.avatar() == previous_avatar )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "local avatar update requested but the image is identical to the current avatar";
    return false;
  }

  avatar.setLastModified( LastWriterStamp::next( m_clockGuard.now(), local_user.avatar().lastModified() ) ); // see updateLocalProfile()'s own comment
  local_user.setAvatar( avatar );
  m_userManager.setLocalUser( local_user );

  if( mp_settings && !m_dataFolderReadOnly )
    LocalUserStore::save( *mp_settings, local_user );

  const UserAvatarPayload payload( avatar );
  broadcastToOnlinePeers( Message( Message::Type::UserAvatar, payload.toByteArray() ) );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "local avatar updated and re-announced to every online peer";
  postAnnounceBindingsToLinkedPeers(); // a new avatar version: every linked peer is told at once
  emit userUpdated( ID_LOCAL_USER );
  return true;
}

LocalAnnounce Core::localAnnounce() const
{
  const User& local_user = m_userManager.localUser();
  LocalAnnounce local_announce;
  local_announce.circles = local_user.preferences().circles();
  local_announce.nodeClass = m_localNodeClass;
  return local_announce;
}

bool Core::isLocalProfileConfigured() const
{
  return mp_settings == Q_NULLPTR || LocalUserStore::hasBeenConfigured( *mp_settings );
}

void Core::confirmLocalProfile()
{
  if( mp_settings && !m_dataFolderReadOnly )
    LocalUserStore::markConfigured( *mp_settings );

  emit userUpdated( ID_LOCAL_USER );
  emit localProfileConfirmed();
}

void Core::useSeparateIdentity()
{
  const bool ready = mp_settings && mp_secretStore
                     && !SeparateIdentity::apply( *mp_settings, *mp_secretStore, m_userManager.localUser().privateUuid() ).isNull();
  emit separateIdentityReady( ready );
}

void Core::retryDatabaseOpen()
{
  m_databaseRetryPending = true;
  emit databaseRetryRequested();
}

void Core::startFreshDatabase()
{
  // Never beside secrets this computer's key does not open: the database alone aside would be the wrong half.
  if( m_databaseOpenFailure == DatabaseOpenFailure::KeyMissing )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "start fresh refused: the secrets file does not open with this computer's key";
    return;
  }
  emit databaseStartFreshRequested();
}

void Core::startWithNewKeys()
{
  // **Only the person's answer to that one screen**: the console's word for a state in which nothing may be minted.
  if( m_databaseOpenFailure != DatabaseOpenFailure::KeyMissing )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "start with new keys refused: the secrets file is not the one this computer's key cannot open";
    return;
  }
  emit databaseNewKeysRequested();
}

bool Core::startBackupExport( const QString& target_path, QString&& password )
{
  if( !m_backupExportStart )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "backup refused: no export is wired in this run";
    SecretBytes::wipe( password ); // handed over by move: this holder's characters are the only ones
    password.clear();
    return false;
  }
  return m_backupExportStart( target_path, std::move( password ) );
}

BackupRestoreResult Core::restoreBackup( QString&& password, qint64* needed_bytes )
{
  if( !m_backupRestorer || m_databaseOpenFailure != DatabaseOpenFailure::RestorePending )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "restore refused: no backup waits for its password";
    SecretBytes::wipe( password ); // the copy C++ holds; a text field's and the script engine's are beyond reach
    password.clear();
    return BackupRestoreResult::FailedNothingMoved;
  }
  return m_backupRestorer( std::move( password ), needed_bytes );
}

void Core::setBackupRestorer( std::function<BackupRestoreResult( QString&& password, qint64* needed_bytes )> restore )
{
  m_backupRestorer = std::move( restore );
}

void Core::cancelBackupExport()
{
  if( m_backupExportCancel )
    m_backupExportCancel();
}

void Core::setBackupExportStarter( std::function<bool( const QString& target_path, QString&& password )> start, std::function<void()> cancel )
{
  m_backupExportStart = std::move( start );
  m_backupExportCancel = std::move( cancel );
}

void Core::reportBackupExportProgress( BackupExport::Step step, int percent )
{
  emit backupExportProgress( step, percent );
}

void Core::reportBackupExportFinished( BackupExportResult result, qint64 needed_bytes )
{
  emit backupExportFinished( result, needed_bytes );
}

void Core::setLocalIdentitySeed( const LocalIdentity::OsAccountInfo& seed )
{
  m_localIdentitySeed = seed;
}

const LocalIdentity::OsAccountInfo& Core::localIdentitySeed() const noexcept
{
  return m_localIdentitySeed;
}

void Core::loadSavedUsers( const QList<User>& users )
{
  for( const User& user : users )
    m_userManager.setUser( user );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "loaded" << users.size() << "saved user(s) from the database";
  // On the air before the contacts were known: their slots now.
  if( m_bluetoothAlwaysOn )
    rotateOwnBluetoothPresence();
}

void Core::requestUserProfileDetails( VNumber user_id )
{
  const User user = m_userManager.findUser( user_id );
  if( user.status() != User::Online )
    return; // nothing live to ask right now; no queuing for later

  // Deliberately no known timestamp: a UserIdentity already carries the
  // shared UserProfile::lastModified(), so a peer that only ever sent us its
  // identity (we were not its Contact then) would otherwise answer "you
  // already have it" and the extended fields would never arrive.
  const UserProfileRequestPayload profile_request( ( QDateTime() ) );
  sendToReachablePeer( user_id, Message( Message::Type::UserProfileRequest, profile_request.toByteArray() ) );

  const UserAvatarRequestPayload avatar_request( user.avatar().lastModified() );
  sendToReachablePeer( user_id, Message( Message::Type::UserAvatarRequest, avatar_request.toByteArray() ) );
}

bool Core::circlesCountWith( VNumber user_id ) const
{
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  if( std::ranges::any_of( links, [ this ]( const PeerLink& link ) {
        // A Bluetooth link has no network of its own: it counts only where circles count on every network.
        return link.linkClass == PeerLink::Class::Bluetooth ? m_circleNetworkRule.countsOnEveryNetwork()
                                                           : m_circleNetworkRule.countsFromLocalAddress( link.localAddress );
      } ) )
    return true;
  // **The link's own end before the link is up**: a peer's first messages are delivered as its link becomes ready,
  // ahead of the link itself, and the answer to them must already know.
  const auto resolved = m_resolvedLinkLocalAddresses.constFind( user_id );
  return resolved != m_resolvedLinkLocalAddresses.cend() && m_circleNetworkRule.countsFromLocalAddress( resolved.value() );
}

QByteArray Core::localPreferencesFor( VNumber user_id ) const
{
  return localPreferencesPayload( m_userManager.localUser().preferences(), isLegacyPeer( user_id ) || circlesCountWith( user_id ) ).toByteArray();
}

UserPreferencesPayload Core::localPreferencesPayload( const UserPreferences& preferences, bool with_circles ) const
{
  const User& local_user = m_userManager.localUser();
  const UserSystemInfo& local_system_info = local_user.systemInfo();
  UserPreferences sent = preferences;
  if( !with_circles )
    sent.setCircles( CircleList() ); // circles organise offices, they are not for airports
  sent.setNodeClass( m_localNodeClass );
  sent.setLinkCapabilities( localLinkCapabilities() );
  sent.setReadableImageTypes( m_localReadableImageTypes );
  UserPreferencesPayload payload( sent, local_system_info.appVersion(), local_system_info.operatingSystem() );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  const bool legacy_bridge_enabled = legacyBridgeEnabled();
#else
  const bool legacy_bridge_enabled = false;
#endif
  const LocalIdentity::OsAccountInfo announced = LocalIdentity::accountToAnnounce( m_localIdentitySeed, local_user.privateUuid(), legacy_bridge_enabled );
  payload.setOsAccount( announced.accountName, announced.domainName );
  return payload;
}

void Core::offerPreferences( VNumber user_id )
{
  const QByteArray own = localPreferencesFor( user_id );
  if( isLegacyPeer( user_id ) )
  {
    sendToReachablePeer( user_id, Message( Message::Type::UserPreferences, own ) );
    return;
  }

  m_peerPreferencesOnTheirWay.remove( user_id ); // this link's exchange decides again
  const auto held = m_peerPreferencesBytes.constFind( user_id );
  const PreferencesExchange exchange{ preferencesDigestOf( own ), held != m_peerPreferencesBytes.constEnd() ? preferencesDigestOf( *held ) : 0 };
  sendToReachablePeer( user_id, Message( Message::Type::PreferencesExchange, packPreferencesExchange( exchange ) ) );
}

void Core::onPreferencesExchangeReceived( VNumber user_id, const Message& message )
{
  if( m_deliveringRelayedMessage )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a relayed PreferencesExchange claimed by user id" << user_id;
    return;
  }

  bool ok = false;
  const PreferencesExchange exchange = unpackPreferencesExchange( message.data(), &ok );
  if( !ok )
    warnMalformed( user_id, message.type() ); // answered all the same: our preferences go whole

  // Ours, whole, unless the copy it holds is our current one.
  const QByteArray own = localPreferencesFor( user_id );
  if( !ok || exchange.heldDigest != preferencesDigestOf( own ) )
    sendToReachablePeer( user_id, Message( Message::Type::UserPreferences, own ) );

  // Its, as if they had just arrived, when what we keep is what it has: its sight judged, its row brought back.
  // Otherwise they are on their way, behind this exchange, and its gossip may overtake them.
  const auto held = m_peerPreferencesBytes.constFind( user_id );
  if( ok && held != m_peerPreferencesBytes.constEnd() && exchange.ownDigest == preferencesDigestOf( *held ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "has the preferences we keep -- applying them, none sent";
    onUserPreferencesMessageReceived( user_id, Message( Message::Type::UserPreferences, *held ) );
  }
  else if( ok )
    m_peerPreferencesOnTheirWay.insert( user_id, m_monotonicClock.elapsed() + m_keepaliveConfig.circlesHoldWaitMsecs );
}

void Core::applyDuePreferences()
{
  const QList<QPair<VNumber, QByteArray>> due = m_preferencesPace.takeDue( m_monotonicClock.elapsed() );
  for( const QPair<VNumber, QByteArray>& waiting : due )
  {
    m_applyingPacedPreferences = true;
    onUserPreferencesMessageReceived( waiting.first, Message( Message::Type::UserPreferences, waiting.second ) );
    m_applyingPacedPreferences = false;
  }
}

bool Core::knowsPreferencesOf( VNumber user_id ) const
{
  const User user = m_userManager.findUser( user_id );
  return user.isValid() && user.lastConnection().isValid() && !m_firstPreferencesAwaited.contains( user_id );
}

void Core::onUserPreferencesMessageReceived( VNumber user_id, const Message& message )
{
  // **What decides goes at once**: a peer held for its circles, its first preferences, or the ones an exchange said
  // are on their way. Anything else is a repeat, or a change of a peer already judged.
  const bool decides = m_pendingSight.isWaiting( user_id ) || m_firstPreferencesAwaited.contains( user_id ) || m_peerPreferencesOnTheirWay.contains( user_id );
  if( !decides )
  {
    // The same bytes again change nothing -- no decode, no save, no redraw -- while they are still the peer's last
    // word on its circles. **Not after an Announce of it heard since**: the last word decides, and the same
    // preferences then say their circles again (declaredSightFacts()).
    const auto kept = m_peerPreferencesBytes.constFind( user_id );
    if( kept != m_peerPreferencesBytes.constEnd() && *kept == message.data() )
    {
      const User user = m_userManager.findUser( user_id );
      const bool still_last_word = !circlesCountWith( user_id )
                                   || ( m_circlesDeclaredOnLink.contains( user_id )
                                        && m_circlesDeclaredOnLink.value( user_id ) >= m_circlesHeard.heardOf( user.privateUuid() ).value_or( CirclesHeard::Heard() ).notedAt );
      if( user.isValid() && still_last_word )
        return;
    }
    // A leading-and-trailing pace: the first few in the window at once, then only the newest, at the window's end.
    if( !m_applyingPacedPreferences && !m_preferencesPace.admits( user_id, message.data(), m_monotonicClock.elapsed() ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "holds the preferences of user id" << user_id << "for the end of its window -- the newest only";
      return;
    }
  }

  bool ok = false;
  const UserPreferencesPayload preferences_data = UserPreferencesPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( user_id, message.type() );
    return;
  }

  User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  m_peerPreferencesBytes.insert( user_id, message.data() ); // what the next link's exchange compares
  m_peerPreferencesOnTheirWay.remove( user_id );
  const std::optional<CircleSight::Facts> previous_facts = linkDeclaredSightFacts( user ); // before this declaration
  user.setPreferences( preferences_data.preferences() );
  m_firstPreferencesAwaited.remove( user_id );
  const bool was_held = m_pendingSight.isWaiting( user_id );
  // Never a 5.x peer's: the bridge hands its preferences over before it
  // reports the peer connected, and asked our half at its HELLO already.
  // Its circles count only where circles count with it: elsewhere it declared none, for sight.
  const bool circles_count = circlesCountWith( user_id );
  if( circles_count && ( isLinkedPeer( user_id ) || m_pendingSight.contains( user_id ) ) )
    m_circlesDeclaredOnLink.insert( user_id, ++m_sightDeclarationsArrived ); // weighed against an Announce by which came later
  else if( !circles_count )
    m_circlesDeclaredOnLink.remove( user_id );

  // A hop that stopped relaying is no hop at all any more.
  if( user.preferences().relayMode() == UserPreferences::RelayMode::Off )
    forgetRelayRoutesVia( user_id );

  // Not persisted (see User's own doc comment on systemInfo() staying out
  // of toJsonObject()) -- relearned fresh every connect since
  // UserPreferences, unlike UserIdentity, is sent unconditionally with no
  // staleness gate; see UserPreferencesPayload's own class comment for why
  // these fields specifically ride along here.
  UserSystemInfo system_info = user.systemInfo();
  system_info.setAppVersion( preferences_data.appVersion() );
  system_info.setOperatingSystem( preferences_data.operatingSystem() );
  user.setSystemInfo( system_info );

  m_userManager.setUser( user );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "received preferences from" << qPrintable( LogText::quoted( user.profile().displayName() ) )
                     << "(id" << user_id << "): participatesInDefaultChat" << user.preferences().participatesInDefaultChat()
                     << "relayMode" << qPrintable( UserPreferences::relayModeToString( user.preferences().relayMode() ) )
                     << "appVersion" << user.systemInfo().appVersion()
                     << "operatingSystem" << user.systemInfo().operatingSystem() << "linkCapabilities" << Qt::hex << user.preferences().linkCapabilities() << Qt::dec
                     << "circles" << user.preferences().circles().texts();

  // Judged on what it just declared, held or linked: out of sight, every
  // link of it closes and nothing else of it is acted on. Its circles stay
  // with its row, to be shown.
  if( ( was_held || isLinkedPeer( user_id ) ) && circles_count
      && !CircleSight::inSight( localSightFacts(), CircleSight::Facts{ user.preferences().circles(), user.preferences().nodeClass() } ) )
  {
    closeLinksForSight( user_id, LinkByeReason::OutOfSight );
    withdrawGroupCopiesOutOfSight();
    emit userUpdated( user_id );
    return;
  }

  updateDefaultGroupMembership( user );
  emit userUpdated( user_id );
  if( circles_count )
    gossipSightOf( user_id, previous_facts ); // two of our peers not linked to each other learn what we see of them
  nudgeIfPeerIsNewer( user );
  sendLanEndpointsIfDue( user_id ); // what it understands is known now

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // Only the bridge reads it (a group member record); a build without
  // the bridge has decoded it and drops it here. **Checked, not
  // trusted**: the rule the sender follows
  // (LocalIdentity::accountToAnnounce()) is verified here too, so a peer
  // can never have our bridge describe it to an old client under an
  // account its uuid does not come from -- someone else's contact there.
  if( legacyBridgeEnabled() && !preferences_data.accountName().trimmed().isEmpty() )
  {
    if( LocalIdentity::deriveFromAccountAndDomain( preferences_data.accountName(), preferences_data.domainName() ) == user.privateUuid() )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "announced the OS account its identity is derived from";
      emit legacyAccountAnnounced( user.privateUuid(), preferences_data.accountName(), preferences_data.domainName() );
    }
    else
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "announced an OS account its identity is not derived from -- ignoring it";
    }
  }
#endif

  // Last: in sight, a peer held until now arrives, and what it sent meanwhile follows.
  if( was_held )
    admitPeer( user_id );
}

void Core::onUserIdentityRequestReceived( VNumber user_id, const Message& message )
{
  bool ok = false;
  const UserIdentityRequestPayload request = UserIdentityRequestPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( user_id, message.type() );
    return;
  }

  const UserProfile& local_profile = m_userManager.localUser().profile();
  const QDateTime& peer_known_last_modified = request.knownLastModified();

  // A profile never modified has no identity to send, whatever is asked:
  // its null timestamp would overwrite what the peer stored.
  if( !local_profile.lastModified().isValid() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "our identity was never set; not answering user id" << user_id;
    return;
  }

  const bool ours_is_newer = !peer_known_last_modified.isValid() || local_profile.lastModified() > peer_known_last_modified;
  // A peer holding no signing key of ours gets the identity anyway: no
  // timestamp is bumped for a signing key. **Every such request is
  // answered** -- the requester asks only while it has none pinned
  // (postIdentityRequests()), so the flag itself is the rate control --
  // **even with no signing key to give**: the answer is what ends the
  // requester's identity exchange, and its join event about us waits for
  // that end (Core::releaseJoinEventAwaitingIdentity()).
  const bool signing_key_asked = request.wantsSigningKey();
  if( !ours_is_newer && !signing_key_asked )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "already has our current identity; not resending it";
    return;
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << ( ours_is_newer ? "our identity is newer than what user id" : "answering the signing-key request of user id" ) << user_id
                     << ( ours_is_newer ? "has; queuing it" : "with our identity (and our signing key, if we have one)" );

  post( user_id, Message( Message::Type::UserIdentity, localIdentityPayload().toByteArray() ), SmartOutbox::Kind::Fresh );
}

void Core::applySigningKey( VNumber user_id, const UserIdentityPayload& identity_data )
{
  if( identity_data.signingPublicKey().isEmpty() )
    return;

  User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  // Accepted only over a link whose handshake proves the pinned E2E key:
  // that is what ties the signing key to the E2E key's owner (IdentityBinding).
  // Never from gossip or a relay -- anyone can wrap a UserIdentity naming
  // user_id as origin -- never over a link proving another key.
  if( m_deliveringRelayedMessage )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "sent a signing key through a relay -- ignored";
    return;
  }
  if( !isIdentityProven( user_id ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "sent a signing key with no link proving its pinned E2E key -- ignored";
    return;
  }
  // **A key change nobody confirmed signs for no one**: whoever holds the
  // new key may have guessed the uuid, and a signing key from its own seed
  // would let it sign as that person. Asked again at the confirmation.
  if( user.isE2eKeyChangeUnconfirmed() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "sent a signing key while its key change waits for confirmation -- ignored";
    return;
  }

  // A payload announcing another E2E key than the pin (its own key field is
  // never applied over a keyed link) cannot bind a key to the pin: not judged.
  if( identity_data.e2ePublicKey() != user.e2ePublicKey() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "sent a signing key bound to another E2E key than the pinned one -- ignored";
    return;
  }

  // The two keys are one identity's by arithmetic: the E2E key is the signing key's conversion.
  if( !Ed25519Utils::isIdentityPair( user.e2ePublicKey(), identity_data.signingPublicKey() ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "sent a signing key whose conversion is not its pinned E2E key -- ignored";
    m_networkStats.noteSigningKeyRejected();
    return;
  }

  if( !IdentityBinding::verify( user.privateUuid(), user.e2ePublicKey(), identity_data.signingPublicKey(), identity_data.bindingSignature() ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "sent a signing key whose binding to its uuid and pinned E2E key does not verify -- ignored";
    m_networkStats.noteSigningKeyRejected();
    return;
  }

  if( identity_data.signingPublicKey() == user.signingPublicKey() )
    return;

  // **Follows the E2E key's owner**: whoever proves the pinned E2E key
  // speaks for its signing key, so a different one it binds replaces the
  // pinned one.
  if( !user.signingPublicKey().isEmpty() )
    qCWarning( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "replaced its signing key"
                         << user.signingPublicKey().toHex().left( 16 ).constData() << "with"
                         << identity_data.signingPublicKey().toHex().left( 16 ).constData() << "under the same E2E key";
  else
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "proved signing key"
                       << identity_data.signingPublicKey().toHex().left( 16 ).constData() << "-- pinned";

  user.setSigningPublicKey( identity_data.signingPublicKey() );
  m_userManager.setUser( user );
  m_networkStats.noteSigningKeyPinned();
  emit userUpdated( user_id );
  refreshHeardInBroadcast( user ); // its Announces may have been heard before the key was pinned
}

void Core::keepOwnIdentityCard( VNumber user_id, const QByteArray& card_bytes )
{
  // The applySigningKey() conditions: never relayed, only over a link
  // proving the pinned E2E key -- and the card's keys must be both pins,
  // which that call has just brought up to date.
  // A card over the one cap is never kept: every reader would skip it, and an answer carrying it would carry nothing for it.
  if( card_bytes.isEmpty() || card_bytes.size() > IdentityCardsPayload::maxCardBytes() || m_deliveringRelayedMessage || !isIdentityProven( user_id ) )
    return;

  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.identityCard() == card_bytes )
    return;

  bool ok = false;
  const IdentityCardPayload card = IdentityCardPayload::fromByteArray( card_bytes, &ok );
  if( !ok || !card.isWellFormed() || !card.verifySelf() || card.uuid() != user.privateUuid()
      || card.e2ePublicKey() != user.e2ePublicKey() || card.signingPublicKey() != user.signingPublicKey() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "sent an identity card that is not its own pinned keys' -- not kept";
    return;
  }

  user.setIdentityCard( card_bytes );
  m_userManager.setUser( user );
  sendOwedIdentityCard( user, card_bytes );
  emit userUpdated( user_id ); // what persists the row (the card is kept to be forwarded, nothing shown changes)
}

void Core::sendOwedIdentityCard( const User& user, const QByteArray& card_bytes )
{
  const QList<OwedIdentityCard> owed = m_identityCardsOwed.take( user.privateUuid() );
  const qint64 now_msecs = m_monotonicClock.elapsed();
  for( const OwedIdentityCard& ask : owed )
  {
    if( now_msecs - ask.atMsecs >= m_gossipConfig.identityCardRequestMsecs )
      continue; // its asker stopped waiting: the card would arrive unasked
    const User asker = m_userManager.findUser( ask.askerId );
    if( !asker.isValid() || asker.status() != User::Online || areKnownOutOfSight( user.privateUuid(), asker.privateUuid() ) )
      continue;
    m_networkStats.noteIdentityCardSent();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "handing the identity card of" << qPrintable( userLogLabel( user ) ) << "to user id" << ask.askerId
                       << "-- it asked before the card was here";
    post( ask.askerId, Message( Message::Type::IdentityCards, IdentityCardsPayload( { card_bytes } ).toByteArray() ), SmartOutbox::Kind::Fresh );
  }
}

bool Core::isKnownOnlyByGossip( const User& user ) const
{
  return user.isValid() && user.id() != ID_LOCAL_USER && !user.profile().lastModified().isValid() && user.identityCard().isEmpty();
}

void Core::requestIdentityCardsFrom( VNumber peer_id, const QList<QUuid>& user_uuids )
{
  if( user_uuids.isEmpty() || m_deliveringRelayedMessage || m_userManager.findUser( peer_id ).status() != User::Online )
    return;

  // What waited longer than its answer could take is forgotten here, the one place that adds: the table never
  // outgrows the people known only by gossip, and the next gossip naming one of them asks again.
  const qint64 now_msecs = m_monotonicClock.elapsed();
  for( auto it = m_identityCardsAsked.begin(); it != m_identityCardsAsked.end(); )
  {
    if( now_msecs - it.value().atMsecs >= m_gossipConfig.identityCardRequestMsecs )
      it = m_identityCardsAsked.erase( it );
    else
      ++it;
  }

  QList<QUuid> asked_uuids;
  for( const QUuid& user_uuid : user_uuids )
  {
    if( asked_uuids.size() >= IdentityCardRequestPayload::maxUuids() )
      break;
    if( m_identityCardsAsked.contains( user_uuid ) )
      continue; // asked already, of this peer or another: that answer comes first
    m_identityCardsAsked.insert( user_uuid, AskedIdentityCard{ peer_id, now_msecs } );
    asked_uuids.append( user_uuid );
  }
  if( asked_uuids.isEmpty() )
    return;

  m_networkStats.noteIdentityCardRequestSent();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "asking user id" << peer_id << "for the identity cards of" << asked_uuids.size()
                     << "peer(s) known here only by its gossip";
  post( peer_id, Message( Message::Type::IdentityCardRequest, IdentityCardRequestPayload( asked_uuids ).toByteArray() ), SmartOutbox::Kind::Fresh );
}

void Core::onIdentityCardRequestReceived( VNumber sender_user_id, const Message& message )
{
  if( m_deliveringRelayedMessage )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping a relayed IdentityCardRequest originating from user id" << sender_user_id;
    return;
  }

  bool ok = false;
  const IdentityCardRequestPayload request = IdentityCardRequestPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  QSet<QUuid> gossiped_uuids;
  for( const GossipEntry& entry : peerListEntriesFor( sender_user_id ) )
    gossiped_uuids.insert( entry.userUuid );

  // What its asker stopped waiting for is forgotten here, the one place that adds.
  const qint64 now_msecs = m_monotonicClock.elapsed();
  for( auto it = m_identityCardsOwed.begin(); it != m_identityCardsOwed.end(); )
  {
    it.value().removeIf( [ this, now_msecs ]( const OwedIdentityCard& owed ) { return now_msecs - owed.atMsecs >= m_gossipConfig.identityCardRequestMsecs; } );
    if( it.value().isEmpty() )
      it = m_identityCardsOwed.erase( it );
    else
      ++it;
  }
  for( auto it = m_identityCardsAnswered.begin(); it != m_identityCardsAnswered.end(); )
  {
    it.value().removeIf( [ this, now_msecs ]( QHash<QUuid, qint64>::iterator answered ) { return now_msecs - answered.value() >= m_gossipConfig.identityCardRequestMsecs; } );
    if( it.value().isEmpty() )
      it = m_identityCardsAnswered.erase( it );
    else
      ++it;
  }
  QHash<QUuid, qint64>& answered_to_asker = m_identityCardsAnswered[ sender_user_id ];

  QList<QByteArray> cards;
  QSet<QByteArray> card_set;
  for( const QUuid& user_uuid : request.userUuids() )
  {
    if( !gossiped_uuids.contains( user_uuid ) )
      continue; // not someone we tell it about
    const User user = m_userManager.findUserByUuid( user_uuid );
    if( !user.isValid() )
      continue;
    if( !user.identityCard().isEmpty() )
    {
      if( answered_to_asker.contains( user_uuid ) )
        continue; // sent to this asker within identityCardRequestMsecs: a repeat, not a new ask
      answered_to_asker.insert( user_uuid, now_msecs );
      if( !card_set.contains( user.identityCard() ) ) // a set beside the list: a request names up to thousands
      {
        card_set.insert( user.identityCard() );
        cards.append( user.identityCard() );
      }
      continue;
    }
    // Met here, but her identity exchange has not handed over her card yet -- two peers reaching us together ask
    // for each other in that window: owed, handed over by keepOwnIdentityCard() the moment it arrives.
    QList<OwedIdentityCard>& owed = m_identityCardsOwed[ user_uuid ];
    const auto same_asker = std::ranges::find( owed, sender_user_id, &OwedIdentityCard::askerId );
    if( same_asker != owed.end() )
      same_asker->atMsecs = now_msecs;
    else
      owed.append( OwedIdentityCard{ sender_user_id, now_msecs } );
  }

  for( qsizetype i = 0; i < cards.size(); ++i )
    m_networkStats.noteIdentityCardSent();
  // Under a byte budget per message, never one frame-sized answer: the asker applies card by card, so several are one.
  const QList<QList<QByteArray>> answers = IdentityCardsPayload::splitUnderBudget( cards, IdentityCardsPayload::maxAnswerBytes() );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "answering the IdentityCardRequest of user id" << sender_user_id << "with" << cards.size()
                     << "card(s) of the" << request.userUuids().size() << "asked, in" << answers.size() << "message(s)";
  for( const QList<QByteArray>& answer : answers )
    post( sender_user_id, Message( Message::Type::IdentityCards, IdentityCardsPayload( answer ).toByteArray() ), SmartOutbox::Kind::Fresh );
}

void Core::sendOwnCardThroughRelay( VNumber user_id )
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || isUserBlocked( user.privateUuid() ) )
    return;
  const qint64 now_msecs = m_monotonicClock.elapsed();
  const auto sent = m_ownCardSentThroughRelay.constFind( user_id );
  if( sent != m_ownCardSentThroughRelay.constEnd() && now_msecs - sent.value() < m_outboxConfig.relayIdentityRequestMsecs )
    return; // sent already: the origin's retry comes first
  const IdentityCardPayload card = localIdentityCard();
  if( !card.isWellFormed() )
    return;
  m_ownCardSentThroughRelay.insert( user_id, now_msecs );
  qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "has no key of ours here or there -- our identity card goes to it through the relay, in clear";
  post( user_id, Message( Message::Type::IdentityCards, IdentityCardsPayload( { card.toByteArray() } ).toByteArray() ), SmartOutbox::Kind::Fresh );
}

void Core::onIdentityCardsReceived( VNumber sender_user_id, const Message& message )
{
  if( m_deliveringRelayedMessage )
  {
    // Through a relay, only the origin's own card, unasked, while its key is
    // not pinned here: the answer to a plain envelope it refused. Gossip's
    // trust, as any card a third party hands over (applyE2EIdentityUpdate()).
    bool relayed_ok = false;
    const IdentityCardsPayload relayed = IdentityCardsPayload::fromByteArray( message.data(), &relayed_ok );
    const User origin = m_userManager.findUser( sender_user_id );
    bool card_ok = false;
    const IdentityCardPayload card = relayed_ok && relayed.cards().size() == 1 ? IdentityCardPayload::fromByteArray( relayed.cards().constFirst(), &card_ok ) : IdentityCardPayload();
    if( !card_ok || !origin.isValid() || !origin.e2ePublicKey().isEmpty() || card.uuid() != origin.privateUuid()
        || !card.isWellFormed() || !card.verifySelf() || !Ed25519Utils::isIdentityPair( card.e2ePublicKey(), card.signingPublicKey() ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping relayed IdentityCards originating from user id" << sender_user_id << "-- not its own card, or its key is pinned";
      return;
    }
    m_networkStats.noteIdentityCardReceived();
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( origin ) ) << "sent its own identity card through a relay -- its key is taken, to seal to it";
    applyE2EIdentityUpdate( sender_user_id, card.e2ePublicKey(), Core::TrustSource::NetworkGossip );
    return;
  }

  bool ok = false;
  const IdentityCardsPayload payload = IdentityCardsPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }
  for( int skipped = 0; skipped < payload.skippedCards(); ++skipped )
    m_networkStats.noteIdentityCardRejected(); // over the cap: read past, the others kept

  const QUuid neighbour_uuid = m_userManager.findUser( sender_user_id ).privateUuid();
  // Counted once: an answer may carry thousands of cards, and each count scans every row.
  int rows_minted = cardRowsMintedBy( neighbour_uuid );
  for( const QByteArray& card_bytes : payload.cards() )
  {
    bool card_ok = false;
    const IdentityCardPayload card = IdentityCardPayload::fromByteArray( card_bytes, &card_ok );
    if( !card_ok )
    {
      m_networkStats.noteIdentityCardRejected();
      continue;
    }
    const auto asked = m_identityCardsAsked.find( card.uuid() );
    if( asked == m_identityCardsAsked.end() || asked.value().askedOf != sender_user_id )
    {
      m_networkStats.noteIdentityCardUnasked();
      qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping the identity card of" << qPrintable( card.uuid().toString( QUuid::WithoutBraces ) )
                         << "from user id" << sender_user_id << "-- not asked of it";
      continue;
    }
    m_identityCardsAsked.erase( asked );
    m_networkStats.noteIdentityCardReceived();

    const User holder_before = m_userManager.findUserByUuid( card.uuid() );
    if( !holder_before.isValid() && rows_minted >= m_gossipConfig.cardRowsPerNeighbour )
    {
      m_networkStats.noteCardRowRefused(); // stays a hint
      continue;
    }
    const QString name_before = holder_before.profile().displayName();
    applyIdentityCard( card_bytes, sender_user_id, Core::TrustSource::NetworkGossip );
    const User named_user = m_userManager.findUserByUuid( card.uuid() );
    if( !holder_before.isValid() && named_user.isValid() )
    {
      noteRowMintedFromCard( card.uuid(), neighbour_uuid );
      ++rows_minted;
    }
    if( named_user.isValid() && named_user.profile().displayName() != name_before )
      qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( named_user ) ) << "took its name from the identity card handed over by user id" << sender_user_id;
  }
}

void Core::requestIdentityThroughRelay( VNumber user_id, const QDateTime& profile_version )
{
  if( !profile_version.isValid() || user_id == ID_LOCAL_USER )
    return;
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.status() == User::Online || isUserBlocked( user.privateUuid() ) )
    return; // a direct link has its own identity exchange
  const QDateTime& held_version = user.profile().lastModified();
  if( held_version.isValid() && profile_version <= held_version )
    return;

  const qint64 now_msecs = m_monotonicClock.elapsed();
  const auto asked = m_identityRequestedThroughRelay.constFind( user_id );
  if( asked != m_identityRequestedThroughRelay.constEnd() && now_msecs - asked.value() < m_outboxConfig.relayIdentityRequestMsecs )
    return; // asked already: its answer comes first
  m_identityRequestedThroughRelay.insert( user_id, now_msecs );

  m_networkStats.noteIdentityRequestThroughRelay();
  qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "has a newer profile than the one held -- asking it for its identity through a relay";
  // Fresh, so it leaves through the relay now; sealed end to end like every relayed message to a peer whose key is held.
  // The signing key is never asked this way: it is pinned only over a link proving the E2E key.
  post( user_id, Message( Message::Type::UserIdentityRequest, UserIdentityRequestPayload( held_version ).toByteArray() ), SmartOutbox::Kind::Fresh );
}

UserIdentityPayload Core::localIdentityPayload() const
{
  const User& local_user = m_userManager.localUser();
  const QByteArray e2e_public_key = mp_e2eIdentity ? mp_e2eIdentity->publicKey() : QByteArray();
  UserIdentityPayload payload( local_user.profile(), e2e_public_key );

  if( mp_signingIdentity && !m_localBindingSignature.isEmpty() )
    payload.setSigningKey( mp_signingIdentity->publicKey(), m_localBindingSignature );
  const IdentityCardPayload& card = localIdentityCard();
  if( card.isWellFormed() )
    payload.setIdentityCard( card.toByteArray() ); // format 4: what an admin's snapshots then carry
  return payload;
}

const IdentityCardPayload& Core::localIdentityCard() const
{
  const User& local_user = m_userManager.localUser();
  const UserProfile& profile = local_user.profile();
  if( !mp_signingIdentity || !mp_e2eIdentity )
  {
    m_localIdentityCard = IdentityCardPayload(); // no identity to sign with: no card, never a stale one
    return m_localIdentityCard;
  }

  const bool is_current = m_localIdentityCard.isWellFormed() && m_localIdentityCard.uuid() == local_user.privateUuid()
                          && m_localIdentityCard.e2ePublicKey() == mp_e2eIdentity->publicKey()
                          && m_localIdentityCard.signingPublicKey() == mp_signingIdentity->publicKey()
                          && m_localIdentityCard.displayName() == profile.displayName() && m_localIdentityCard.colorHex() == profile.color()
                          && m_localIdentityCard.profileVersion() == profile.lastModified();
  if( is_current )
    return m_localIdentityCard;

  IdentityCardPayload card;
  card.setUuid( local_user.privateUuid() );
  card.setDisplayName( profile.displayName() );
  card.setColorHex( profile.color() );
  card.setE2EPublicKey( mp_e2eIdentity->publicKey() );
  card.setProfileVersion( profile.lastModified() );
  if( !card.sign( *mp_signingIdentity ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "could not sign its identity card -- it is not carried";
    m_localIdentityCard = IdentityCardPayload();
    return m_localIdentityCard;
  }

  m_localIdentityCard = card;
  return m_localIdentityCard;
}

void Core::applyIdentityCard( const QByteArray& card_bytes, VNumber introducer_id, Core::TrustSource source )
{
  const User introducer = m_userManager.findUser( introducer_id );
  if( !introducer.isValid() )
    return;

  bool ok = false;
  const IdentityCardPayload card = IdentityCardPayload::fromByteArray( card_bytes, &ok );
  // Its keys one identity's, before a row is minted for its uuid (the judge says the same, for every caller); under the one cap.
  if( card_bytes.size() > IdentityCardsPayload::maxCardBytes() || !ok || !card.isWellFormed() || !card.verifySelf()
      || !Ed25519Utils::isIdentityPair( card.e2ePublicKey(), card.signingPublicKey() ) )
  {
    m_networkStats.noteIdentityCardRejected();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping an identity card from" << qPrintable( userLogLabel( introducer ) )
                       << "-- malformed, not signed by its own key, or its two keys not one identity's";
    return;
  }

  // Ours needs no introduction, and the introducer's keys are the ones
  // its snapshot was just verified under.
  if( card.uuid() == m_userManager.localUser().privateUuid() || card.uuid() == introducer.privateUuid() )
    return;

  const VNumber user_id = resolveOrMintUserId( card.uuid() );
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  SmartIdentityJudge::CardFacts facts;
  facts.pinnedE2EKey = user.e2ePublicKey();
  facts.pinnedSigningKey = user.signingPublicKey();
  facts.pinnedIsVerified = user.trustLevel() == User::Verified;
  facts.pinnedOnGossipAlone = isPinOnGossipAlone( user );
  facts.cardE2EKey = card.e2ePublicKey();
  facts.cardSigningKey = card.signingPublicKey();
  facts.cardKeysArePair = Ed25519Utils::isIdentityPair( card.e2ePublicKey(), card.signingPublicKey() );
  SmartIdentityJudge::CardVerdict verdict = SmartIdentityJudge::judgeCard( facts );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // A card never gives a 5.x user a key (applyE2EIdentityUpdate() says why): only a handshake does, for the person to confirm.
  if( user.e2ePublicKey().isEmpty() && isLegacyPeer( user_id ) )
  {
    m_networkStats.noteIdentityCardDiscarded();
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "is known as a 5.x user -- a card for it from"
                       << qPrintable( userLogLabel( m_userManager.findUser( introducer_id ) ) ) << "is discarded";
    return;
  }
#endif

  // At gossip level (the fallback: the members counted by their sender, no
  // signature we could check vouches for the keys): the card reports an E2E key
  // and a name, as gossip would, and introduces nobody.
  if( source == Core::TrustSource::NetworkGossip )
  {
    if( verdict == SmartIdentityJudge::CardVerdict::Discarded )
    {
      m_networkStats.noteIdentityCardDiscarded();
      return;
    }
    if( verdict == SmartIdentityJudge::CardVerdict::Introduce || verdict == SmartIdentityJudge::CardVerdict::ReportsKey )
      applyE2EIdentityUpdate( user_id, card.e2ePublicKey(), Core::TrustSource::NetworkGossip );
    user = m_userManager.findUser( user_id );
    UserProfile gossip_profile = user.profile();
    if( user.e2ePublicKey() != card.e2ePublicKey() || !card.profileVersion().isValid()
        || ( gossip_profile.lastModified().isValid() && card.profileVersion() <= gossip_profile.lastModified() ) )
      return; // another key stands, or nothing newer to say about her
    gossip_profile.setDisplayName( TextRules::nameOrFallback( card.displayName(), user.privateUuid() ) );
    gossip_profile.setColor( card.colorHex() );
    gossip_profile.setLastModified( card.profileVersion() );
    user.setProfile( gossip_profile );
    m_userManager.setUser( user );
    emit userUpdated( user_id );
    return;
  }

  if( verdict == SmartIdentityJudge::CardVerdict::Discarded )
  {
    m_networkStats.noteIdentityCardDiscarded();
    qCWarning( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "was introduced by" << qPrintable( userLogLabel( introducer ) )
                         << "with other keys than the pinned ones -- card discarded; pinned" << user.e2ePublicKey().toHex().left( 16 ).constData()
                         << "card" << card.e2ePublicKey().toHex().left( 16 ).constData();
    return;
  }

  if( verdict == SmartIdentityJudge::CardVerdict::ReportsKey )
  {
    // Over a pin gossip alone gave, a key report of source Introduced:
    // the flow of a key report decides -- replaced with auto-accept on,
    // pending with it off, never over a pin a live link proves. Only a
    // replacement goes on to complete the pin with the card.
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "was introduced by" << qPrintable( userLogLabel( introducer ) )
                       << "with another E2E key -- a key report";
    applyE2EIdentityUpdate( user_id, card.e2ePublicKey(), Core::TrustSource::Introduced );
    user = m_userManager.findUser( user_id );
    if( user.e2ePublicKey() != card.e2ePublicKey() )
      return; // pending, or a live link speaks for the pin
    verdict = SmartIdentityJudge::CardVerdict::Introduce; // re-pinned: nothing else of the old key's is left
  }

  // Name and color only from a newer card: the UserIdentity rule, and the
  // one that lets a placeholder take its name once and keep it.
  bool changed = false;
  UserProfile profile = user.profile();
  if( card.profileVersion().isValid() && ( !profile.lastModified().isValid() || card.profileVersion() > profile.lastModified() ) )
  {
    profile.setDisplayName( TextRules::nameOrFallback( card.displayName(), user.privateUuid() ) );
    profile.setColor( card.colorHex() );
    profile.setLastModified( card.profileVersion() );
    user.setProfile( profile );
    changed = true;
  }

  if( verdict != SmartIdentityJudge::CardVerdict::Consistent )
  {
    user.setSigningPublicKey( card.signingPublicKey() );
    m_networkStats.noteSigningKeyPinned();
    changed = true;
  }

  // Held to be forwarded in our own snapshots, exactly as its owner signed
  // it -- only when its keys are the pins and it is not older
  // than the profile we hold: an old card never replaces a newer one.
  const bool card_is_current = !user.profile().lastModified().isValid() || ( card.profileVersion().isValid() && card.profileVersion() >= user.profile().lastModified() );
  if( user.signingPublicKey() == card.signingPublicKey() && card_is_current && user.identityCard() != card_bytes )
  {
    user.setIdentityCard( card_bytes );
    changed = true;
  }

  if( !changed )
    return;

  // A first pin, or the re-pin the key report above just made, so none of
  // pinE2EIdentity()'s replacement cases is left to apply: written here,
  // the row once. **Deliberately not re-gossiped** (unlike the identity
  // exchange's first key, gossipUpdatedPeerToOthers()): gossip describes
  // peers this node reaches directly, and an introduced member is not one.
  if( verdict == SmartIdentityJudge::CardVerdict::Introduce )
  {
    user.setE2ePublicKey( card.e2ePublicKey() );
    user.setTrustLevel( User::Unverified );
    user.setE2eKeyChangePending( false );
    m_pendingE2eKeys.remove( user_id );
    user.setIntroducedBy( introducer.privateUuid() );
    m_networkStats.noteIdentityCardIntroduced();
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "introduced by" << qPrintable( userLogLabel( introducer ) )
                       << "-- keys pinned" << card.e2ePublicKey().toHex().left( 16 ).constData();
  }
  else if( verdict == SmartIdentityJudge::CardVerdict::AddsSigningKey )
  {
    // Never met directly (no identity resolution ever stamped her last
    // connection): gossip made that pin. The admin's card vouching for the
    // same key moves it up to Introduced. One we met -- under an older
    // build, or her signing key never came -- was proven by our own
    // handshake, which ranks higher.
    if( !user.lastConnection().isValid() )
      user.setIntroducedBy( introducer.privateUuid() );
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "signing key pinned from its card, introduced by"
                       << qPrintable( userLogLabel( introducer ) );
  }

  m_userManager.setUser( user );
  emit userUpdated( user_id );
  if( verdict != SmartIdentityJudge::CardVerdict::Consistent )
    refreshHeardInBroadcast( user ); // its Announces may have been heard before the keys were pinned
  if( verdict == SmartIdentityJudge::CardVerdict::Introduce )
    releaseHeldRelayEnvelopes( user_id ); // its key is here now: what it sealed to us before can be opened
}

void Core::onUserIdentityMessageReceived( VNumber user_id, const Message& message )
{
  bool ok = false;
  const UserIdentityPayload identity_data = UserIdentityPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( user_id, message.type() );
    return;
  }

  User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;
  m_identityRequestedThroughRelay.remove( user_id ); // answered: whatever it says, the next newer stamp may ask again

  if( refusesIdentityPayload( user_id, "UserIdentity" ) )
  {
    if( !m_deliveringRelayedMessage )
      releaseJoinEventAwaitingIdentity( user_id ); // the exchange has ended, with nothing pinned
    return;
  }

  // Partial update -- only displayName/color/lastModified, every extended
  // field (firstName, email, phone, location, birthDate, info) stays
  // exactly as last fetched via requestUserProfileDetails(), see this
  // method's own doc comment.
  UserProfile profile = user.profile();
  // A peer is free to announce an empty name (UserIdentityPayload cleans
  // peer data but never refuses it, and cleaning can empty it). Keeping
  // the name we already have is strictly better than blanking the row;
  // with nothing to keep either, the uuid-derived stand-in is.
  const QString announced_name = identity_data.displayName().isEmpty() ? profile.displayName() : identity_data.displayName();
  const QString display_name = TextRules::nameOrFallback( announced_name, user.privateUuid() );

  // An answer to a request that only wanted the signing key repeats what
  // we already hold: no write, no userUpdated (one per peer per connect).
  if( display_name != profile.displayName() || identity_data.colorHex() != profile.color() || identity_data.lastModified() != profile.lastModified() )
  {
    profile.setDisplayName( display_name );
    profile.setColor( identity_data.colorHex() );
    profile.setLastModified( identity_data.lastModified() );
    user.setProfile( profile );
    m_userManager.setUser( user );

    qCDebug( lcCore ) << qPrintable( objectName() ) << "received an updated identity from" << qPrintable( LogText::quoted( user.profile().displayName() ) )
                       << "(id" << user_id << ")";
    emit userUpdated( user_id );
    nudgeIfPeerIsNewer( user ); // its name is known now: UserPreferences, which carries the version, arrives first
  }

  applySigningKey( user_id, identity_data );
  keepOwnIdentityCard( user_id, identity_data.identityCard() );
  considerLinkSuggestion( user_id ); // once its card is proven: a new identity bearing an offline Contact's name

  // Independent of the profile fields above -- see this method's own doc
  // comment and applyE2EIdentityUpdate()'s for the full governing rule.
  // onMessageReceived() itself is transport-agnostic (both
  // NetworkManager::newMessage and BluetoothManager::newMessage feed the
  // same slot -- see Core.h's own doc comment), so the only way to tell
  // which link this particular message actually arrived over is the same
  // reachability-set check sendToReachablePeer() already uses for the
  // outbound direction: known Bluetooth-reachable and not also
  // network-reachable means this is physical-proximity-verified, on the
  // principle that a successful exchange over a real BluetoothConnection
  // *is* the out-of-band proximity event.
  if( !identity_data.e2ePublicKey().isEmpty() )
  {
    const bool bluetooth_only = m_bluetoothReachableUsers.contains( user_id ) && !m_networkReachableUsers.contains( user_id );
    // **Its own word only when the pin sealed it**: a relayed envelope is
    // opened only under the key held for its origin's uuid, and one in
    // clear from a pinned origin is refused before it gets here -- so a
    // sealed relayed identity is the pin's holder speaking. Anything else
    // that reaches this line (a link proving no key, a plain envelope from
    // an origin with no pin) is nobody's proof: gossip's trust.
    const bool sealed_by_pin = m_deliveringRelayedMessage && !m_deliveringPlaintextRelay;
    const Core::TrustSource source = bluetooth_only ? Core::TrustSource::Bluetooth
                                     : sealed_by_pin ? Core::TrustSource::OwnIdentity : Core::TrustSource::NetworkGossip;
    const bool key_was_previously_unknown = user.e2ePublicKey().isEmpty();
    applyE2EIdentityUpdate( user_id, identity_data.e2ePublicKey(), source );

    // See gossipUpdatedPeerToOthers()'s own doc comment: this is the
    // moment user_id's real key first becomes known here, which is also
    // the moment any earlier connect-time gossip about user_id (necessarily
    // sent with an empty key) needs correcting for whoever else only
    // knows user_id through gossip, not a direct connection.
    if( key_was_previously_unknown )
      gossipUpdatedPeerToOthers( user_id );
  }

  // Last, so the entry it sends carries everything this message brought:
  // the key pinned above, or none, ends the exchange all the same.
  if( !m_deliveringRelayedMessage )
    releaseJoinEventAwaitingIdentity( user_id );
}

void Core::applyE2EIdentityUpdate( VNumber user_id, const QByteArray& new_key, Core::TrustSource source )
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;
  if( !X25519Utils::isPublicKeySized( new_key ) )
  {
    // Whoever reported it -- gossip, a card, an identity -- it can be no key: never pinned, never compared.
    if( !new_key.isEmpty() )
      qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a reported E2E key of" << new_key.size() << "bytes for user id" << user_id;
    return;
  }

  // A peer whose live link proved its key speaks for that key through the
  // handshake alone (judgeProvenKey()): a report about it -- its own
  // payload, which either link may have carried, or a third peer's
  // gossip -- is never applied on top.
  if( hasKeyedLiveLink( user_id ) )
  {
    if( new_key != user.e2ePublicKey() )
      qCDebug( lcCore ) << qPrintable( objectName() ) << "not applying a reported E2E key for user id" << user_id
                         << "-- a live link's handshake speaks for its key";
    return;
  }

  if( user.e2ePublicKey().isEmpty() )
  {
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    // **A report never gives a 5.x user a key**: anyone can report one for
    // a uuid derived from an account and a domain, and it would take the
    // colleague's place. Only a handshake does, for the person to confirm.
    if( isLegacyPeer( user_id ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) )
                         << "is known as a 5.x user -- a reported E2E key is not pinned";
      return;
    }
#endif
    // TOFU: nothing to compare against, no acknowledgment needed.
    // Unverified over any transport: a radio near proves no one.
    pinE2EIdentity( user_id, new_key, User::Unverified );
    return;
  }

  if( new_key == user.e2ePublicKey() )
    return; // nothing changed -- a Bluetooth report of the same key promotes nothing

  // **Gossip never replaces a pin**: a gossip entry, or a card a third
  // peer hands over, is anyone's word, and one frame names up to thousands
  // of people -- every contact not linked here would change key, fall
  // silent and wait for a Confirm that hands their queue to the reporter.
  // A changed key comes from its holder: a handshake (judgeProvenKey()),
  // its own identity sealed under this pin (OwnIdentity), an admin's
  // card (Introduced) over a pin gossip alone gave. Silent: a report
  // says nothing about anyone presenting anything, so no bar.
  if( source == Core::TrustSource::NetworkGossip )
  {
    m_networkStats.notePinKeptAgainstGossip();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "not applying a gossiped E2E key for user id" << user_id
                       << "-- gossip gives a first key, never another one" << new_key.toHex().left( 16 ).constData();
    return;
  }

  // **An introduction never replaces a pin resting on more than gossip**:
  // a handshake's, an admin's, the person's own -- or an admin's card
  // could hand a member's messages to a key the admin made.
  if( source == Core::TrustSource::Introduced && !isPinOnGossipAlone( user ) )
  {
    m_networkStats.noteIdentityCardDiscarded();
    qCWarning( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) )
                        << "-- an introduced E2E key is not applied over a pin resting on more than gossip" << new_key.toHex().left( 16 ).constData();
    return;
  }

  // A real disagreement. A Verified pin is one two people checked
  // together -- nothing in this build gives it, the rule waits for that
  // check -- and only another such check may change it.
  const bool pin_is_verified = user.trustLevel() == User::Verified;
  const bool incoming_is_bluetooth = source == Core::TrustSource::Bluetooth;

  if( pin_is_verified && !incoming_is_bluetooth )
  {
    // The one case with no acknowledgment path at all: "since prompting
    // still lets an attacker win on a distracted tap."
    qCWarning( lcCore ) << qPrintable( objectName() ) << "rejecting a network-sourced E2E identity report for user id" << user_id
                        << "-- disagrees with an already-Verified key";
    emit e2eIdentityUpdateRejected( user_id, source );
    return;
  }

  // Automatic acceptance only ever replaces an anchor nobody verified,
  // and never on a radio's word: another key over Bluetooth waits for the
  // person, whatever the setting says (a recorded presence replayed near
  // this device would otherwise take the pin unasked).
  if( !pin_is_verified && !incoming_is_bluetooth && autoAcceptsE2EKeyChanges() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "E2E identity changed for user id" << user_id << "-- accepted automatically";
    pinE2EIdentity( user_id, new_key, User::Unverified );
    return;
  }

  markE2EKeyChangePending( user_id, new_key, source );
}

void Core::markE2EKeyChangePending( VNumber user_id, const QByteArray& new_key, Core::TrustSource source )
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  qCWarning( lcCore ) << qPrintable( objectName() ) << "E2E identity mismatch for user id" << user_id
                      << "-- awaiting explicit acknowledgment before pinning";

  // Remembered (and persisted with the User) so the next connection asks
  // this peer for its identity again whatever its profile timestamp says --
  // see User::isE2eKeyChangePending() and onPeerConnected().
  if( !user.isE2eKeyChangePending() )
  {
    User pending_user = user;
    pending_user.setE2eKeyChangePending( true );
    m_userManager.setUser( pending_user );
    emit userUpdated( user_id );
  }

  m_pendingE2eKeys.insert( user_id, { new_key, source } ); // a fact, for an interface that was not listening yet
  emit e2eIdentityMismatchDetected( user_id, new_key, source );
}

QByteArray Core::pendingE2eKey( VNumber user_id ) const
{
  // Only while the user still waits: a pin, an introduction or the old key proved again clears the flag and erases the
  // entry; the flag read back from a stored record (a load) holds no key of this run, so nothing is shown for it.
  if( !m_userManager.findUser( user_id ).isE2eKeyChangePending() )
    return QByteArray();
  return m_pendingE2eKeys.value( user_id ).first;
}

Core::TrustSource Core::pendingE2eKeySource( VNumber user_id ) const
{
  return m_pendingE2eKeys.value( user_id ).second;
}

void Core::judgeProvenKey( VNumber user_id, const QByteArray& proven_key, bool over_bluetooth )
{
  if( proven_key.isEmpty() )
    return; // nothing proven by any link; a fixture that passes no key judges nothing

  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  SmartIdentityJudge::Facts facts;
  facts.pinnedKey = user.e2ePublicKey();
  facts.pinnedIsVerified = user.trustLevel() == User::Verified;
  facts.provenKey = proven_key;
  facts.overBluetooth = over_bluetooth;
  facts.pinnedKeyProvenByLiveLink = isIdentityProven( user_id );
  facts.autoAcceptKeyChanges = autoAcceptsE2EKeyChanges();
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  facts.knownAsLegacyUser = isLegacyPeer( user_id ) && !user.nativeProofAt().isValid();
#endif
  const SmartIdentityJudge::Verdict verdict = SmartIdentityJudge::judge( facts );

  const Core::TrustSource source = over_bluetooth ? Core::TrustSource::Bluetooth : Core::TrustSource::Handshake;
  const User::TrustLevel trust_level = User::Unverified; // a radio near proves no one: Verified is a check two people make

  if( SmartIdentityJudge::isDifferentKey( verdict ) )
  {
    // Every row, the neutral one included: a log shows what its note does not say.
    m_networkStats.noteLinkKeyMismatch();
    qCWarning( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "proved another key over"
                         << ( over_bluetooth ? "Bluetooth" : "the network" ) << "-- pinned" << user.e2ePublicKey().toHex().left( 16 ).constData()
                         << "proven" << proven_key.toHex().left( 16 ).constData() << "verdict" << qPrintable( SmartIdentityJudge::verdictName( verdict ) )
                         << qPrintable( user.introducedBy().isNull() ? QString()
                                        : QStringLiteral( "-- the pinned key was introduced by %1" ).arg( user.introducedBy().toString( QUuid::WithoutBraces ) ) );
  }
  else
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "link proved key"
                       << proven_key.toHex().left( 16 ).constData() << "verdict" << qPrintable( SmartIdentityJudge::verdictName( verdict ) );
  }

  switch( verdict )
  {
  case SmartIdentityJudge::Verdict::FirstPin:
  case SmartIdentityJudge::Verdict::ChangedAccepted:
    m_networkStats.noteLinkProven();
    pinE2EIdentity( user_id, proven_key, trust_level );
    noteNativeProof( user_id );
    break;
  case SmartIdentityJudge::Verdict::FirstPinToConfirm:
    // Pinned, held until the person confirms, and no native proof: the 5.x
    // link stays, so the real 5.x client is never locked out by a guess.
    qCWarning( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "known as a 5.x user, proved a first key over"
                         << ( over_bluetooth ? "Bluetooth" : "the network" ) << proven_key.toHex().left( 16 ).constData()
                         << "-- pinned unconfirmed: the person confirms it is them";
    pinE2EIdentity( user_id, proven_key, trust_level, true );
    break;
  case SmartIdentityJudge::Verdict::Proven:
    m_networkStats.noteLinkProven();
    if( !user.isE2eKeyChangeUnconfirmed() ) // a key still to confirm proves no one yet: Confirm gives the proof
      noteNativeProof( user_id );
    if( user.isE2eKeyChangePending() || !user.introducedBy().isNull() )
    {
      // The pinned key's holder is back: a change another key left
      // pending -- an impostor while this one was online, or a reinstall
      // never confirmed -- is reported again by that key's own next
      // handshake, so nothing is lost by not asking for it at every
      // connect. And a key an admin introduced is now proven by
      // its holder: the source moves up.
      User settled = user;
      settled.setE2eKeyChangePending( false );
      m_pendingE2eKeys.remove( user_id );
      settled.setIntroducedBy( QUuid() );
      m_userManager.setUser( settled );
      qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "proved its pinned key"
                         << ( user.introducedBy().isNull() ? "again -- no key change pending any more" : "-- no longer only introduced" );
      emit userUpdated( user_id );
    }
    break;
  case SmartIdentityJudge::Verdict::Rejected:
    emit e2eIdentityUpdateRejected( user_id, source );
    break;
  case SmartIdentityJudge::Verdict::Mismatch:
    markE2EKeyChangePending( user_id, proven_key, source );
    break;
  }
}

bool Core::hasKeyedLiveLink( VNumber user_id ) const
{
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  return std::ranges::any_of( links, []( const PeerLink& link ) { return !link.staticKey.isEmpty(); } );
}

bool Core::isIdentityProven( VNumber user_id ) const
{
  const QByteArray pinned_key = m_userManager.findUser( user_id ).e2ePublicKey();
  if( pinned_key.isEmpty() )
    return false;

  const QList<PeerLink> links = m_peerLinks.links( user_id );
  return std::ranges::any_of( links, [ &pinned_key ]( const PeerLink& link ) { return link.staticKey == pinned_key; } );
}

bool Core::refusesIdentityPayload( VNumber user_id, const char* payload_name ) const
{
  if( !isIdentityContested( user_id ) )
    return false;

  qCWarning( lcCore ) << qPrintable( objectName() ) << "ignoring a" << payload_name << "from user id" << user_id
                       << "-- a link proving another key is live, and either it sent it or the pin is verified in person";
  return true;
}

bool Core::isIdentityContested( VNumber user_id ) const
{
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  if( !std::ranges::any_of( links, []( const PeerLink& link ) { return link.isDisputed; } ) )
    return false;

  // **Deliberately contested even when the disputed link is the only one**
  // for a pin verified in person: that pin changes only in person, and a
  // key the user refused must not rewrite a verified contact's name and
  // face. The link itself still carries the chat (PeerLinkTable ranks it
  // below undisputed links, never out). An Unverified pin's lone disputed
  // link (the reinstall in manual mode) keeps applying payloads.
  return isIdentityProven( user_id ) || m_userManager.findUser( user_id ).trustLevel() == User::Verified;
}

void Core::refreshLinkDisputes( VNumber user_id )
{
  const QByteArray pinned_key = m_userManager.findUser( user_id ).e2ePublicKey();
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  for( const PeerLink& link : links )
  {
    if( m_peerLinks.setLinkDisputed( user_id, link.linkId, link.provesOtherKeyThan( pinned_key ), preferIPv6() ) )
      qCDebug( lcCore ) << qPrintable( objectName() ) << "primary link to user id" << user_id << "is now" << m_peerLinks.primaryLinkId( user_id )
                         << "-- the previous one proves a key other than the pinned one";
  }
}

void Core::pinE2EIdentity( VNumber user_id, const QByteArray& new_key, User::TrustLevel trust_level, bool to_confirm )
{
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || !X25519Utils::isPublicKeySized( new_key ) )
    return;
  const bool was_first_key_to_confirm = isFirstKeyToConfirm( user_id );

  const bool key_replaced = !user.e2ePublicKey().isEmpty() && user.e2ePublicKey() != new_key;
  // A replaced key, or a first one the person must confirm: either may be someone who guessed the uuid.
  const bool needs_confirmation = key_replaced || to_confirm;

  // Key-change suspension: a Contact's new key does not inherit its
  // permissions unless the peer is right here on a private network, or the key
  // was verified in person. Accepting a key (automatically or by hand) is not
  // confirming who holds it.
  const bool was_suspended = user.isContactSuspendedByKeyChange();
  if( trust_level == User::Verified )
    user.setContactSuspendedByKeyChange( false );
  else if( needs_confirmation && user.relationship() == User::Contact && !isDirectlyOnPrivateNetwork( user_id ) )
    user.setContactSuspendedByKeyChange( true );

  user.setE2ePublicKey( new_key );
  if( key_replaced )
  {
    user.setSigningPublicKey( QByteArray() ); // its binding was over the old key: the next identity exchange brings the new one
    user.setIdentityCard( QByteArray() );     // so was its card
  }
  user.setTrustLevel( trust_level );
  user.setE2eKeyChangePending( false );
  m_pendingE2eKeys.remove( user_id );
  // Held until the person confirms: whoever holds the new key may have guessed the uuid. In person is confirmed.
  const bool was_unconfirmed = user.isE2eKeyChangeUnconfirmed();
  if( trust_level == User::Verified )
    user.setE2eKeyChangeUnconfirmed( false );
  else if( needs_confirmation )
    user.setE2eKeyChangeUnconfirmed( true );
  user.setIntroducedBy( QUuid() ); // every pin here speaks for the key itself: no longer "introduced by" (applyIdentityCard() pins its own)
  // A first key to confirm keeps when it came; its place comes with its
  // first direct link (onPeerLinkUp()). Every pin starts that over.
  user.clearKeyToConfirm();
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  const bool is_first_key_to_confirm = user.isE2eKeyChangeUnconfirmed() && !user.nativeProofAt().isValid() && isLegacyPeer( user_id );
  if( is_first_key_to_confirm )
    user.setKeyToConfirmSince( m_clockGuard.now() );
#else
  const bool is_first_key_to_confirm = false;
#endif
  m_userManager.setUser( user );
  if( was_first_key_to_confirm || is_first_key_to_confirm )
    emit firstKeysToConfirmChanged();
  refreshLinkDisputes( user_id ); // the dispute follows the pin
  if( key_replaced )
    forgetNearby( user ); // the old key's presences are someone else's now

  qCDebug( lcCore ) << qPrintable( objectName() ) << "pinned E2E identity for user id" << user_id
                     << "trustLevel" << static_cast<int>( trust_level );
  if( !was_suspended && user.isContactSuspendedByKeyChange() )
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) )
                       << "Contact permissions suspended -- its key changed away from a private network";
  else if( was_suspended && !user.isContactSuspendedByKeyChange() )
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) )
                       << "Contact permissions restored -- its key was verified in person";

  if( !was_unconfirmed && user.isE2eKeyChangeUnconfirmed() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) )
                       << "E2E key replaced -- what the user writes to it waits until the change is confirmed";
    pauseFileTransfersOf( user_id, false ); // a stream under way goes on only once the person confirms, and is asked for again
    (void)mp_pluginHost->endLiveSessionsWith( user.privateUuid() ); // no voice, screen or live play toward the new key
  }

  emit userUpdated( user_id );
  if( was_unconfirmed && !user.isE2eKeyChangeUnconfirmed() )
    releaseKeyChangeHold( user );
  releaseHeldRelayEnvelopes( user_id ); // what it sealed to us before its key was here can be opened now
  if( trust_level == User::Verified )
    noteNativeProof( user_id ); // verified in person

  if( key_replaced )
  {
    emit e2eIdentityKeyChanged( user_id );
    // The signing key went with the old E2E key: a live link proving the
    // new one is asked for it now, not at the next connect. Without one the
    // next handshake's requests ask anyway (handleTransportUp()).
    if( isIdentityProven( user_id ) )
      postIdentityRequest( user );
  }
}

void Core::noteNativeProof( VNumber user_id )
{
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.nativeProofAt().isValid() )
    return;

  user.setNativeProofAt( m_clockGuard.now() );
  m_userManager.setUser( user );
  qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "proved itself natively for the first time";
  emit userUpdated( user_id );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  closeLegacyLinkOf( user_id );
#endif
}

bool Core::notificationsEnabled() const noexcept
{
  return m_notificationsEnabled;
}

void Core::setNotificationsEnabled( bool enabled )
{
  if( m_notificationsEnabled == enabled )
    return;

  m_notificationsEnabled = enabled;
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_notificationsEnabledSettingsKey ), enabled );

  emit notificationsEnabledChanged( enabled );
}

bool Core::notificationSoundEnabled() const noexcept
{
  return m_notificationSoundEnabled;
}

void Core::setNotificationSoundEnabled( bool enabled )
{
  if( m_notificationSoundEnabled == enabled )
    return;

  m_notificationSoundEnabled = enabled;
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_notificationSoundSettingsKey ), enabled );

  emit notificationSoundEnabledChanged( enabled );
}

bool Core::windowAlertEnabled() const noexcept
{
  return m_windowAlertEnabled;
}

void Core::setWindowAlertEnabled( bool enabled )
{
  if( m_windowAlertEnabled == enabled )
    return;

  m_windowAlertEnabled = enabled;
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_windowAlertSettingsKey ), enabled );

  emit windowAlertEnabledChanged( enabled );
}

bool Core::dropsGroupInvitationsFromNonContacts() const noexcept
{
  return m_dropGroupInvitationsFromNonContacts;
}

void Core::setDropGroupInvitationsFromNonContacts( bool enabled )
{
  m_dropGroupInvitationsFromNonContacts = enabled;

  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_dropGroupInvitationsFromNonContactsSettingsKey ), enabled );
}

bool Core::acceptsGroupInvitationsFromContacts() const noexcept
{
  return m_acceptGroupInvitationsFromContacts;
}

void Core::setAcceptGroupInvitationsFromContacts( bool enabled )
{
  m_acceptGroupInvitationsFromContacts = enabled;

  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_acceptGroupInvitationsFromContactsSettingsKey ), enabled );
}

bool Core::autoAcceptsE2EKeyChanges() const noexcept
{
  return !m_keyChangesWaitByPolicy && m_autoAcceptE2EKeyChanges;
}

bool Core::setAutoAcceptE2EKeyChanges( bool enabled )
{
  if( m_keyChangesWaitByPolicy )
  {
    qCInfo( lcCore ) << qPrintable( objectName() ) << "automatic acceptance of changed keys left off: the administrator's beebeep.rc sets [Security] AutoAcceptKeyChanges";
    return false;
  }
  m_autoAcceptE2EKeyChanges = enabled;

  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_autoAcceptE2EKeyChangesSettingsKey ), enabled );
  return true;
}

void Core::setKeyChangesWaitByPolicy( bool wait )
{
  m_keyChangesWaitByPolicy = wait;
  if( wait )
    qCInfo( lcCore ) << qPrintable( objectName() ) << "every changed key waits for the person: the administrator's beebeep.rc sets [Security] AutoAcceptKeyChanges=false";
}

bool Core::deletesSecurely() const noexcept
{
  return m_secureDeletePolicy.value_or( m_deletesSecurely );
}

bool Core::setDeletesSecurely( bool on )
{
  if( isSecureDeleteLocked() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refuses to change whether data is deleted securely: the administrator sets it";
    return false;
  }
  if( m_deletesSecurely == on )
    return true;
  m_deletesSecurely = on;
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_alwaysDeleteSecurelySettingsKey ), on );
  qCDebug( lcCore ) << qPrintable( objectName() ) << ( on ? "deletes data securely from now on" : "no longer deletes data securely" );
  emit secureDeleteChanged( on );
  return true;
}

void Core::setSecureDeletePolicy( std::optional<bool> policy )
{
  const bool before = deletesSecurely();
  m_secureDeletePolicy = policy;
  if( deletesSecurely() != before )
    emit secureDeleteChanged( deletesSecurely() );
}

int Core::autoAcceptMaxSizeMiB() const noexcept
{
  return m_autoAcceptMaxSizeMiB;
}

void Core::setAutoAcceptMaxSizeMiB( int size_mib )
{
  m_autoAcceptMaxSizeMiB = std::clamp( size_mib, 0, c_maxAutoAcceptMaxSizeMiB );

  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_autoAcceptMaxSizeMiBSettingsKey ), m_autoAcceptMaxSizeMiB );
}

int Core::defaultAutoAcceptMaxSizeMiB() noexcept
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return c_mobileAutoAcceptMaxSizeMiB;
#else
  return c_desktopAutoAcceptMaxSizeMiB;
#endif
}

void Core::acknowledgeE2EIdentityMismatch( VNumber user_id, const QByteArray& new_key, Core::TrustSource source )
{
  (void)source; // whatever carried it: a person accepting a key does not verify who holds it
  pinE2EIdentity( user_id, new_key, User::Unverified );
  (void)confirmE2EKeyChange( user_id ); // the person accepted this very key: nothing left to confirm
}

bool Core::confirmE2EKeyChange( VNumber user_id )
{
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || !user.isE2eKeyChangeUnconfirmed() )
    return false;

  const bool was_first_key_to_confirm = isFirstKeyToConfirm( user_id );
  user.setE2eKeyChangeUnconfirmed( false );
  user.clearKeyToConfirm();
  m_userManager.setUser( user );
  if( was_first_key_to_confirm )
    emit firstKeysToConfirmChanged();
  qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "new E2E key confirmed -- what waited for it leaves";
  emit userUpdated( user_id );
  releaseKeyChangeHold( user );
  // Its signing key was refused while unconfirmed: asked now, over a link proving the key.
  if( user.signingPublicKey().isEmpty() && isIdentityProven( user_id ) )
    postIdentityRequest( user );
  // A first key confirmed while a link proves it: the identity proved itself natively now.
  if( !user.nativeProofAt().isValid() && isIdentityProven( user_id ) )
    noteNativeProof( user_id );
  return true;
}

bool Core::isAlwaysAdmitted( const User& user, const QByteArray& proven_key ) const
{
  if( proven_key.isEmpty() )
    return true; // a fixture proves no key: nothing to judge
  if( !user.isValid() || user.e2ePublicKey().isEmpty() || user.e2ePublicKey() != proven_key )
    return false;
  return effectiveRelationship( user.id() ) == User::Contact || user.trustLevel() == User::Verified;
}

bool Core::isNewIdentity( const User& user ) const
{
  if( !user.isValid() )
    return true;
  if( effectiveRelationship( user.id() ) == User::Contact || user.nativeProofAt().isValid() )
    return false;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( isLegacyPeer( user.id() ) )
    return false; // met over the old protocol: a colleague upgrading, not a stranger
#endif
  return true;
}

bool Core::isPinOnGossipAlone( const User& user ) const
{
  if( user.e2ePublicKey().isEmpty() || user.trustLevel() == User::Verified || !user.introducedBy().isNull() || user.nativeProofAt().isValid() )
    return false;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( isLegacyPeer( user.id() ) )
    return false; // no report gives a 5.x row a key: this one came from a handshake the person was asked about
#endif
  return true;
}

bool Core::isFirstKeyToConfirm( VNumber user_id ) const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  const User user = m_userManager.findUser( user_id );
  return user.isValid() && user.isE2eKeyChangeUnconfirmed() && !user.nativeProofAt().isValid() && isLegacyPeer( user_id );
#else
  Q_UNUSED( user_id )
  return false;
#endif
}

QList<FirstKeyToConfirm> Core::firstKeysToConfirm() const
{
  QList<FirstKeyToConfirm> pending;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( !isFirstKeyToConfirm( user.id() ) )
      continue;
    FirstKeyToConfirm entry;
    entry.userId = user.id();
    entry.since = user.keyToConfirmSince();
    entry.fromHost = user.keyToConfirmFrom();
    entry.overBluetooth = user.isKeyToConfirmOverBluetooth();
    if( const auto host = m_legacyLinkHosts.constFind( user.id() ); host != m_legacyLinkHosts.constEnd() )
    {
      entry.legacyOnline = true;
      entry.legacyOnlineFrom = host.value();
    }
    pending.append( entry );
  }
  std::ranges::stable_sort( pending, []( const FirstKeyToConfirm& a, const FirstKeyToConfirm& b ) { return a.since < b.since; } ); // the oldest first, as they came
#endif
  return pending;
}

QList<VNumber> Core::confirmAllFirstKeys()
{
  QList<VNumber> left_out;
  for( const FirstKeyToConfirm& entry : firstKeysToConfirm() )
  {
    if( entry.isFlagged() )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "confirm all leaves user id" << entry.userId
                         << "for the person: its BeeBEEP 5.x is online from" << ( entry.legacyOnlineFrom.isEmpty() ? QStringLiteral( "an unknown address" ) : entry.legacyOnlineFrom );
      left_out.append( entry.userId );
      continue;
    }
    (void)confirmE2EKeyChange( entry.userId );
  }
  return left_out;
}

bool Core::refuseE2EKeyChange( VNumber user_id )
{
  if( !isFirstKeyToConfirm( user_id ) )
    return false;

  User user = m_userManager.findUser( user_id );
  const QByteArray refused_key = user.e2ePublicKey();
  user.addRefusedE2eKey( refused_key );
  user.setE2ePublicKey( QByteArray() );
  user.setSigningPublicKey( QByteArray() );
  user.setIdentityCard( QByteArray() );
  user.setE2eKeyChangeUnconfirmed( false );
  user.setContactSuspendedByKeyChange( false ); // the colleague's own standing, as before the key came
  user.clearKeyToConfirm();
  m_userManager.setUser( user );
  emit firstKeysToConfirmChanged();
  m_networkStats.noteLinkKeyMismatch();
  qCWarning( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "the person says key" << refused_key.toHex().left( 16 ).constData()
                       << "is not theirs -- refused from now on, its links closed, the 5.x user again";

  // Closed before anything held leaves: the queued close reaches the network thread first, so nothing goes to the refused key.
  emit closePeerLinksRequested( user_id, LinkByeReason::IdentityNotProven );
  emit userUpdated( user_id );
  addSystemLine( user_id, tr( "You said this was not %1. Messages keep going to %1's BeeBEEP 5.x. If %1 did move to the new BeeBEEP, talk in person." )
                            .arg( TextRules::nameOrFallback( user.profile().displayName(), user.privateUuid() ) ) );
  releaseKeyChangeHold( user );
  return true;
}

bool Core::isRefusedKeyFor( const QUuid& peer_uuid, const QByteArray& peer_static_key )
{
  if( peer_static_key.isEmpty() )
    return false;
  const User user = m_userManager.findUserByUuid( peer_uuid );
  if( !user.isValid() || !user.refusedE2eKeys().contains( peer_static_key ) )
    return false;
  m_networkStats.noteLinkKeyMismatch();
  qCWarning( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "a handshake proves key" << peer_static_key.toHex().left( 16 ).constData()
                       << "the person said is not theirs -- refused";
  return true;
}

bool Core::isHeldForKeyChange( VNumber user_id, const Message& message ) const
{
  return SmartKeyChangeHold::holds( message.type() ) && m_userManager.findUser( user_id ).isE2eKeyChangeUnconfirmed();
}

void Core::releaseKeyChangeHold( const User& user )
{
  // As a fresh send would: now if reachable, directly or through a relay; else at the next tick or link.
  if( m_outbox.countFor( user.id() ) > 0 )
    (void)drainOutboxFor( user.id() );
  wakeMeshOutbox( user, false );
  // The requests it sent meanwhile get their answer now, through the usual road.
  const QList<Message> requests = m_requestsHeldForKeyChange.take( user.id() );
  for( const Message& request : requests )
    onFileTransferRequestMessageReceived( user.id(), request );
  // Presence both ways: ours told now, as at a link-up; its own, kept meanwhile, shown now.
  if( m_networkReachableUsers.contains( user.id() ) || m_bluetoothReachableUsers.contains( user.id() ) )
    tellPresenceAtLinkUp( user.id() );
  applyWaitingPresence( user.id() );
}

void Core::onUserProfileRequestReceived( VNumber user_id, const Message& message )
{
  bool ok = false;
  const UserProfileRequestPayload request = UserProfileRequestPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( user_id, message.type() );
    return;
  }

  if( !canShareProfileWith( user_id ) )
  {
    // Silently: every peer asks at connect time (handleTransportUp()), so
    // a chat reply here would land in every non-contact's chat on every
    // connection, both ways.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing user id" << user_id << "our extended profile -- not a contact";
    return;
  }

  const UserProfile& local_profile = m_userManager.localUser().profile();
  const QDateTime& peer_known_last_modified = request.knownLastModified();

  if( !local_profile.lastModified().isValid()
      || ( peer_known_last_modified.isValid() && local_profile.lastModified() <= peer_known_last_modified ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "already has our current profile; not resending it";
    return;
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "our profile is newer than what user id" << user_id << "has; queuing it";

  const UserProfilePayload profile_data( local_profile );
  post( user_id, Message( Message::Type::UserProfile, profile_data.toByteArray() ), SmartOutbox::Kind::Fresh );
}

void Core::onUserProfileMessageReceived( VNumber user_id, const Message& message )
{
  bool ok = false;
  const UserProfilePayload profile_data = UserProfilePayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( user_id, message.type() );
    return;
  }

  User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  if( refusesIdentityPayload( user_id, "UserProfile" ) )
    return;

  // The extended fields are now those of this version, whatever
  // UserIdentity moves lastModified() to later.
  UserProfile profile = profile_data.profile();
  profile.setDetailsLastModified( profile.lastModified() );
  user.setProfile( profile );
  m_userManager.setUser( user );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "received an updated profile from" << qPrintable( LogText::quoted( user.profile().displayName() ) )
                     << "(id" << user_id << ")";

  emit userUpdated( user_id );
}

void Core::onUserAvatarRequestReceived( VNumber user_id, const Message& message )
{
  bool ok = false;
  const UserAvatarRequestPayload request = UserAvatarRequestPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( user_id, message.type() );
    return;
  }

  // Every peer sees the avatar; only a blocked one is refused, silently.
  if( isUserBlocked( m_userManager.findUser( user_id ).privateUuid() ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing user id" << user_id << "our avatar -- blocked";
    return;
  }

  const UserAvatar& local_avatar = m_userManager.localUser().avatar();
  const QDateTime& peer_known_last_modified = request.knownLastModified();

  if( !local_avatar.lastModified().isValid()
      || ( peer_known_last_modified.isValid() && local_avatar.lastModified() <= peer_known_last_modified ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "already has our current avatar; not resending it";
    return;
  }

  // The same avatar asked again soon after is a repeat: a peer asking in a loop gets it once per identityCardRequestMsecs.
  const qint64 now_msecs = m_monotonicClock.elapsed();
  const auto answered = m_avatarAnsweredAt.constFind( user_id );
  if( answered != m_avatarAnsweredAt.constEnd() && answered->first == local_avatar.lastModified()
      && now_msecs - answered->second < m_gossipConfig.identityCardRequestMsecs )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "asked again for the avatar it was sent" << ( now_msecs - answered->second ) << "ms ago; not resending it";
    return;
  }
  m_avatarAnsweredAt.insert( user_id, { local_avatar.lastModified(), now_msecs } );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "our avatar is newer than what user id" << user_id << "has; queuing it";

  const UserAvatarPayload avatar_data( local_avatar );
  post( user_id, Message( Message::Type::UserAvatar, avatar_data.toByteArray() ), SmartOutbox::Kind::Fresh );
}

void Core::onUserAvatarMessageReceived( VNumber user_id, const Message& message )
{
  bool ok = false;
  const UserAvatarPayload avatar_data = UserAvatarPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( user_id, message.type() );
    return;
  }

  User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  if( refusesIdentityPayload( user_id, "UserAvatar" ) )
    return;

  user.setAvatar( avatar_data.avatar() );
  m_userManager.setUser( user );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "received an updated avatar from" << qPrintable( LogText::quoted( user.profile().displayName() ) )
                     << "(id" << user_id << ")";

  emit userUpdated( user_id );
}

VNumber Core::resolveOrMintUserId( const QUuid& user_uuid )
{
  if( user_uuid.isNull() )
    return ID_INVALID; // names nobody: never a row, never the same row twice
  // findUserByUuid() already checks the local user first and returns
  // ID_LOCAL_USER for it -- see this method's own doc comment.
  const User existing_user = m_userManager.findUserByUuid( user_uuid );
  if( existing_user.isValid() )
    return existing_user.id();

  // Minted from a uuid alone -- a group member named in a GroupPayload we
  // have never actually met. Without a name of its own such a user draws
  // as a blank row and a blank avatar until it first connects, so it gets
  // the uuid-derived stand-in now and its real name on the first
  // UserIdentity message (onUserIdentityMessageReceived()).
  const VNumber user_id = m_vnumberManager.newUserId();
  User minted_user( user_id, user_uuid );
  minted_user.profile().setDisplayName( TextRules::fallbackName( user_uuid ) );
  minted_user.profile().setColor( ColorPalette::forUuid( user_uuid ) ); // two strangers never look alike, each looks the same everywhere
  m_userManager.setUser( minted_user );
  // Saved at once: a message of theirs may be stored before they ever
  // connect, and after a restart it would point at a row that is gone.
  emit userSaveRequested( user_id );

  // **Whoever made the row, a key gossip reported for this uuid is pinned
  // first**, as when the row came with the gossip: what proves the row next
  // -- a card, a handshake -- then meets it in applyE2EIdentityUpdate() and
  // its disagreement path. A self-signed card proves itself, not that it is
  // the uuid's owner's, so going straight to the card's key would silence
  // the one warning that says two reports differ. The routes stay: they go
  // by uuid.
  const QByteArray hint_key = m_relayRoutingTable.takeHintKey( user_uuid );
  if( !hint_key.isEmpty() )
    applyE2EIdentityUpdate( user_id, hint_key, Core::TrustSource::NetworkGossip );
  return user_id;
}

void Core::updateDefaultGroupMembership( const User& user )
{
  if( applyDefaultGroupMembership( user ) )
    refreshDefaultChatCap(); // the room's reach follows an arrival at once, not on the next tick
}

bool Core::applyDefaultGroupMembership( const User& user )
{
  bool reachable = user.status() == User::Online;
  if( !reachable )
  {
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    reachable = !isLegacyPeer( user.id() ) && reportedRelayHopFor( user.id() ) != ID_INVALID;
#else
    reachable = reportedRelayHopFor( user.id() ) != ID_INVALID;
#endif
  }

  Group& default_group = m_groupManager.defaultGroup();
  const bool was_member = default_group.hasUser( user.id() );
  const bool is_member = reachable && user.preferences().participatesInDefaultChat();
  if( is_member == was_member )
    return false;

  if( is_member )
    default_group.addUser( user.id() );
  else
    default_group.removeUser( user.id() );
  return true;
}

void Core::broadcastToOnlinePeers( const Message& message )
{
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.status() == User::Online )
      post( user.id(), message, SmartOutbox::Kind::FanOut );
  }
}

void Core::broadcastToAuthorizedOnlinePeers( const Message& message )
{
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.status() == User::Online && canShareProfileWith( user.id() ) )
      post( user.id(), message, SmartOutbox::Kind::FanOut );
  }
}

bool Core::setUserFavorite( VNumber user_id, bool value )
{
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() )
    return false;

  if( user.isFavorite() == value )
    return false; // already in the requested state -- nothing to persist or announce

  user.setFavorite( value );
  m_userManager.setUser( user );

  qCDebug( lcCore ) << qPrintable( objectName() ) << ( value ? "favorited" : "unfavorited" ) << "user id" << user_id;
  emit userUpdated( user_id );
  return true;
}

bool Core::setUserRelationship( VNumber user_id, User::Relationship relationship )
{
  if( relationship < User::Discovered || relationship >= User::NumRelationships )
    return false;

  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() )
    return false;

  if( user.relationship() == relationship && user.relationshipOrigin() == User::Manual && !user.isContactSuspendedByKeyChange() )
    return false; // already the user's own decision -- nothing to persist or announce

  const User::Relationship previous_relationship = user.relationship();
  const User::RelationshipOrigin previous_origin = user.relationshipOrigin();
  const bool was_suspended = user.isContactSuspendedByKeyChange();
  // Deciding by hand is also the user's answer to a key change.
  user.setContactSuspendedByKeyChange( false );
  storeRelationship( user, relationship, User::Manual, QString() );

  qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "set by hand to"
                     << relationshipLogText( relationship ) << "-- was" << relationshipLogText( previous_relationship )
                     << relationshipOriginLogText( previous_origin ) << ( was_suspended ? "(key-change suspension lifted)" : "" );

  // A slot given or taken now, not at the next rotation.
  if( m_bluetoothAlwaysOn && ( previous_relationship == User::Contact ) != ( relationship == User::Contact ) )
    rotateOwnBluetoothPresence();
  refreshGossipCircleOf( user_id );
  emit userUpdated( user_id );
  return true;
}

void Core::storeRelationship( User& user, User::Relationship relationship, User::RelationshipOrigin origin, const QString& network_id )
{
  const bool becomes_contact = relationship == User::Contact && m_userManager.findUser( user.id() ).relationship() != User::Contact;
  user.setRelationship( relationship );
  user.setRelationshipOrigin( origin );
  user.setRelationshipNetworkId( network_id );
  m_userManager.setUser( user );

  if( becomes_contact && ( m_networkReachableUsers.contains( user.id() ) || m_bluetoothReachableUsers.contains( user.id() ) ) )
    tellPresenceAtLinkUp( user.id() );
}

bool Core::linkContact( VNumber new_id, VNumber old_id )
{
  User new_user = m_userManager.findUser( new_id );
  User old_user = m_userManager.findUser( old_id );
  if( !new_user.isValid() || !old_user.isValid() || new_user.isLocal() || old_user.isLocal() || new_id == old_id )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refused to link user id" << new_id << "to user id" << old_id << "-- not two remote users";
    return false;
  }
  if( isUserBlocked( new_user.privateUuid() ) || isUserBlocked( old_user.privateUuid() ) || old_user.relationship() != User::Contact || old_user.isHidden() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refused to link" << qPrintable( userLogLabel( new_user ) ) << "to" << qPrintable( userLogLabel( old_user ) )
                       << "-- the old one must be a Contact of the list, neither of them blocked";
    return false;
  }

  // The old identity leaves the lists as the inactive sweep leaves someone: its row stays, so its name stays right
  // in the groups and the quotes, and it comes back like anyone hidden if it connects again.
  const bool was_favorite = old_user.isFavorite();
  old_user.setFavorite( false );
  old_user.setContactSuspendedByKeyChange( false );
  old_user.setHiddenSinceActiveDay( m_activeDayCalendar.today() );
  storeRelationship( old_user, User::Discovered, User::Manual, QString() ); // Manual: no private network makes it a Contact again by itself

  const bool was_contact = new_user.relationship() == User::Contact;
  new_user.setContactSuspendedByKeyChange( false );
  new_user.setFavorite( new_user.isFavorite() || was_favorite );
  storeRelationship( new_user, User::Contact, User::Manual, QString() );

  qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( old_user ) ) << "linked to" << qPrintable( userLogLabel( new_user ) )
                     << "-- the old one hidden" << ( was_favorite ? "(favourite moved)" : "" );
  if( m_bluetoothAlwaysOn && !was_contact )
    rotateOwnBluetoothPresence(); // a slot given now, not at the next rotation
  emit userUpdated( old_id );
  emit userUpdated( new_id );
  dropLinkSuggestionsWith( new_id );
  dropLinkSuggestionsWith( old_id );
  mergeChatInto( old_id, new_id ); // a private chat's id is its peer's own

  // In the groups the local user manages, the new identity takes the old one's place: invited (membership is by
  // invitation), the old one removed. A group someone else manages is theirs to change.
  int replaced = 0;
  for( const Group& group : m_groupManager.customGroups() )
  {
    if( !group.isAdmin( ID_LOCAL_USER ) || !group.hasUser( old_id ) )
      continue;
    if( !group.hasUser( new_id ) )
      (void)inviteOrAddToGroup( group.id(), new_id, QString() );
    if( removeUserFromGroup( group.id(), old_id ) )
      ++replaced;
  }
  if( replaced > 0 )
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( new_user ) ) << "takes the old identity's place in" << replaced << "group(s) managed here";
  return true;
}

VNumber Core::linkSuggestionFor( VNumber new_id ) const
{
  return m_linkSuggestions.value( new_id, ID_INVALID );
}

bool Core::keepBoth( VNumber new_id )
{
  const VNumber old_id = m_linkSuggestions.take( new_id );
  if( old_id == ID_INVALID )
    return false;

  User new_user = m_userManager.findUser( new_id );
  new_user.addKeptApartFrom( m_userManager.findUser( old_id ).privateUuid() );
  m_userManager.setUser( new_user );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "keeping" << qPrintable( userLogLabel( new_user ) ) << "apart from user id" << old_id;
  emit userUpdated( new_id );
  emit linkSuggestionChanged( new_id );
  return true;
}

bool Core::associateChat( VNumber from_id, VNumber to_id )
{
  const User from_user = m_userManager.findUser( from_id );
  const User to_user = m_userManager.findUser( to_id );
  if( !from_user.isValid() || !to_user.isValid() || from_user.isLocal() || to_user.isLocal() || from_id == to_id || to_user.relationship() != User::Contact )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refused to associate chat id" << from_id << "with user id" << to_id << "-- not two remote users, the second a Contact";
    return false;
  }
  qCDebug( lcCore ) << qPrintable( objectName() ) << "the chat with" << qPrintable( userLogLabel( from_user ) ) << "joins the chat with" << qPrintable( userLogLabel( to_user ) );
  mergeChatInto( from_id, to_id ); // a private chat's id is its peer's own
  return true;
}

void Core::considerLinkSuggestion( VNumber new_id )
{
  if( m_linkSuggestions.contains( new_id ) )
    return;
  const User new_user = m_userManager.findUser( new_id );
  if( !new_user.isValid() || new_user.isLocal() || new_user.relationship() == User::Contact || new_user.identityCard().isEmpty()
      || isUserBlocked( new_user.privateUuid() ) )
    return; // a Contact already, or not proven yet: nothing to suggest

  const QString name = new_user.profile().displayName();
  User candidate;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.id() == new_id || user.relationship() != User::Contact || user.isHidden() || isUserBlocked( user.privateUuid() )
        || user.profile().displayName() != name || new_user.keptApartFrom().contains( user.privateUuid() )
        || m_linkSuggestedPairs.contains( { new_id, user.id() } ) )
      continue;
    if( !candidate.isValid() || candidate.lastConnection() < user.lastConnection() )
      candidate = user;
  }
  if( !candidate.isValid() )
    return;

  m_linkSuggestions.insert( new_id, candidate.id() );
  m_linkSuggestedPairs.insert( { new_id, candidate.id() } );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "suggesting" << qPrintable( userLogLabel( new_user ) ) << "may be" << qPrintable( userLogLabel( candidate ) )
                     << "-- a Contact of the same name";
  emit linkSuggestionChanged( new_id );
}

void Core::dropLinkSuggestionsWith( VNumber user_id )
{
  QList<VNumber> dropped;
  for( auto it = m_linkSuggestions.begin(); it != m_linkSuggestions.end(); )
  {
    if( it.value() != user_id && it.key() != user_id )
    {
      ++it;
      continue;
    }
    dropped.append( it.key() );
    it = m_linkSuggestions.erase( it );
  }
  for( VNumber new_id : std::as_const( dropped ) )
    emit linkSuggestionChanged( new_id );
}

QList<VNumber> Core::usersPromotedByNetwork( const QString& network_id ) const
{
  QList<VNumber> promoted;
  if( network_id.isEmpty() )
    return promoted;

  for( const User& user : m_userManager.remoteUsers().toList() )
  {
    if( user.isPromotedByNetwork( network_id ) )
      promoted.append( user.id() );
  }
  return promoted;
}

int Core::revertNetworkPromotions( const QString& network_id )
{
  const QList<VNumber> promoted = usersPromotedByNetwork( network_id );
  for( VNumber user_id : promoted )
  {
    User user = m_userManager.findUser( user_id );
    user.setContactSuspendedByKeyChange( false );
    storeRelationship( user, User::Discovered, User::Undecided, QString() );
    qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) )
                       << "demoted to Discovered -- its promotion by network" << m_networkClassifier.classification( network_id ).name << "was reverted";
  }

  for( VNumber user_id : promoted )
  {
    refreshGossipCircleOf( user_id );
    emit userUpdated( user_id );
  }

  return static_cast<int>( promoted.size() );
}

void Core::promoteToContactOnPrivateNetwork( VNumber user_id, const QHostAddress& host_address )
{
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() || isUserBlocked( user.privateUuid() ) || user.relationshipOrigin() == User::Manual )
    return;

  const QString network_id = m_networkClassifier.networkIdForAddress( host_address );
  if( !m_networkClassifier.isPrivate( network_id ) )
    return;

  if( user.relationship() == User::Contact && user.relationshipNetworkId() == network_id )
    return; // already promoted by this very network

  const bool newly_promoted = user.relationship() != User::Contact;
  storeRelationship( user, User::Contact, User::PrivateNetwork, network_id );

  qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) )
                     << ( newly_promoted ? "promoted to Contact by private network" : "still a Contact, now tagged with private network" ) << m_networkClassifier.classification( network_id ).name;
  emit userUpdated( user_id );
}

void Core::onDirectNetworkConnection( VNumber user_id, const QHostAddress& host_address )
{
  m_directPeerHostAddresses.insert( user_id, host_address );

  if( isDirectlyOnPrivateNetwork( user_id ) )
    liftContactSuspension( user_id, "seen again directly on a private network" );

  promoteToContactOnPrivateNetwork( user_id, host_address );
}

bool Core::isDirectlyOnPrivateNetwork( VNumber user_id ) const
{
  const auto host_address = m_directPeerHostAddresses.constFind( user_id );
  return host_address != m_directPeerHostAddresses.cend()
      && m_networkClassifier.isPrivate( m_networkClassifier.networkIdForAddress( host_address.value() ) );
}

void Core::liftContactSuspension( VNumber user_id, const char* reason )
{
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || !user.isContactSuspendedByKeyChange() )
    return;

  user.setContactSuspendedByKeyChange( false );
  m_userManager.setUser( user );

  qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "Contact permissions restored --" << reason;
  emit userUpdated( user_id );
}

User::Relationship Core::effectiveRelationship( VNumber user_id ) const
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() || user.relationship() != User::Contact
      || user.isContactSuspendedByKeyChange() || isUserBlocked( user.privateUuid() ) )
    return User::Discovered;

  // The handshake's two facts, ahead of the network (see this method's
  // own doc comment): a live link proving another key withholds the
  // authority wherever the peer is, every live link proving the pinned
  // key grants it wherever the peer is.
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  if( std::ranges::any_of( links, []( const PeerLink& link ) { return link.isDisputed; } ) )
    return User::Discovered;
  if( !links.isEmpty() && std::ranges::all_of( links, [ &user ]( const PeerLink& link ) { return !link.staticKey.isEmpty() && link.staticKey == user.e2ePublicKey(); } ) )
    return User::Contact;

  if( m_directPeerHostAddresses.contains( user_id ) )
    return isDirectlyOnPrivateNetwork( user_id ) ? User::Contact : User::Discovered;

  // Connected without a usable address, or over Bluetooth only: nothing
  // proves the pinned key, no link proved one (see this method's own doc comment).
  if( m_networkReachableUsers.contains( user_id ) || m_bluetoothReachableUsers.contains( user_id ) )
    return User::Discovered;

  return User::Contact;
}

void Core::onNetworkCategoryChanged( const QString& network_id, NetworkCategory previous_category, NetworkCategory category )
{
  if( category == NetworkCategory::Private )
  {
    // Peers already connected on the network when it was classified: the
    // classification usually comes after joining, since the user is asked then.
    const QHash<VNumber, QHostAddress> direct_peers = m_directPeerHostAddresses;
    for( auto it = direct_peers.cbegin(); it != direct_peers.cend(); ++it )
      onDirectNetworkConnection( it.key(), it.value() );
    return;
  }

  if( previous_category != NetworkCategory::Private )
    return;

  const int promoted_count = static_cast<int>( usersPromotedByNetwork( network_id ).size() );
  if( promoted_count > 0 )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "network" << m_networkClassifier.classification( network_id ).name
                       << "is no longer private;" << promoted_count << "contact(s) it promoted can be reverted, none demoted automatically";
    emit networkPromotionsRevocable( network_id, promoted_count );
  }
}

bool Core::isProfileShareContactsOnly() const
{
  return !mp_settings
      || mp_settings->value( QLatin1String( c_shareProfileWithSettingsKey ) ).toString() != QLatin1String( c_shareModeEveryone );
}

void Core::setProfileShareContactsOnly( bool value )
{
  if( !mp_settings || isProfileShareContactsOnly() == value )
    return;

  mp_settings->setValue( QLatin1String( c_shareProfileWithSettingsKey ),
    value ? QLatin1String( c_shareModeContactsOnly ) : QLatin1String( c_shareModeEveryone ) );
  emit shareModesChanged();
}

bool Core::isStatusSharedWithContacts() const
{
  if( !mp_settings || !mp_settings->contains( QLatin1String( c_shareStatusWithSettingsKey ) ) )
    return true;
  return mp_settings->value( QLatin1String( c_shareStatusWithSettingsKey ) ).toString() == QLatin1String( c_shareStatusContacts );
}

void Core::setStatusSharedWithContacts( bool value )
{
  if( !mp_settings || isStatusSharedWithContacts() == value )
    return;

  mp_settings->setValue( QLatin1String( c_shareStatusWithSettingsKey ),
    value ? QLatin1String( c_shareStatusContacts ) : QLatin1String( c_shareStatusNobody ) );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "our presence status is now shared with" << ( value ? "contacts" : "nobody" );
  presenceSharingChanged();
  emit shareModesChanged();
}

bool Core::canShareProfileWith( VNumber user_id ) const
{
  // Absolute veto, ahead of the sharing mode.
  if( isUserBlocked( m_userManager.findUser( user_id ).privateUuid() ) )
    return false;

  return !isProfileShareContactsOnly() || effectiveRelationship( user_id ) == User::Contact;
}

int Core::inactiveUserDays() const noexcept
{
  return m_inactiveUserDays;
}

void Core::setInactiveUserDays( int days )
{
  const int clamped = std::clamp( days, 0, c_maxInactiveUserDays );
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_inactiveUserDaysSettingsKey ), clamped );
  if( clamped == m_inactiveUserDays )
    return;

  m_inactiveUserDays = clamped;
  emit inactiveUserDaysChanged( clamped );
}

int Core::groupMemberDays() const noexcept
{
  return m_groupMemberDays;
}

void Core::setGroupMemberDays( int days )
{
  const int clamped = std::clamp( days, 0, c_maxInactiveUserDays );
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_groupMemberDaysSettingsKey ), clamped );
  if( clamped == m_groupMemberDays )
    return;

  m_groupMemberDays = clamped;
  emit groupMemberDaysChanged( clamped );
}

void Core::removeInactiveUsers()
{
  const int threshold_days = m_inactiveUserDays;
  if( threshold_days <= 0 )
    return; // 0 or negative disables the sweep entirely -- a deliberate opt-out, not a bug

  // **Counted in this installation's own active days, never against the
  // system clock** -- see ActiveDayCalendar's class comment for what a
  // wrong clock, or a machine simply switched off for two months, used
  // to do here.
  //
  // A snapshot, not a live iteration: erasing a row below removes it
  // from m_userManager's own repository, which would invalidate an
  // iterator into it mid-loop.
  QList<VNumber> candidate_ids;
  QList<VNumber> never_stamped_ids;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.status() == User::Online )
      continue; // never remove someone we're actively talking to right now

    if( user.isHidden() )
      continue; // hidden already: shown again only when they come back

    if( !user.lastConnection().isValid() )
      continue; // never actually connected (a bare placeholder, see resolveOrMintUserId()) -- not eligible

    if( user.lastSeenActiveDay() < 1 )
    {
      never_stamped_ids.append( user.id() );
      continue;
    }

    if( m_activeDayCalendar.activeDaysSince( user.lastSeenActiveDay() ) < threshold_days )
      continue; // recently active -- not eligible

    candidate_ids.append( user.id() );
  }

  // A row saved before lastSeenActiveDay() existed carries only a date,
  // which is the very thing not to be trusted: its count starts today.
  // Errs on the side of keeping somebody a little longer, once.
  for( VNumber user_id : never_stamped_ids )
  {
    User user = m_userManager.findUser( user_id );
    user.setLastSeenActiveDay( m_activeDayCalendar.today() );
    m_userManager.setUser( user );
    emit userUpdated( user_id ); // persists it, like a fresh lastConnection()
  }

  QList<VNumber> hidden_ids;
  QList<VNumber> erased_ids;
  for( VNumber user_id : candidate_ids )
  {
    const User user = m_userManager.findUser( user_id );
    if( hasTraces( user ) )
    {
      hideInactiveUser( user_id );
      hidden_ids.append( user_id );
      continue;
    }
    if( !eraseUserRow( user ) )
      continue;
    qCDebug( lcCore ) << qPrintable( objectName() ) << "erased inactive user id" << user_id << "-- not seen for" << threshold_days << "active days, no traces";
    dropChatDraft( user_id ); // an empty private chat, perhaps with a draft: it goes with them
    erased_ids.append( user_id );
  }

  if( !hidden_ids.isEmpty() || !erased_ids.isEmpty() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "inactive-user sweep:" << hidden_ids.size() << "hidden," << erased_ids.size() << "erased";
    emit inactiveUsersSwept( hidden_ids, erased_ids, threshold_days );
  }
}

void Core::sweepUnmetCardRows()
{
  const int days = m_gossipConfig.placeholderSweepActiveDays;
  if( days <= 0 )
    return; // 0 is never, as for the inactive-user sweep

  const int today = m_activeDayCalendar.today();
  QList<VNumber> restamped_ids;
  QList<VNumber> due_ids;
  for( const User& user : m_userManager.remoteUsers() ) // ids only: erasing below would move the list under this loop
  {
    if( user.cardMintedBy().isNull() || user.lastConnection().isValid() || user.status() == User::Online )
      continue;

    if( m_relayRoutingTable.hasCandidates( user.privateUuid() ) )
    {
      // Reachable right now: not forgotten, and its days start over, so it does not fall the day the route goes.
      if( user.lastSeenActiveDay() != today )
        restamped_ids.append( user.id() );
      continue;
    }

    if( m_activeDayCalendar.activeDaysSince( user.lastSeenActiveDay() ) >= days && !hasTraces( user ) )
      due_ids.append( user.id() );
  }

  for( VNumber user_id : restamped_ids )
  {
    User user = m_userManager.findUser( user_id );
    user.setLastSeenActiveDay( today );
    m_userManager.setUser( user );
    emit userSaveRequested( user_id );
  }

  for( VNumber user_id : due_ids )
  {
    if( !eraseUserRow( m_userManager.findUser( user_id ) ) )
      continue;
    dropChatDraft( user_id );
    m_networkStats.noteUnmetCardRowSwept();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "erased user id" << user_id << "-- made from a card, never met, named by nothing for" << days << "active days";
  }
}

int Core::gossipHintCount() const
{
  return m_relayRoutingTable.hints().size();
}

int Core::cardRowsMintedBy( const QUuid& neighbour_uuid ) const
{
  return static_cast<int>( std::ranges::count_if( m_userManager.remoteUsers(), [ &neighbour_uuid ]( const User& user )
  {
    return user.cardMintedBy() == neighbour_uuid && !user.lastConnection().isValid();
  } ) );
}

bool Core::mayMintFromCardsOf( const QUuid& neighbour_uuid ) const
{
  return cardRowsMintedBy( neighbour_uuid ) < m_gossipConfig.cardRowsPerNeighbour;
}

void Core::noteRowMintedFromCard( const QUuid& user_uuid, const QUuid& neighbour_uuid )
{
  User user = m_userManager.findUserByUuid( user_uuid );
  if( !user.isValid() )
    return;
  user.setCardMintedBy( neighbour_uuid );
  user.setLastSeenActiveDay( m_activeDayCalendar.today() );
  m_userManager.setUser( user );
  emit userUpdated( user.id() ); // persists it, and shows the person
}

bool Core::hasTraces( const User& user ) const
{
  if( user.appearsInHistory() || m_chatIdsWithMessages.contains( user.id() ) )
    return true;
  if( user.relationship() == User::Contact || isUserBlocked( user.privateUuid() ) )
    return true;
  return std::ranges::any_of( m_groupManager.customGroups(), [ &user ]( const Group& group ) { return group.hasUser( user.id() ); } );
}

void Core::hideInactiveUser( VNumber user_id )
{
  User user = m_userManager.findUser( user_id );
  user.setHiddenSinceActiveDay( m_activeDayCalendar.today() );
  m_userManager.setUser( user );
  const int failed = failWaitingCopiesTo( user_id );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "hid inactive user id" << user_id << "-- not seen for" << m_inactiveUserDays
                     << "active days, kept for their messages;" << failed << "waiting copy(ies) not delivered";
  emit userUpdated( user_id ); // persists the flag; the lists leave them out
  if( !isChatArchivedByHand( user_id ) )
    emit chatArchivedChanged( user_id, true ); // their private chat goes under "Archive" by isChatArchived()'s rule
}

int Core::failWaitingCopiesTo( VNumber user_id )
{
  int failed = 0;
  QList<QUuid> finished;
  QList<ChatMessage> to_persist; // emitted after the loop -- see failLateDefaultChatCopies()
  for( auto it = m_pendingDeliveryAcks.begin(); it != m_pendingDeliveryAcks.end(); ++it )
  {
    ChatMessage& chat_message = it.value();
    if( !failUndeliveredCopy( chat_message, user_id ) )
      continue;
    ++failed;
    to_persist.append( chat_message ); // written with the copy Failed, so a restart never queues it again
    if( !isCopyStillOwed( chat_message ) )
      finished.append( it.key() );
  }

  for( const QUuid& message_uuid : finished )
  {
    m_pendingDeliveryAcks.remove( message_uuid );
    m_pendingDeliveryAckTicksSinceAttempt.remove( message_uuid );
    m_pendingDeliveryAckRelayHops.remove( message_uuid );
    m_defaultChatCopySentAt.remove( message_uuid );
  }

  for( const ChatMessage& chat_message : std::as_const( to_persist ) )
    announceReceipt( chat_message, user_id, ChatMessageReceiptReason::RecipientHidden );
  return failed;
}

void Core::noteInHistory( VNumber user_id )
{
  if( user_id == ID_LOCAL_USER )
    return;
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.appearsInHistory() )
    return;
  user.setAppearsInHistory( true );
  m_userManager.setUser( user );
  emit userSaveRequested( user_id ); // persists it: once per user, ever
}

void Core::noteActiveDay()
{
  if( !m_activeDayCalendar.noteToday( QDate::currentDate() ) )
    return;

  if( QSettings* settings = writableSettings() )
    m_activeDayCalendar.save( *settings );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "active day" << m_activeDayCalendar.today() << "begins";

  // A copy waits so many active days, so a new one is when a copy may
  // have reached its term. Before the database is open nothing answers:
  // the start runs its own sweep.
  if( m_databaseConfig.queuedCopyMaxActiveDays > 0 )
    emit waitingCopiesExpiryRequested( m_activeDayCalendar.today(), m_databaseConfig.queuedCopyMaxActiveDays );
}

bool Core::acceptUserClockTime( const QDateTime& stated_now )
{
  if( !m_clockGuard.acceptUserTime( stated_now ) )
    return false;

  noteClockSeen(); // the answer is the next start's own floor too
  emitClockStateIfChanged();
  return true;
}

bool Core::confirmSystemClock()
{
  if( !m_clockGuard.confirmSystemClock() )
    return false;

  noteClockSeen(); // persists the confirmation with the new "last time seen"
  emitClockStateIfChanged();
  return true;
}

void Core::runWaitingCopiesSweepForTest( int active_days_later )
{
  if( m_databaseConfig.queuedCopyMaxActiveDays > 0 )
    emit waitingCopiesExpiryRequested( m_activeDayCalendar.today() + std::max( 0, active_days_later ), m_databaseConfig.queuedCopyMaxActiveDays );
}

void Core::emitClockStateForTest()
{
  emitClockStateIfChanged();
}

void Core::emitClockStateIfChanged()
{
  const bool looks_wrong = m_clockGuard.looksWrong();
  const QString violated_floor = ClockGuard::floorToString( m_clockGuard.violatedFloor() );
  if( looks_wrong == m_lastReportedClockLooksWrong && violated_floor == m_lastReportedClockFloor )
    return;

  m_lastReportedClockLooksWrong = looks_wrong;
  m_lastReportedClockFloor = violated_floor;
  emit clockStateChanged( looks_wrong, violated_floor, m_clockGuard.systemClockNow(), m_clockGuard.violatedFloorValue() );
}

void Core::noteClockSeen()
{
  if( QSettings* settings = writableSettings() )
    m_clockGuard.save( *settings );
}

bool Core::eraseUserRow( const User& user )
{
  if( !m_userManager.removeUser( user ) )
    return false;
  forgetNearby( user );
  m_relayRoutingTable.forgetUser( user.privateUuid() );
  m_relayReplayWindows.remove( user.privateUuid() ); // its highest went with the row: a window kept would outlive it
  m_relayReplayWindowKeys.remove( user.privateUuid() );
  m_relayReplayHighestDue.remove( user.privateUuid() );
  forgetCompactMessageId( user.privateUuid() );
  m_leases.forget( user.privateUuid() ); // the lease table's bound: one entry per user row
  m_heardUnreached.forget( user.privateUuid() );
  forgetHeardInBroadcast( user.id() );
  m_groupCardsSent.remove( user.id() );
  m_groupAnsweredAtMsecs.remove( user.id() );
  m_groupAskedAtMsecs.remove( user.id() );
  m_groupRemovalsTold.remove( user.id() );
  m_firstPreferencesAwaited.remove( user.id() );
  m_peerPreferencesBytes.remove( user.id() );
  m_peerPreferencesOnTheirWay.remove( user.id() );
  m_pendingE2eKeys.remove( user.id() );
  // **Their private chat's archive and mute flags go with them**: the
  // shared counter may give the id to someone new after a restart, whose
  // chat must open neither archived nor muted.
  if( m_archivedChatIds.remove( user.id() ) && mp_settings )
    ArchivedChatStore::save( *mp_settings, m_archivedChatIds );
  if( m_mutedChatIds.remove( user.id() ) && mp_settings )
    MutedChatStore::save( *mp_settings, m_mutedChatIds );
  emit userRemoved( user.id() );
  return true;
}

QString Core::legacyPeerVersion( VNumber user_id ) const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || !user.isLegacy() )
    return QString();

  const QVersionNumber version = QVersionNumber::fromString( user.systemInfo().appVersion() );
  return version.majorVersion() == 5 ? version.toString() : QString();
#else
  Q_UNUSED( user_id )
  return QString();
#endif
}

bool Core::isLegacyPeerPreNative( VNumber user_id ) const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  return LegacyCodec::isPreNativeVersion( legacyPeerVersion( user_id ) );
#else
  Q_UNUSED( user_id )
  return false;
#endif
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void Core::noteLegacyPeerUpgraded( VNumber user_id )
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) )
                     << "a 5.x peer connected natively -- saying so in its private chat";
  addSystemLine( user_id, tr( "%1 has updated BeeBEEP: messages, files and voice messages travel with the newer encryption." )
                            .arg( TextRules::nameOrFallback( user.profile().displayName(), user.privateUuid() ) ) );
}
#endif

void Core::nudgeIfPeerIsNewer( const User& user )
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // A 5.x number is another generation's, never a newer 6.x.
  if( user.isLegacy() )
    return;
#endif

  // Not before the peer's own name is known: its UserPreferences, which
  // carries the version, arrives before its UserIdentity, and a nudge
  // naming "Bee-123456" says nothing. onUserIdentityMessageReceived() asks
  // again once the name is in.
  if( !user.profile().lastModified().isValid() )
    return;

  // Suffix ignored ("6.1.0-812" is 6.1.0): fix-only releases count, a build number does not.
  const QVersionNumber peer_version = QVersionNumber::fromString( user.systemInfo().appVersion() );
  const QVersionNumber local_version = QVersionNumber::fromString( m_userManager.localUser().systemInfo().appVersion() );
  if( peer_version.isNull() || local_version.isNull() || peer_version <= local_version )
    return;

  if( !m_unknownTypeLedger.takeNudge() )
    return; // once per run in all: a network halfway through an upgrade would otherwise nudge once per peer

  qCDebug( lcCore ) << qPrintable( objectName() ) << qPrintable( userLogLabel( user ) ) << "uses a newer BeeBEEP" << peer_version.toString()
                     << "than ours" << local_version.toString() << "-- nudging once";
  //: %3 is a web address.
  addSystemLine( ID_DEFAULT_CHAT, tr( "%1 is using a newer BeeBEEP (%2). Download it from %3" )
                                    .arg( user.profile().displayName(), peer_version.toString(), QLatin1String( ReleaseFile::c_defaultPage ) ) );
}

void Core::addSystemLine( VNumber chat_id, const QString& text )
{
  ChatMessage line;
  line.setMessageUuid( QUuid::createUuid() );
  line.setGroupId( chat_id );
  line.setSenderId( ID_INVALID );
  line.setText( text );
  line.setTimestamp( m_clockGuard.now() );
  line.setPersistent( false );
  line.setSystemLine( true );
  m_systemLines[ chat_id ].append( line );
  emit chatSystemLineAdded( line );
}

QList<ChatMessage> Core::systemLines( VNumber chat_id ) const
{
  return m_systemLines.value( chat_id );
}
