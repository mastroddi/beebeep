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

#include "CoreClient.h"

#include "ConsoleServerConfig.h"
#include "Core.h"
#include "CoreServices.h"
#include "Log.h"
#include "NetworkMonitor.h"
#include "PresetMessageList.h"

namespace
{
/** @brief A preset message change Core refused though the published list allowed it (changed meanwhile from elsewhere): said in the log, the rows unchanged. */
void reportPresetRefusal( const PresetMessageList& presets, const char* what, PresetMessageRefusal refusal )
{
  if( refusal != PresetMessageRefusal::None )
    qCWarning( lcUi ) << qPrintable( presets.objectName() ) << "refused to" << what << "a preset message asked by the interface:" << static_cast<int>( refusal );
}
}

void CoreClient::relayApp()
{
  constexpr CorePublisher::Domain c_app = CorePublisher::Domain::App;
  m_relays << m_publisher.relay( c_app, &m_core.networkMonitor(), &NetworkMonitor::onlineStateChanged, [ this ]( bool is_online ) { emit onlineStateChanged( is_online ); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::searchStarted, [ this ]() { emit searchStarted(); } );
  // The Office offer's evidence: CoreStateApp reads the offer at every
  // publication, and these make one when nothing else would.
  m_relays << m_publisher.relay( c_app, &m_core, &Core::otherPasswordHostsChanged, []() {} );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::ownPasswordHostsChanged, []() {} );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::searchCompleted, [ this ]( bool ) { emit searchCompleted(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::searchProgressChanged, [ this ]() { emit searchProgressChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::bluetoothSearchProblemChanged, [ this ]() { emit bluetoothSearchProblemChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::localListenPortChanged, [ this ]() { emit localListenPortChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::connectionProblemsChanged, [ this ]( const QString& interface_name, bool has_problems )
  {
    emit connectionProblemsChanged( interface_name, has_problems );
  } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::defaultChatSendingChanged, [ this ]( bool allowed, int online_users_peak, const QString& reason )
  {
    emit defaultChatSendingChanged( allowed, online_users_peak, reason );
  } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::maxDefaultChatTextBytesChanged, [ this ]( int max_bytes ) { emit maxDefaultChatTextBytesChanged( max_bytes ); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::keepaliveConfigChanged, [ this ]( const KeepaliveConfig& keepalive_config )
  {
    emit keepaliveConfigChanged( keepalive_config );
  } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::defaultChatConfigChanged, [ this ]( const DefaultChatConfig& default_chat_config )
  {
    emit defaultChatConfigChanged( default_chat_config );
  } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::inactiveUserDaysChanged, [ this ]( int days ) { emit inactiveUserDaysChanged( days ); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::groupMemberDaysChanged, [ this ]( int days ) { emit groupMemberDaysChanged( days ); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::inactiveUsersSwept, [ this ]( const QList<VNumber>& hidden_ids, const QList<VNumber>& erased_ids, int days )
  {
    emit inactiveUsersSwept( hidden_ids, erased_ids, days );
  } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::notificationRaised, [ this ]( const Notification& notification ) { emit notificationRaised( notification ); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::databaseAvailabilityChanged, [ this ]() { emit databaseAvailabilityChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::databaseRetryRefused, [ this ]() { emit databaseRetryRefused(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::databaseNewKeysSetAside, [ this ]( bool done ) { emit databaseNewKeysSetAside( done ); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::backupExportProgress, [ this ]( BackupExport::Step step, int percent ) { emit backupExportProgress( step, percent ); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::backupExportFinished, [ this ]( BackupExportResult result, qint64 needed_bytes )
  {
    emit backupExportFinished( result, needed_bytes );
  } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::identityAvailabilityChanged, [ this ]() { emit identityAvailabilityChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::dataFolderAccessChanged, [ this ]() { emit dataFolderAccessChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::settingsFileAccessChanged, [ this ]() { emit settingsFileAccessChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::setAsideEntriesChanged, [ this ]() { emit setAsideEntriesChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::dataFolderPrivacyChanged, [ this ]() { emit dataFolderPrivacyChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::localNetworkUnreachableChanged, [ this ]() { emit localNetworkUnreachableChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::legacyOwnProfileSeen, [ this ]() { emit legacyOwnProfileSeen(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::networkStartProblemChanged, [ this ]() { emit networkStartProblemChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::lowDiskSpaceChanged, [ this ]() { emit lowDiskSpaceChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::cacheAvailabilityChanged, [ this ]() { emit cacheAvailabilityChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::newerVersionChanged, [ this ]() { emit newerVersionChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::identityInUseElsewhere, [ this ]( const QString& where, IdentityInUseKind kind ) { emit identityInUseElsewhere( where, kind ); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::identityInUseChanged, [ this ]() { emit identityInUseChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::separateIdentityReady, [ this ]( bool ready ) { emit separateIdentityReady( ready ); } );
  m_relays << m_publisher.relay( c_app, &m_core.presetMessages(), &PresetMessageList::presetMessagesChanged, [ this ]() { emit presetMessagesChanged(); } );
  // The services' pointer only to connect, which is safe from any thread: never kept here (see CorePublisher::setServices()).
  if( CoreServices* p_services = m_publisher.services() )
    m_relays << m_publisher.relay( c_app, p_services, &CoreServices::consoleFactsChanged, [ this ]() { emit consoleFactsChanged(); } );
  m_relays << m_publisher.relay( c_app, &m_core, &Core::clockStateChanged,
                                 [ this ]( bool looks_wrong, const QString& violated_floor, const QDateTime& system_clock_now, const QDateTime& floor_value )
  {
    emit clockStateChanged( looks_wrong, violated_floor, system_clock_now, floor_value );
  } );

  constexpr CorePublisher::Domain c_settings = CorePublisher::Domain::Settings;
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::searchMechanismsChanged, [ this ]() { emit searchMechanismsChanged(); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::officeChanged, [ this ]() { emit officeChanged(); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::bonjourEnabledChanged, [ this ]( bool enabled ) { emit bonjourEnabledChanged( enabled ); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::bluetoothAlwaysOnSettingsChanged, [ this ]() { emit bluetoothAlwaysOnSettingsChanged(); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::secureDeleteChanged, [ this ]( bool ) { emit secureDeleteChanged(); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::downloadFolderChanged, [ this ]() { emit downloadFolderChanged(); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::preferIPv6Changed, [ this ]( bool prefer_ipv6 ) { emit preferIPv6Changed( prefer_ipv6 ); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::minimumPasswordProtectionChanged, [ this ]() { emit minimumPasswordProtectionChanged(); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::notificationsEnabledChanged, [ this ]( bool enabled ) { emit notificationsEnabledChanged( enabled ); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::notificationSoundEnabledChanged, [ this ]( bool enabled ) { emit notificationSoundEnabledChanged( enabled ); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::beepSoundChanged, [ this ]( const QString& ) { emit beepSoundChanged(); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::windowShownOnMessageChanged, [ this ]( bool shown ) { emit windowShownOnMessageChanged( shown ); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::newMessagesBarEnabledChanged, [ this ]( bool enabled ) { emit newMessagesBarEnabledChanged( enabled ); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::windowAlertEnabledChanged, [ this ]( bool enabled ) { emit windowAlertEnabledChanged( enabled ); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::shareModesChanged, [ this ]() { emit shareModesChanged(); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::ownPresenceStatusChanged, [ this ]() { emit ownPresenceStatusChanged(); } );
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::awayAfterMinutesChanged, [ this ]() { emit awayAfterMinutesChanged(); } );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  m_relays << m_publisher.relay( c_settings, &m_core, &Core::legacyBridgeEnabledChanged, [ this ]( bool enabled ) { emit legacyBridgeEnabledChanged( enabled ); } );
#endif
  // The local user confirmed: isLocalProfileConfigured() is read from the settings.
  m_relays << connect( &m_core, &Core::userUpdated, &m_publisher, [ publisher = &m_publisher ]( VNumber user_id )
  {
    if( user_id == ID_LOCAL_USER )
      publisher->markDirty( CorePublisher::Domain::Settings );
  }, Qt::DirectConnection );
}

void CoreClient::postChanging( CorePublisher::Domain domain, std::function<void( Core& )> change )
{
  CorePublisher* publisher = &m_publisher;
  post( [ publisher, domain, change = std::move( change ) ]( Core& core )
  {
    change( core );
    publisher->markDirty( domain );
  } );
}

void CoreClient::updateLocalProfile( std::function<void( UserProfile& profile, const QDate& today )> edit )
{
  post( [ edit = std::move( edit ) ]( Core& core )
  {
    UserProfile profile = core.userManager().localUser().profile();
    edit( profile, core.clockGuard().now().date() );
    (void)core.updateLocalProfile( profile );
  } );
}

void CoreClient::updateLocalPreferences( std::function<void( UserPreferences& preferences )> edit )
{
  post( [ edit = std::move( edit ) ]( Core& core )
  {
    UserPreferences preferences = core.userManager().localUser().preferences();
    edit( preferences );
    (void)core.updateLocalPreferences( preferences );
  } );
}

void CoreClient::updateLocalAvatar( const QByteArray& png_bytes )
{
  post( [ png_bytes ]( Core& core ) { (void)core.updateLocalAvatar( png_bytes ); } );
}

void CoreClient::removeLocalAvatar()
{
  post( []( Core& core ) { (void)core.removeLocalAvatar(); } );
}

void CoreClient::startBackupExport( const QString& target_path, QString password, QObject* context, std::function<void( bool started )> then )
{
  askChanging<bool>( CorePublisher::Domain::App, [ target_path, password = std::move( password ) ]( Core& core ) mutable
  {
    return core.startBackupExport( target_path, std::move( password ) );
  }, context, std::move( then ) );
}

void CoreClient::restoreBackup( QString password, QObject* context, std::function<void( BackupRestoreResult result, qint64 needed_bytes )> then )
{
  askChanging<std::pair<BackupRestoreResult, qint64>>( CorePublisher::Domain::App, [ password = std::move( password ) ]( Core& core ) mutable
  {
    qint64 needed_bytes = 0;
    const BackupRestoreResult result = core.restoreBackup( std::move( password ), &needed_bytes );
    return std::make_pair( result, needed_bytes );
  }, context, [ then = std::move( then ) ]( const std::pair<BackupRestoreResult, qint64>& answer ) { then( answer.first, answer.second ); } );
}

void CoreClient::cancelBackupExport()
{
  post( []( Core& core ) { core.cancelBackupExport(); } );
}

void CoreClient::confirmLocalProfile( const QString& network_password, QObject* context, std::function<void( bool confirmed )> then )
{
  askChanging<bool>( CorePublisher::Domain::Settings, [ network_password ]( Core& core )
  {
    const QByteArray typed = network_password.trimmed().toUtf8();
    if( !typed.isEmpty() )
    {
      static_cast<void>( core.updateNetworkPassword( true, network_password ) );
      if( !core.useNetworkPassword() || core.networkPassword() != typed )
        return false; // refused (the store, the minimum): nothing confirmed, nothing starts
    }
    core.confirmLocalProfile();
    return true;
  }, context, std::move( then ) );
}

void CoreClient::useSeparateIdentity()
{
  postChanging( CorePublisher::Domain::App, []( Core& core ) { core.useSeparateIdentity(); } );
}

void CoreClient::dismissNewerVersion()
{
  postChanging( CorePublisher::Domain::App, []( Core& core ) { core.dismissNewerVersion(); } );
}

void CoreClient::startWithNewKeys()
{
  postChanging( CorePublisher::Domain::App, []( Core& core ) { core.startWithNewKeys(); } );
}

void CoreClient::deleteSetAside( const QString& entry_name )
{
  postChanging( CorePublisher::Domain::App, [ entry_name ]( Core& core ) { core.deleteSetAside( entry_name ); } );
}

void CoreClient::startFreshDatabase()
{
  postChanging( CorePublisher::Domain::App, []( Core& core ) { core.startFreshDatabase(); } );
}

void CoreClient::retryDatabaseOpen()
{
  postChanging( CorePublisher::Domain::App, []( Core& core ) { core.retryDatabaseOpen(); } );
}

void CoreClient::setSearchByNetwork( bool enabled )
{
  postChanging( CorePublisher::Domain::Settings, [ enabled ]( Core& core )
  {
    SearchMechanisms mechanisms = core.searchMechanisms();
    mechanisms.network = enabled;
    (void)core.setSearchMechanisms( mechanisms );
  } );
}

void CoreClient::setSearchByBluetooth( bool enabled )
{
  postChanging( CorePublisher::Domain::Settings, [ enabled ]( Core& core )
  {
    SearchMechanisms mechanisms = core.searchMechanisms();
    mechanisms.bluetooth = enabled;
    (void)core.setSearchMechanisms( mechanisms );
  } );
}

void CoreClient::setSearchByMulticast( bool enabled )
{
  postChanging( CorePublisher::Domain::Settings, [ enabled ]( Core& core )
  {
    SearchMechanisms mechanisms = core.searchMechanisms();
    mechanisms.multicast = enabled;
    (void)core.setSearchMechanisms( mechanisms );
  } );
}

void CoreClient::recheckLocalNetwork()
{
  postChanging( CorePublisher::Domain::App, []( Core& core ) { core.recheckLocalNetwork(); } );
}

void CoreClient::searchUsersAgain()
{
  postChanging( CorePublisher::Domain::App, []( Core& core ) { core.searchUsersAgain(); } );
}

void CoreClient::searchUsersWithoutBluetooth()
{
  postChanging( CorePublisher::Domain::App, []( Core& core )
  {
    const SearchMechanisms mechanisms = core.searchMechanisms();
    if( mechanisms.network || mechanisms.multicast )
      core.searchUsers( SearchAskedBy::Person, mechanisms.network, false, mechanisms.multicast );
  } );
}

void CoreClient::searchUsersAt( SearchDistance distance )
{
  postChanging( CorePublisher::Domain::App, [ distance ]( Core& core ) { core.searchUsers( SearchAskedBy::Person, true, false, false, distance ); } );
}

void CoreClient::stopSearch()
{
  postChanging( CorePublisher::Domain::App, []( Core& core ) { core.stopSearch(); } );
}

void CoreClient::setBluetoothPermissionGranted( bool granted )
{
  post( [ granted ]( Core& core ) { core.setBluetoothPermissionGranted( granted ); } );
}

void CoreClient::setEffortLevel( EffortLevel level )
{
  postChanging( CorePublisher::Domain::App, [ level ]( Core& core ) { (void)core.setEffortLevel( level, true ); } );
}

void CoreClient::updateNetworkPassword( bool use_network_password, const QString& password, QObject* context, std::function<void( bool, bool )> then )
{
  askChanging<std::pair<bool, bool>>( CorePublisher::Domain::Settings, [ use_network_password, password ]( Core& core )
  {
    bool not_saved = false;
    const bool changed = core.updateNetworkPassword( use_network_password, password, &not_saved );
    return std::pair<bool, bool>( changed, not_saved );
  }, context, [ then = std::move( then ) ]( std::pair<bool, bool> answer ) { then( answer.first, answer.second ); } );
}

void CoreClient::askNetworkPassword( QObject* context, std::function<void( QByteArray )> then )
{
  ask<QByteArray>( []( Core& core ) { return core.networkPassword(); }, context, std::move( then ) );
}

void CoreClient::setPanicModeEnabled( bool enabled, QObject* context, std::function<void( bool )> then )
{
  askChanging<bool>( CorePublisher::Domain::Settings, [ enabled ]( Core& core )
  {
    if( enabled == core.panicModeEnabled() )
      return false;
    core.setPanicModeEnabled( enabled );
    return true;
  }, context, std::move( then ) );
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void CoreClient::setLegacyBridgeEnabled( bool enabled )
{
  postChanging( CorePublisher::Domain::Settings, [ enabled ]( Core& core ) { (void)core.setLegacyBridgeEnabled( enabled ); } );
}
#endif

void CoreClient::setDownloadFolder( const QString& folder_path )
{
  postChanging( CorePublisher::Domain::Settings, [ folder_path ]( Core& core ) { (void)core.setDownloadFolder( folder_path ); } );
}

void CoreClient::setBluetoothUsed( bool used )
{
  postChanging( CorePublisher::Domain::Settings, [ used ]( Core& core ) { (void)core.setBluetoothUsed( used ); } );
}

void CoreClient::setUseBonjour( bool enabled )
{
  postChanging( CorePublisher::Domain::Settings, [ enabled ]( Core& core ) { (void)core.setUseBonjour( enabled ); } );
}

void CoreClient::setBluetoothAlwaysOnEnabled( bool enabled )
{
  postChanging( CorePublisher::Domain::Settings, [ enabled ]( Core& core ) { core.setBluetoothAlwaysOnEnabled( enabled ); } );
}

void CoreClient::setBluetoothRecognisedBy( BluetoothRecognisedBy recognised_by )
{
  postChanging( CorePublisher::Domain::Settings, [ recognised_by ]( Core& core ) { core.setBluetoothRecognisedBy( recognised_by ); } );
}

void CoreClient::setHearsPeopleNearbyOverBluetooth( bool hears )
{
  postChanging( CorePublisher::Domain::Settings, [ hears ]( Core& core ) { (void)core.setHearsPeopleNearbyOverBluetooth( hears ); } );
}

void CoreClient::setDeletesSecurely( bool on )
{
  postChanging( CorePublisher::Domain::Settings, [ on ]( Core& core ) { (void)core.setDeletesSecurely( on ); } );
}

void CoreClient::setShowsBusinessesAnnouncements( bool shows )
{
  postChanging( CorePublisher::Domain::Settings, [ shows ]( Core& core ) { (void)core.setShowsBusinessesAnnouncements( shows ); } );
}

void CoreClient::setBeepDistanceOverBluetooth( const QString& word )
{
  postChanging( CorePublisher::Domain::Settings, [ word ]( Core& core ) { (void)core.setBeepDistanceOverBluetooth( word ); } );
}

void CoreClient::setEarlierBeepsOverBluetooth( int beeps )
{
  postChanging( CorePublisher::Domain::Settings, [ beeps ]( Core& core ) { (void)core.setEarlierBeepsOverBluetooth( beeps ); } );
}

void CoreClient::unblockVenue( const QByteArray& venue_key )
{
  postChanging( CorePublisher::Domain::Settings, [ venue_key ]( Core& core ) { (void)core.unblockVenue( venue_key ); } );
}

void CoreClient::setPreferIPv6( bool prefer_ipv6 )
{
  postChanging( CorePublisher::Domain::Settings, [ prefer_ipv6 ]( Core& core ) { (void)core.setPreferIPv6( prefer_ipv6 ); } );
}

void CoreClient::setProfileShareContactsOnly( bool value )
{
  postChanging( CorePublisher::Domain::Settings, [ value ]( Core& core ) { core.setProfileShareContactsOnly( value ); } );
}

void CoreClient::setStatusSharedWithContacts( bool value )
{
  postChanging( CorePublisher::Domain::Settings, [ value ]( Core& core ) { core.setStatusSharedWithContacts( value ); } );
}

void CoreClient::setOwnPresence( PresenceStatus status, qint64 duration_secs )
{
  postChanging( CorePublisher::Domain::Settings, [ status, duration_secs ]( Core& core ) { core.setOwnPresence( status, duration_secs ); } );
}

void CoreClient::setOwnIdle( bool idle )
{
  postChanging( CorePublisher::Domain::Settings, [ idle ]( Core& core ) { core.setOwnIdle( idle ); } );
}

void CoreClient::setAwayAfterMinutes( int minutes )
{
  postChanging( CorePublisher::Domain::Settings, [ minutes ]( Core& core ) { core.setAwayAfterMinutes( minutes ); } );
}

void CoreClient::setAutoAcceptE2EKeyChanges( bool enabled, QObject* context, std::function<void( bool )> then )
{
  askChanging<bool>( CorePublisher::Domain::App, [ enabled ]( Core& core )
  {
    if( enabled == core.autoAcceptsE2EKeyChanges() )
      return false;
    return core.setAutoAcceptE2EKeyChanges( enabled ); // refused while the rc locks it
  }, context, std::move( then ) );
}

void CoreClient::setDropGroupInvitationsFromNonContacts( bool enabled, QObject* context, std::function<void( bool )> then )
{
  askChanging<bool>( CorePublisher::Domain::App, [ enabled ]( Core& core )
  {
    if( enabled == core.dropsGroupInvitationsFromNonContacts() )
      return false;
    core.setDropGroupInvitationsFromNonContacts( enabled );
    return true;
  }, context, std::move( then ) );
}

void CoreClient::setAcceptGroupInvitationsFromContacts( bool enabled, QObject* context, std::function<void( bool )> then )
{
  askChanging<bool>( CorePublisher::Domain::App, [ enabled ]( Core& core )
  {
    if( enabled == core.acceptsGroupInvitationsFromContacts() )
      return false;
    core.setAcceptGroupInvitationsFromContacts( enabled );
    return true;
  }, context, std::move( then ) );
}

void CoreClient::setInactiveUserDays( int days )
{
  postChanging( CorePublisher::Domain::App, [ days ]( Core& core ) { core.setInactiveUserDays( days ); } );
}

void CoreClient::setNotificationsEnabled( bool enabled )
{
  postChanging( CorePublisher::Domain::Settings, [ enabled ]( Core& core ) { core.setNotificationsEnabled( enabled ); } );
}

void CoreClient::setNotificationSoundEnabled( bool enabled )
{
  postChanging( CorePublisher::Domain::Settings, [ enabled ]( Core& core ) { core.setNotificationSoundEnabled( enabled ); } );
}

void CoreClient::setBeepSound( const QString& value )
{
  postChanging( CorePublisher::Domain::Settings, [ value ]( Core& core ) { static_cast<void>( core.setBeepSound( value ) ); } );
}

void CoreClient::setOwnBeepFile( const QString& source_path, QObject* context, std::function<void( bool )> then )
{
  askChanging<bool>( CorePublisher::Domain::Settings, [ source_path ]( Core& core ) { return core.setOwnBeepFile( source_path ); }, context, std::move( then ) );
}

void CoreClient::setNewMessagesBarEnabled( bool enabled )
{
  postChanging( CorePublisher::Domain::Settings, [ enabled ]( Core& core ) { core.setNewMessagesBarEnabled( enabled ); } );
}

void CoreClient::setWindowShownOnMessage( bool shown )
{
  postChanging( CorePublisher::Domain::Settings, [ shown ]( Core& core ) { core.setWindowShownOnMessage( shown ); } );
}

void CoreClient::setWindowAlertEnabled( bool enabled )
{
  postChanging( CorePublisher::Domain::Settings, [ enabled ]( Core& core ) { core.setWindowAlertEnabled( enabled ); } );
}

void CoreClient::setGroupMemberDays( int days )
{
  postChanging( CorePublisher::Domain::App, [ days ]( Core& core ) { core.setGroupMemberDays( days ); } );
}

void CoreClient::setAutoAcceptMaxSizeMiB( int size_mib, QObject* context, std::function<void( bool )> then )
{
  askChanging<bool>( CorePublisher::Domain::App, [ size_mib ]( Core& core )
  {
    const int before = core.autoAcceptMaxSizeMiB();
    core.setAutoAcceptMaxSizeMiB( size_mib );
    return core.autoAcceptMaxSizeMiB() != before;
  }, context, std::move( then ) );
}

void CoreClient::blockUser( VNumber user_id, bool empties_kept_data, bool removes_from_groups )
{
  Core::BlockOptions options;
  options.setFlag( Core::BlockOption::EmptyKeptData, empties_kept_data );
  options.setFlag( Core::BlockOption::RemoveFromGroups, removes_from_groups );
  post( [ user_id, options ]( Core& core ) { core.blockUser( user_id, options ); } );
}

void CoreClient::unblockUser( VNumber user_id )
{
  post( [ user_id ]( Core& core )
  {
    const User user = core.userManager().findUser( user_id );
    if( user.isValid() && !user.isLocal() )
      core.unblockUser( user.privateUuid() );
  } );
}

void CoreClient::acceptUserClockTime( const QDateTime& stated_now, QObject* context, std::function<void( bool )> then )
{
  askChanging<bool>( CorePublisher::Domain::App, [ stated_now ]( Core& core ) { return core.acceptUserClockTime( stated_now ); }, context, std::move( then ) );
}

void CoreClient::confirmSystemClock()
{
  postChanging( CorePublisher::Domain::App, []( Core& core ) { (void)core.confirmSystemClock(); } );
}

void CoreClient::addPresetMessage( const QString& name, const QString& text )
{
  post( [ name, text ]( Core& core ) { reportPresetRefusal( core.presetMessages(), "add", core.presetMessages().add( name, text ) ); } );
}

void CoreClient::updatePresetMessage( VNumber preset_id, const QString& name, const QString& text )
{
  post( [ preset_id, name, text ]( Core& core ) { reportPresetRefusal( core.presetMessages(), "change", core.presetMessages().update( preset_id, name, text ) ); } );
}

void CoreClient::removePresetMessage( VNumber preset_id )
{
  post( [ preset_id ]( Core& core ) { reportPresetRefusal( core.presetMessages(), "remove", core.presetMessages().remove( preset_id ) ); } );
}

void CoreClient::movePresetMessage( VNumber preset_id, int position )
{
  post( [ preset_id, position ]( Core& core ) { reportPresetRefusal( core.presetMessages(), "move", core.presetMessages().move( preset_id, position ) ); } );
}

void CoreClient::sortPresetMessagesByName()
{
  post( []( Core& core ) { (void)core.presetMessages().sortByName(); } );
}

void CoreClient::askStartConsole( const QString& name, const ConsoleServerConfig& config, QObject* context, std::function<void( QString )> then )
{
  CorePublisher* publisher = &m_publisher;
  ask<QString>( [ publisher, name, config ]( Core& )
  {
    CoreServices* p_services = publisher->services();
    if( p_services == nullptr )
      return QStringLiteral( "the console cannot start before the services" );
    QString error;
    ConsoleServerConfig config_with_root = config;
    config_with_root.fileRoot = p_services->consoleFolderSetting().rootForSettingsConsole(); // checked here, on the start's own side, at the start
    if( p_services->startConsoleServer( name, config_with_root, &error ) )
      return QString();
    return error.isEmpty() ? QStringLiteral( "the console did not start" ) : error;
  }, context, std::move( then ) );
}

void CoreClient::askConsoleFolder( QObject* context, std::function<void( ConsoleFolderState )> then )
{
  CorePublisher* publisher = &m_publisher;
  ask<ConsoleFolderState>( [ publisher ]( Core& )
  {
    CoreServices* p_services = publisher->services();
    return p_services != nullptr ? p_services->consoleFolderSetting().state() : ConsoleFolderState();
  }, context, std::move( then ) );
}

void CoreClient::askChooseConsoleFolder( const QString& folder, QObject* context, std::function<void( ConsoleFolderState )> then )
{
  CorePublisher* publisher = &m_publisher;
  ask<ConsoleFolderState>( [ publisher, folder ]( Core& )
  {
    CoreServices* p_services = publisher->services();
    return p_services != nullptr ? p_services->consoleFolderSetting().choose( folder ) : ConsoleFolderState();
  }, context, std::move( then ) );
}

void CoreClient::askForgetConsoleFolder( QObject* context, std::function<void( ConsoleFolderState )> then )
{
  CorePublisher* publisher = &m_publisher;
  ask<ConsoleFolderState>( [ publisher ]( Core& )
  {
    CoreServices* p_services = publisher->services();
    return p_services != nullptr ? p_services->consoleFolderSetting().forget() : ConsoleFolderState();
  }, context, std::move( then ) );
}

void CoreClient::stopConsole()
{
  CorePublisher* publisher = &m_publisher;
  post( [ publisher ]( Core& )
  {
    if( CoreServices* p_services = publisher->services() )
      p_services->stopConsoleServer();
  } );
}

void CoreClient::askSupportFacts( QObject* context, std::function<void( SupportFacts )> then )
{
  ask<SupportFacts>( []( Core& core ) { return SupportFacts::fromCore( core ); }, context, std::move( then ) );
}
