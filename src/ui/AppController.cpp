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

#include "AppController.h"
#include "BootClock.h"
#include "ShownPresence.h"
#include "SmartPasswordProtection.h"
#include "AvatarImagePreparer.h"
#include "BirthDateRules.h"
#include "BluetoothRecognisedByWords.h"
#include "ChatMessagePublicSender.h"
#include "BluetoothSearchProblem.h"
#include "BluetoothTurnedOff.h"

#include "ColorPalette.h"
#include "CoreClient.h"
#include "DatabaseOpenFailureWords.h"
#include "DefaultChatName.h"
#include "DurationText.h"
#include "EffortLevel.h"
#include "LocalUserStore.h"
#include "Log.h"
#include "LogText.h"
#include "NetworkDefaults.h"
#include "NetworkInterfaceFilter.h"
#include "NetworkStartProblemWords.h"
#include "Notification.h"
#include "ProfileSharing.h"
#include "ReleaseFile.h"
#include "SignInFolders.h"
#include "SmartPollRules.h"
#include "SmartStartTab.h"
#include "TextRules.h"

#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QHostAddress>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QPermissions>
#include <QRegularExpression>
#include <QSysInfo>

#include <algorithm>
#include <optional>

namespace
{
/** How often the searching line checks whether the reachable set went quiet, while it is on. */
constexpr int c_searchingLineCheckMsecs = 250;
/** BeeBEEP's first year, what the About screen counts its years from. */
constexpr int c_firstYearOfBeebeep = 2010;

/** The system's page that undoes what the Bluetooth bar says, or none. */
std::optional<SystemSettingsOpener::Page> settingsPageFor( bool refused, BluetoothSearchProblem problem )
{
  if( refused || problem == BluetoothSearchProblem::Permission )
    return SystemSettingsOpener::Page::AppPermissions;
  if( problem == BluetoothSearchProblem::LocationOff )
    return SystemSettingsOpener::Page::Location;
  return std::nullopt;
}
}

AppController::AppController( CoreClient& client, const QLocale& language_locale, QObject* parent )
 : QObject( parent ),
   m_client( client ),
   m_languageLocale( language_locale ),
   m_searchingLine( NetworkDefaults::c_searchIntervalMs ),
   m_bluetoothGate( QBluetoothPermission(), QStringLiteral( "Bluetooth" ), this )
{
  setObjectName( QStringLiteral( "AppController" ) );
  connect( &m_bluetoothGate, &PermissionGate::denied, this, &AppController::onBluetoothDenied );
  // The bar on top follows its three facts.
  connect( this, &AppController::bluetoothRefusalChanged, this, &AppController::bluetoothBarChanged );
  connect( this, &AppController::bluetoothSearchProblemChanged, this, &AppController::bluetoothBarChanged );
  connect( this, &AppController::searchMechanismsChanged, this, &AppController::bluetoothBarChanged );
  // Back in front, maybe from the system's settings: the permission read again.
  if( auto* gui_application = qobject_cast<QGuiApplication*>( QCoreApplication::instance() ) )
  {
    connect( gui_application, &QGuiApplication::applicationStateChanged, this, [ this ]( Qt::ApplicationState state )
    {
      if( state == Qt::ApplicationActive )
      {
        recheckBluetoothPermission();
        m_client.recheckLocalNetwork(); // Local Network allowed in System Settings: seen now, not at the next pause
      }
    } );
  }
  // Read, never asked: always-on Bluetooth waits for a person's tap to ask (a search, or allowBluetooth()).
  setBluetoothAllowed( m_bluetoothGate.status() == PermissionGate::Status::Granted );

  // The banner's bar of a search BeeBEEP started by itself (SmartSearchingLine):
  // on from the start, and again at each trigger below.
  m_uiClock.start();
  m_searchingLineTimer.setInterval( c_searchingLineCheckMsecs );
  connect( &m_searchingLineTimer, &QTimer::timeout, this, &AppController::evaluateSearchingLine );
  startSearchingLine();
  connect( &m_client, &CoreClient::localListenPortChanged, this, &AppController::startSearchingLine );
  // The tab a cold start opens on: from what is stored, once it has landed -- said by the signal, or already in the
  // state this client got at its attach when the database opened first (then no relay ever carries the signal).
  connect( &m_client, &CoreClient::savedDataLoaded, this, [ this ]()
  {
    m_savedDataLoaded = true;
    decideStartTab();
  } );
  // The 5.x archives' list is read after the saved data is announced: the tab waits for both.
  connect( &m_client, &CoreClient::chatArchivesChanged, this, &AppController::decideStartTab );
  decideStartTab();
  connect( &m_client, &CoreClient::onlineStateChanged, this, [ this ]( bool is_online )
  {
    if( is_online )
      startSearchingLine();
  } );
  connect( &m_client, &CoreClient::joinedNetworksChanged, this, &AppController::startSearchingLine );
  connect( &m_client, &CoreClient::connectionProblemsChanged, this, &AppController::connectionProblemsChanged );
  connect( &m_client, &CoreClient::localNetworkUnreachableChanged, this, &AppController::localNetworkBarChanged );
  connect( &m_client, &CoreClient::legacyOwnProfileSeen, this, &AppController::legacyOwnProfileSeenChanged );
  connect( &m_client, &CoreClient::defaultChatSendingChanged, this, &AppController::defaultChatSendingChanged );
  connect( &m_client, &CoreClient::maxDefaultChatTextBytesChanged, this, &AppController::maxDefaultChatBytesChanged );
  connect( &m_client, &CoreClient::defaultChatReachChanged, this, &AppController::defaultChatReachChanged );
  connect( &m_client, &CoreClient::chatMutedChanged, this, &AppController::chatMutedChanged );
  connect( &m_client, &CoreClient::chatArchivedChanged, this, &AppController::chatArchivedChanged );
  connect( &m_client, &CoreClient::keepaliveConfigChanged, this, &AppController::effortLevelChanged );
  connect( &m_client, &CoreClient::bonjourEnabledChanged, this, &AppController::bonjourChanged );
  connect( &m_client, &CoreClient::bluetoothAlwaysOnSettingsChanged, this, &AppController::bluetoothAlwaysOnSettingsChanged );
  connect( &m_client, &CoreClient::secureDeleteChanged, this, &AppController::secureDeleteChanged );
  connect( &m_client, &CoreClient::downloadFolderChanged, this, &AppController::downloadFolderChanged );
  connect( &m_client, &CoreClient::preferIPv6Changed, this, &AppController::preferIPv6Changed );
  connect( &m_client, &CoreClient::minimumPasswordProtectionChanged, this, &AppController::networkPasswordSettingsChanged );
  connect( &m_client, &CoreClient::shareModesChanged, this, &AppController::shareModesChanged );
  connect( &m_client, &CoreClient::ownPresenceStatusChanged, this, &AppController::ownPresenceChanged );
  connect( &m_client, &CoreClient::awayAfterMinutesChanged, this, &AppController::awayAfterMinutesChanged );
  connect( &m_client, &CoreClient::inactiveUserDaysChanged, this, &AppController::inactiveUserDaysChanged );
  connect( &m_client, &CoreClient::groupMemberDaysChanged, this, &AppController::groupMemberDaysChanged );
  // One notice per sweep, never one per person: hidden or erased, they left the lists.
  connect( &m_client, &CoreClient::inactiveUsersSwept, this, [ this ]( const QList<VNumber>& hidden_ids, const QList<VNumber>& erased_ids, int days )
  {
    const int removed = static_cast<int>( hidden_ids.size() + erased_ids.size() );
    //: %1 is the number of days, always a large number.
    emit inactiveUsersRemovedNotice( tr( "%n contact(s) not seen for %1 days were removed", "", removed ).arg( days ) );
  } );

  connect( &m_client, &CoreClient::userUpdated, this, [ this ]( VNumber user_id )
  {
    if( user_id == ID_LOCAL_USER )
      emit localIdentityChanged();
  } );
  // After a hold the profile and reach signals were dropped: the local identity is read again once, the room's reach and bytes if they moved.
  connect( &m_client, &CoreClient::pictureApplied, this, [ this ]( const CoreState& previous )
  {
    emit localIdentityChanged();
    if( previous.app().maxDefaultChatTextBytes() != m_client.state().app().maxDefaultChatTextBytes() )
      emit maxDefaultChatBytesChanged();
    if( previous.app().defaultChatReach() != m_client.state().app().defaultChatReach() )
      emit defaultChatReachChanged();
  } );

  connect( &m_client, &CoreClient::onlineStateChanged, this, &AppController::onlineStateChanged );

  connect( &m_client, &CoreClient::searchCompleted, this, [ this ]()
  {
    emit isSearchingChanged();
    if( !m_searchingLine.stop() )
      return;
    m_searchingLineTimer.stop();
    emit searchingForPeersChanged();
  } );
  connect( &m_client, &CoreClient::bluetoothSearchProblemChanged, this, &AppController::bluetoothSearchProblemChanged );
  // Whoever asked -- a button, a pull, the app back in front, the console -- the line says it.
  connect( &m_client, &CoreClient::searchStarted, this, [ this ]()
  {
    emit isSearchingChanged();
    startSearchingLine();
  } );
  connect( &m_client, &CoreClient::searchMechanismsChanged, this, &AppController::searchMechanismsChanged );
  connect( &m_client, &CoreClient::localListenPortChanged, this, &AppController::localListenPortChanged );

  connect( &m_client, &CoreClient::notificationRaised, this, [ this ]( const Notification& notification )
  {
    emit notificationReceived( notification.text().translated() ); // the interface's edge: English in the log and on the console
  } );

  connect( &m_client, &CoreClient::databaseAvailabilityChanged, this, &AppController::databaseAvailabilityChanged );
  connect( &m_client, &CoreClient::databaseRetryRefused, this, &AppController::databaseRetryRefused );
  connect( &m_client, &CoreClient::databaseNewKeysSetAside, this, &AppController::newKeysSetAside );
  connect( &m_client, &CoreClient::identityAvailabilityChanged, this, &AppController::identityAvailabilityChanged );
  connect( &m_client, &CoreClient::dataFolderAccessChanged, this, &AppController::dataFolderAccessChanged );
  connect( &m_client, &CoreClient::settingsFileAccessChanged, this, &AppController::settingsFileAccessChanged );
  connect( &m_client, &CoreClient::setAsideEntriesChanged, this, &AppController::archiveEntriesChanged );
  connect( &m_client, &CoreClient::networkStartProblemChanged, this, &AppController::networkStartProblemChanged );
  connect( &m_client, &CoreClient::lowDiskSpaceChanged, this, &AppController::lowDiskSpaceChanged );
  connect( &m_client, &CoreClient::cacheAvailabilityChanged, this, &AppController::cacheAvailabilityChanged );
  connect( &m_client, &CoreClient::newerVersionChanged, this, &AppController::newerVersionChanged );
  connect( &m_client, &CoreClient::separateIdentityReady, this, [ this ]( bool ready )
  {
    if( ready )
      emit restartRequested();
    else
      qCWarning( lcUi ) << qPrintable( objectName() ) << "a separate identity could not be made: the secret store refused -- nothing changed";
  } );
  // Core keeps the fact and its rule (another key wins over a copy): read at construction, since an installation
  // seen before this client attached is never told again, and again on each change.
  connect( &m_client, &CoreClient::identityInUseChanged, this, [ this ]()
  {
    readIdentityInUse();
    emit identityInUseChanged();
  } );
  readIdentityInUse();
  connect( &m_client, &CoreClient::clockStateChanged, this, &AppController::clockStateChanged );
  connect( &m_client, &CoreClient::legacyBridgeEnabledChanged, this, &AppController::legacyBridgeEnabledChanged );
}

VNumber AppController::localUserId() const noexcept
{
  return ID_LOCAL_USER;
}

QString AppController::localDisplayName() const
{
  return m_client.state().users().localUser().profile().displayName();
}

QString AppController::localColorHex() const
{
  return m_client.state().users().localUser().profile().color();
}

QString AppController::localFirstName() const
{
  return m_client.state().users().localUser().profile().firstName();
}

QString AppController::localLastName() const
{
  return m_client.state().users().localUser().profile().lastName();
}

QString AppController::localEmail() const
{
  return m_client.state().users().localUser().profile().email();
}

QString AppController::localPhoneNumber() const
{
  return m_client.state().users().localUser().profile().phoneNumber();
}

QString AppController::localLocation() const
{
  return m_client.state().users().localUser().profile().location();
}

QString AppController::localInfo() const
{
  return m_client.state().users().localUser().profile().info();
}

QString AppController::localBirthDate() const
{
  return BirthDateRules::toIsoText( m_client.state().users().localUser().profile().birthDate() );
}

bool AppController::localParticipatesInDefaultChat() const
{
  return m_client.state().users().localUser().preferences().participatesInDefaultChat();
}

bool AppController::localAcceptsFileTransfers() const
{
  return m_client.state().users().localUser().preferences().acceptsFileTransfers();
}

bool AppController::localAcceptsVoiceMessages() const
{
  return m_client.state().users().localUser().preferences().acceptsVoiceMessages();
}

bool AppController::isVoiceMessagesLocked() const
{
  return m_client.state().settings().isVoiceMessagesLocked();
}

bool AppController::mayRecordVoiceMessages() const
{
  return m_client.state().settings().mayRecordVoiceMessages();
}

bool AppController::mayBeepSend() const
{
  return m_client.state().settings().mayBeepSend();
}

bool AppController::isDisplayNameLocked() const
{
  return m_client.state().settings().isDisplayNameLocked();
}

QString AppController::displayNameSource() const
{
  return m_client.state().settings().displayNameSource();
}

QString AppController::fullNameOrder() const
{
  return m_client.state().settings().fullNameOrder();
}

QString AppController::localRelayMode() const
{
  return UserPreferences::relayModeToString( m_client.state().users().localUser().preferences().relayMode() );
}

QString AppController::defaultRelayMode() const
{
  return UserPreferences::relayModeToString( LocalUserStore::defaultLocalRelayMode() );
}

qint64 AppController::localAvatarVersion() const
{
  const QDateTime& last_modified = m_client.state().users().localUser().avatar().lastModified();
  return last_modified.isValid() ? last_modified.toMSecsSinceEpoch() : 0;
}

bool AppController::isLocalAvatarSet() const
{
  return m_client.state().users().localUser().avatar().avatar().isValid();
}

bool AppController::localProfileConfigured() const
{
  return m_client.state().settings().isLocalProfileConfigured();
}

bool AppController::isOnline() const
{
  return m_client.state().app().isOnline();
}

QStringList AppController::availableColors() const
{
  return ColorPalette::all();
}

QStringList AppController::swatchColors() const
{
  return ColorPalette::swatches();
}

bool AppController::isSearching() const
{
  return m_client.state().app().isSearching();
}

bool AppController::searchByNetwork() const
{
  return m_client.state().settings().searchMechanisms().network;
}

void AppController::setSearchByNetwork( bool enabled )
{
  m_client.setSearchByNetwork( enabled );
}

bool AppController::searchByBluetooth() const
{
  return m_client.state().settings().searchMechanisms().bluetooth;
}

void AppController::setSearchByBluetooth( bool enabled )
{
  m_client.setSearchByBluetooth( enabled );
}

QString AppController::bluetoothRefusal() const
{
  return m_bluetoothRefusal;
}

void AppController::setBluetoothRefusal( const QString& text )
{
  if( m_bluetoothRefusal == text )
    return;
  m_bluetoothRefusal = text;
  emit bluetoothRefusalChanged();
}

QString AppController::bluetoothDeniedText()
{
#if defined( Q_OS_ANDROID )
  // Below Android 12 (API 31) there is no "Nearby devices" permission: Bluetooth search asks for the location.
  if( QNativeInterface::QAndroidApplication::sdkVersion() < 31 )
  {
    //: The operating system's own words: use what that system shows in this language. Android 9 to 11, where Bluetooth search needs the location permission.
    return tr( "BeeBEEP may not use Bluetooth: allow it in Settings, Apps, BeeBEEP, Permissions, Location" );
  }
  //: The operating system's own words: use what that system shows in this language.
  return tr( "BeeBEEP may not use Bluetooth: allow it in Settings, Apps, BeeBEEP, Permissions, Nearby devices" );
#elif defined( Q_OS_IOS )
  //: The operating system's own words: use what that system shows in this language.
  return tr( "BeeBEEP may not use Bluetooth: allow it in Settings, BeeBEEP, Bluetooth" );
#elif defined( Q_OS_MACOS )
  //: The operating system's own words: use what that system shows in this language.
  return tr( "BeeBEEP may not use Bluetooth: allow it in System Settings, Privacy & Security, Bluetooth" );
#else
  //: The operating system's own words: use what that system shows in this language.
  return tr( "BeeBEEP may not use Bluetooth: allow it in the system's settings" );
#endif
}

QString AppController::bluetoothSearchProblem() const
{
  switch( m_client.state().app().bluetoothSearchProblem() )
  {
  case BluetoothSearchProblem::PasswordKeys:
    return tr( "Bluetooth is not used: the encryption library failed while applying the network password. Restart BeeBEEP." );
  case BluetoothSearchProblem::PasswordKeysMemory:
    return tr( "Bluetooth is not used yet: there is not enough free memory to apply the network password." );
  case BluetoothSearchProblem::PasswordUnreadable:
    return tr( "Bluetooth is not used: BeeBEEP could not read the network password from the keyring." );
  case BluetoothSearchProblem::PasswordMissing:
    return tr( "Bluetooth is not used: the network password is not stored on this device." );
  case BluetoothSearchProblem::PoweredOff:
    return tr( "Bluetooth is off: turn it on and search again" );
  case BluetoothSearchProblem::NoAdapter:
    return tr( "This device has no Bluetooth BeeBEEP can search with" );
  case BluetoothSearchProblem::LocationOff:
    return tr( "This device searches with Bluetooth only while Location is on: turn it on and search again" );
  case BluetoothSearchProblem::Permission:
    return bluetoothDeniedText();
  case BluetoothSearchProblem::Refused:
    return tr( "Bluetooth did not start: search again, or turn Bluetooth off and on" );
  case BluetoothSearchProblem::TurnedOff:
  case BluetoothSearchProblem::TurnedOffByAdministrator:
  case BluetoothSearchProblem::TurnedOffByPerson:
    return bluetoothSearchTurnedOffNote();
  case BluetoothSearchProblem::None:
  case BluetoothSearchProblem::NumBluetoothSearchProblems:
    break;
  }
  return QString();
}

QString AppController::bluetoothTurnedOffNote() const
{
  if( isBluetoothTurnedOffByAdministrator() )
    //: Under each option about Bluetooth on a computer whose administrator turned it off for BeeBEEP; on a page it also stands alone, over the options it is about. As "Turned off by your administrator.", with Bluetooth named.
    return tr( "Bluetooth is turned off by your administrator." );
  if( m_client.state().app().bluetoothSearchProblem() == BluetoothSearchProblem::TurnedOffByPerson )
    //: Under each option about Bluetooth once the person has turned off "Use Bluetooth"; on the Privacy page it also stands alone, over the options it is about. Settings > Network is the page of that switch.
    return tr( "Bluetooth is turned off in Settings > Network." );
  if( m_client.state().app().bluetoothSearchProblem() != BluetoothSearchProblem::TurnedOff )
    return QString();
  //: Under each option about Bluetooth, which cannot be turned on there: a later version of BeeBEEP for Windows will use Bluetooth again.
  return tr( "For now Bluetooth is turned off in BeeBEEP for Windows." );
}

QString AppController::bluetoothSearchTurnedOffNote() const
{
  if( m_client.state().app().bluetoothSearchProblem() == BluetoothSearchProblem::TurnedOffByPerson )
    //: Under the search's "Bluetooth" switch, which cannot be used then: the person has turned off "Use Bluetooth", in Settings > Network.
    return tr( "You cannot search over Bluetooth: it is turned off in Settings > Network." );
  return bluetoothTurnedOffNote();
}

bool AppController::usesBluetooth() const
{
  return !BluetoothTurnedOff::isReason( m_client.state().app().bluetoothSearchProblem() );
}

QString AppController::bluetoothUseHeldNote() const
{
  return m_client.state().app().bluetoothSearchProblem() == BluetoothSearchProblem::TurnedOffByPerson ? QString() : bluetoothTurnedOffNote();
}

bool AppController::isBluetoothTurnedOffByAdministrator() const
{
  return m_client.state().app().bluetoothSearchProblem() == BluetoothSearchProblem::TurnedOffByAdministrator;
}

bool AppController::isBluetoothSearchProblemWarning() const
{
  switch( m_client.state().app().bluetoothSearchProblem() )
  {
  case BluetoothSearchProblem::PasswordKeys:
  case BluetoothSearchProblem::PasswordKeysMemory:
  case BluetoothSearchProblem::PasswordUnreadable:
  case BluetoothSearchProblem::PasswordMissing:
    return true; // the network password's: no Bluetooth until it is solved
  default:
    return false;
  }
}

bool AppController::isBluetoothBarShown() const
{
  if( !m_client.state().settings().searchMechanisms().bluetooth )
    return false;
  if( !m_bluetoothRefusal.isEmpty() )
    return true;
  const BluetoothSearchProblem problem = m_client.state().app().bluetoothSearchProblem();
  return problem != BluetoothSearchProblem::None && problem != BluetoothSearchProblem::NoAdapter && !BluetoothTurnedOff::isReason( problem );
}

QString AppController::bluetoothBarText() const
{
  if( !isBluetoothBarShown() )
    return QString();
  if( !m_bluetoothRefusal.isEmpty() )
    return tr( "Bluetooth not allowed: nearby users cannot be found" );
  switch( m_client.state().app().bluetoothSearchProblem() )
  {
  case BluetoothSearchProblem::PasswordKeys:
    return tr( "Bluetooth is not used: the encryption library failed while applying the network password" );
  case BluetoothSearchProblem::PasswordKeysMemory:
    return tr( "Bluetooth is not used yet: there is not enough free memory to apply the network password" );
  case BluetoothSearchProblem::PasswordUnreadable:
    return tr( "Bluetooth is not used: BeeBEEP could not read the network password from the keyring" );
  case BluetoothSearchProblem::PasswordMissing:
    return tr( "Bluetooth is not used: the network password is not stored on this device" );
  case BluetoothSearchProblem::PoweredOff:
    return tr( "Bluetooth is off: nearby users cannot be found" );
  case BluetoothSearchProblem::LocationOff:
    //: The operating system's own words: use what that system shows in this language.
    return tr( "Location is off: nearby users cannot be found over Bluetooth" );
  case BluetoothSearchProblem::Permission:
    return tr( "Bluetooth not allowed: nearby users cannot be found" );
  case BluetoothSearchProblem::Refused:
    return tr( "Bluetooth did not start: nearby users cannot be found" );
  case BluetoothSearchProblem::None:
  case BluetoothSearchProblem::NoAdapter:
  case BluetoothSearchProblem::TurnedOff:
  case BluetoothSearchProblem::TurnedOffByAdministrator:
  case BluetoothSearchProblem::TurnedOffByPerson:
  case BluetoothSearchProblem::NumBluetoothSearchProblems:
    break;
  }
  return QString();
}

bool AppController::bluetoothBarOpensSettings() const
{
  if( !isBluetoothBarShown() )
    return false;
  const std::optional<SystemSettingsOpener::Page> page = settingsPageFor( !m_bluetoothRefusal.isEmpty(), m_client.state().app().bluetoothSearchProblem() );
  return page.has_value() && m_canOpenSettings( *page );
}

void AppController::openBluetoothSettings()
{
  const std::optional<SystemSettingsOpener::Page> page = settingsPageFor( !m_bluetoothRefusal.isEmpty(), m_client.state().app().bluetoothSearchProblem() );
  if( page.has_value() && !m_openSettings( *page ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not open the system's settings for Bluetooth";
}

bool AppController::bluetoothBarTurnsOn() const
{
  return isBluetoothBarShown() && m_bluetoothRefusal.isEmpty()
         && m_client.state().app().bluetoothSearchProblem() == BluetoothSearchProblem::PoweredOff
         && m_canOpenSettings( SystemSettingsOpener::Page::BluetoothEnable );
}

void AppController::turnOnBluetooth()
{
  if( !m_openSettings( SystemSettingsOpener::Page::BluetoothEnable ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not ask the system to turn Bluetooth on";
}

bool AppController::bluetoothBarTriesAgain() const
{
  return isBluetoothBarShown() && m_bluetoothRefusal.isEmpty()
         && m_client.state().app().bluetoothSearchProblem() == BluetoothSearchProblem::Refused;
}

void AppController::tryBluetoothAgain()
{
  qCDebug( lcUi ) << qPrintable( objectName() ) << "Bluetooth tried again from the bar";
  searchUsersAgain();
}

bool AppController::isLegacyOwnProfileSeen() const
{
  return m_client.state().app().isLegacyOwnProfileSeen();
}

bool AppController::isLocalNetworkBarShown() const
{
  return m_client.state().app().isLocalNetworkUnreachable() && m_canOpenSettings( SystemSettingsOpener::Page::LocalNetwork );
}

void AppController::openLocalNetworkSettings()
{
  if( !m_openSettings( SystemSettingsOpener::Page::LocalNetwork ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not open the system's settings for the local network";
}

void AppController::setSettingsOpener( std::function<bool( SystemSettingsOpener::Page )> can_open, std::function<bool( SystemSettingsOpener::Page )> open )
{
  m_canOpenSettings = std::move( can_open );
  m_openSettings = std::move( open );
  emit bluetoothBarChanged();
  emit localNetworkBarChanged();
}

void AppController::recheckBluetoothPermission()
{
  setBluetoothAllowed( m_bluetoothGate.status() == PermissionGate::Status::Granted );
  if( !m_bluetoothRefusal.isEmpty() && m_bluetoothGate.status() == PermissionGate::Status::Granted )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "Bluetooth is allowed now";
    setBluetoothRefusal( QString() );
  }
}

bool AppController::searchByMulticast() const
{
  return m_client.state().settings().searchMechanisms().multicast;
}

void AppController::setSearchByMulticast( bool enabled )
{
  m_client.setSearchByMulticast( enabled );
}

bool AppController::isSearchingForPeers() const noexcept
{
  return m_searchingLine.isOn();
}

bool AppController::hasConnectionProblems() const
{
  return !m_client.state().app().connectionProblemInterfaces().isEmpty();
}

bool AppController::isDefaultChatSendingAllowed() const noexcept
{
  return m_client.state().app().isDefaultChatSendingAllowed();
}

QString AppController::defaultChatTitle()
{
  return DefaultChatName::title();
}

QString AppController::defaultChatTitleWithAudience()
{
  return DefaultChatName::titleWithAudience();
}

int AppController::defaultChatReach() const
{
  return m_client.state().app().defaultChatReach();
}

int AppController::maxDefaultChatBytes() const noexcept
{
  return m_client.state().app().maxDefaultChatTextBytes();
}

int AppController::utf8Size( const QString& text ) const
{
  return TextRules::utf8Size( text );
}

int AppController::defaultChatSendPauseMsecs() const
{
  return m_client.state().app().defaultChatConfig().paceIntervalMsecs;
}

QString AppController::effortLevel() const
{
  return EffortLevels::toString( m_client.state().app().keepaliveConfig().effortLevel );
}

bool AppController::isEffortLevelManaged() const
{
  const KeepaliveConfig& config = m_client.state().app().keepaliveConfig();
  return config.budgetPacketsPerSecond != EffortLevels::keepaliveBudgetFor( config.effortLevel )
         || config.connectionBudget != EffortLevels::connectionBudgetFor( config.effortLevel );
}

void AppController::setEffortLevel( const QString& level )
{
  if( isEffortLevelManaged() )
    return;
  bool ok = false;
  const EffortLevel effort_level = EffortLevels::fromString( level, &ok );
  if( ok )
    m_client.setEffortLevel( effort_level );
}

void AppController::decideStartTab()
{
  if( !m_startTab.isEmpty() )
    return; // once in a run
  if( !( m_savedDataLoaded || m_client.state().app().savedDataLoaded() ) || !m_client.state().app().chatArchivesLoaded() )
    return; // both facts stored, or a start would open on Users a moment before its history is read

  const QSet<VNumber> chat_ids = m_client.state().chats().chatIdsWithMessages();
  const bool has_conversation = std::ranges::any_of( chat_ids, []( VNumber chat_id ) { return chat_id != ID_DEFAULT_CHAT; } );
  const bool has_history_from_5x = !m_client.state().app().chatArchives().isEmpty(); // what the Archive row shows
  m_startTab = SmartStartTab::choose( has_conversation, has_history_from_5x );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "a cold start opens on" << m_startTab
                  << "-- a conversation beyond BEEP:" << has_conversation << "5.x history:" << has_history_from_5x;
  emit startTabChanged();
}

void AppController::startSearchingLine()
{
  if( m_searchingLine.start( m_uiClock.elapsed() ) )
    emit searchingForPeersChanged();
  m_searchingLineTimer.start();
}

void AppController::evaluateSearchingLine()
{
  // A search still running is not quiet: with Bluetooth it outlasts the
  // line's minimum, and the line says searching while the button does.
  const bool quiet = !m_client.state().app().isSearching() && m_client.state().app().isReachablePeerSetQuiet();
  if( !m_searchingLine.evaluate( m_uiClock.elapsed(), quiet ) )
    return;
  m_searchingLineTimer.stop();
  emit searchingForPeersChanged();
}

int AppController::localListenPort() const
{
  return static_cast<int>( m_client.state().app().localListenPort() );
}

bool AppController::localUseNetworkPassword() const
{
  return m_client.state().settings().useNetworkPassword();
}

int AppController::minimumPasswordProtection() const
{
  return m_client.state().settings().minimumPasswordProtection();
}

bool AppController::isNetworkPasswordFromAdministrator() const
{
  return m_client.state().settings().isNetworkPasswordOverridden();
}

int AppController::passwordProtection( const QString& password ) const
{
  return static_cast<int>( SmartPasswordProtection::assess( password.trimmed() ) );
}

void AppController::requestNetworkPassword()
{
  m_client.askNetworkPassword( this, [ this ]( const QByteArray& password ) { emit networkPasswordAnswered( QString::fromUtf8( password ) ); } );
}

bool AppController::localPanicModeEnabled() const
{
  return m_client.state().settings().panicModeEnabled();
}

bool AppController::autoAcceptKeyChanges() const
{
  return m_client.state().app().autoAcceptsE2EKeyChanges();
}

bool AppController::isAutoAcceptKeyChangesLocked() const
{
  return m_client.state().app().isAutoAcceptKeyChangesLocked();
}

bool AppController::dropGroupInvitationsFromNonContacts() const
{
  return m_client.state().app().dropsGroupInvitationsFromNonContacts();
}

bool AppController::acceptGroupInvitationsFromContacts() const
{
  return m_client.state().app().acceptsGroupInvitationsFromContacts();
}

int AppController::inactiveUserDays() const
{
  return m_client.state().app().inactiveUserDays();
}

int AppController::defaultInactiveUserDays() noexcept
{
  return CoreStateApp::defaultInactiveUserDays();
}

int AppController::maxInactiveUserDays() noexcept
{
  return CoreStateApp::maxInactiveUserDays();
}

int AppController::groupMemberDays() const
{
  return m_client.state().app().groupMemberDays();
}

int AppController::defaultGroupMemberDays() noexcept
{
  return CoreStateApp::defaultGroupMemberDays();
}

int AppController::autoAcceptMaxSizeMiB() const
{
  return m_client.state().app().autoAcceptMaxSizeMiB();
}

int AppController::defaultAutoAcceptMaxSizeMiB() noexcept
{
  return CoreStateApp::defaultAutoAcceptMaxSizeMiB();
}

bool AppController::profileShareContactsOnly() const
{
  return m_client.state().settings().isProfileShareContactsOnly();
}

bool AppController::statusSharedWithContacts() const
{
  return m_client.state().settings().isStatusSharedWithContacts();
}

QString AppController::ownPresence() const
{
  return ShownPresence::keyOf( m_client.state().settings().ownPresenceStatus() );
}

QDateTime AppController::ownBusyEndsAt() const
{
  const QDateTime& end = m_client.state().settings().ownBusyEndsAtUtc();
  return end.isValid() ? end.toLocalTime() : QDateTime();
}

QList<int> AppController::busyHoursChoices()
{
  return { 1, 2, 4, 8 };
}

int AppController::awayAfterMinutes() const
{
  return m_client.state().settings().awayAfterMinutes();
}

QList<int> AppController::awayAfterMinutesChoices() const
{
  QList<int> choices = { 5, 10, 15, 30 };
  const int current = awayAfterMinutes();
  if( current > 0 && !choices.contains( current ) )
  {
    choices.append( current );
    std::ranges::sort( choices );
  }
  choices.prepend( 0 );
  return choices;
}

bool AppController::awayByItself()
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return false;
#else
  return true;
#endif
}

QStringList AppController::contactsOnlyProfileFields()
{
  return ProfileSharing::contactsOnlyFields();
}

int AppController::maxFirstNameLength() noexcept { return TextRules::c_maxFirstNameLength; }
int AppController::maxLastNameLength() noexcept { return TextRules::c_maxLastNameLength; }
int AppController::maxEmailLength() noexcept { return TextRules::c_maxEmailLength; }
int AppController::maxPhoneNumberLength() noexcept { return TextRules::c_maxPhoneNumberLength; }
int AppController::maxLocationLength() noexcept { return TextRules::c_maxLocationLength; }
int AppController::maxInfoLength() noexcept { return TextRules::c_maxInfoLength; }
int AppController::maxChatTextLength() noexcept { return TextRules::c_maxChatTextLength; }
int AppController::pollMaxQuestionLength() noexcept { return SmartPollRules::c_maxQuestionLength; }
int AppController::pollMaxAnswerLength() noexcept { return SmartPollRules::c_maxAnswerLength; }
int AppController::pollMinAnswers() noexcept { return SmartPollRules::c_minAnswers; }
int AppController::pollMaxAnswers() noexcept { return SmartPollRules::c_maxAnswers; }
QString AppController::earliestBirthDate() { return BirthDateRules::toIsoText( QDate( BirthDateRules::c_earliestYear, 1, 1 ) ); }

int AppController::yearsOfBeebeep() const
{
  const QDateTime build_floor = m_client.state().app().clockBuildFloor();
  return build_floor.isValid() ? qMax( 0, build_floor.date().year() - c_firstYearOfBeebeep ) : 0;
}

QString AppController::nameProblem( const QString& name ) const
{
  switch( TextRules::validateName( name ) )
  {
  case TextRules::NameProblem::Empty:
    return tr( "The name can't be empty." );
  case TextRules::NameProblem::FirstCharacterNotLetterOrDigit:
    return tr( "The name must start with a letter or a digit." );
  case TextRules::NameProblem::TooLong:
    return tr( "The name can be at most %n characters long.", "", TextRules::c_maxNameLength );
  case TextRules::NameProblem::TooManyBytes:
    return tr( "The name is too long: use fewer emoji or special characters." );
  case TextRules::NameProblem::None:
  default:
    return QString();
  }
}

QString AppController::today() const
{
  return BirthDateRules::toIsoText( m_client.state().app().clockNow().date() );
}

QString AppController::birthDateText( const QString& iso_date ) const
{
  return birthDateText( iso_date, m_languageLocale );
}

QString AppController::compactDuration( qint64 msecs ) const
{
  return DurationText::compact( msecs );
}

qint64 AppController::bootMsecs() const noexcept
{
  return BootClock::msecs();
}

QString AppController::clockDuration( qint64 msecs ) const
{
  return DurationText::clock( msecs );
}

QString AppController::birthDateText( const QString& iso_date, const QLocale& locale )
{
  const QDate date = BirthDateRules::fromIsoText( iso_date );
  if( !date.isValid() )
    return QString();

  // "dddd" and "ddd" are the weekday's name; "d" and "dd" the day stay.
  QString format = locale.dateFormat( QLocale::LongFormat );
  format.remove( QRegularExpression( QStringLiteral( "d{3,}" ) ) );
  format = format.trimmed();
  while( format.startsWith( QLatin1Char( ',' ) ) )
    format = format.mid( 1 ).trimmed();
  while( format.endsWith( QLatin1Char( ',' ) ) )
    format.chop( 1 );
  return locale.toString( date, format.trimmed() );
}

bool AppController::isDatabaseUnavailable() const
{
  return m_client.state().app().isDatabaseUnavailable();
}

bool AppController::isDatabaseWrongPassword() const
{
  return m_client.state().app().isDatabaseWrongPassword();
}

QString AppController::databaseOpenFailure() const
{
  const DatabaseOpenFailure failure = m_client.state().app().databaseOpenFailure();
  return failure == DatabaseOpenFailure::None ? QString() : DatabaseOpenFailureWords::failureWord( failure );
}

QString AppController::downloadPage() const
{
  const QString page = newerVersionPage();
  return page.isEmpty() ? QString::fromLatin1( ReleaseFile::c_defaultPage ) : page;
}

bool AppController::isDatabasePasswordUnsaved() const
{
  return m_client.state().app().isDatabasePasswordUnsavedInKeyring();
}

bool AppController::isDatabasePasswordUnreadable() const
{
  return m_client.state().app().isDatabasePasswordUnreadableInKeyring();
}

bool AppController::isIdentityUnavailable() const
{
  return m_client.state().app().isIdentityUnavailable();
}

bool AppController::isDataFolderUnwritable() const
{
  return m_client.state().app().isDataFolderUnwritable();
}

bool AppController::isSettingsFileUnwritable() const
{
  return m_client.state().app().isSettingsFileUnwritable();
}

QString AppController::settingsFile() const
{
  return QDir::toNativeSeparators( m_client.state().app().settingsFileChecked() );
}

QVariantList AppController::archiveEntries() const
{
  static const QStringList c_reasonKeys = { QStringLiteral( "newKeys" ), QStringLiteral( "startFresh" ), QStringLiteral( "restore" ), QStringLiteral( "secretsUnreadable" ) };
  QVariantList entries;
  for( const SetAsideEntry& entry : m_client.state().app().setAsideEntries() )
  {
    const int reason = static_cast<int>( entry.reason );
    entries.append( QVariantMap{ { QStringLiteral( "name" ), entry.name },
                                 { QStringLiteral( "when" ), entry.when },
                                 { QStringLiteral( "reason" ), reason >= 0 && reason < c_reasonKeys.size() ? c_reasonKeys.at( reason ) : QString() },
                                 { QStringLiteral( "bytes" ), entry.bytes } } );
  }
  return entries;
}

void AppController::deleteArchiveEntry( const QString& name )
{
  m_client.deleteSetAside( name );
}

QString AppController::networkStartProblem() const
{
  const NetworkStartProblem problem = m_client.state().app().networkStartProblem();
  return problem == NetworkStartProblem::None ? QString() : NetworkStartProblemWords::problemWord( problem );
}

int AppController::networkStartProblemPort() const
{
  return m_client.state().app().networkStartProblemPort();
}

QString AppController::dataFolder() const
{
  return QDir::toNativeSeparators( m_client.state().app().dataFolderChecked() );
}

bool AppController::isLowDiskOwnMessagesLost() const
{
  return m_client.state().app().isLowDiskOwnMessagesLost();
}

bool AppController::isLowDiskSpace() const
{
  return m_client.state().app().isLowDiskSpace();
}

bool AppController::isCacheUnavailable() const
{
  return m_client.state().app().isCacheUnavailable();
}

bool AppController::separateIdentityOfferedOn( const QString& os ) noexcept
{
  return os != QLatin1String( "ios" );
}

bool AppController::isSeparateIdentityOffered() noexcept
{
  return separateIdentityOfferedOn( QSysInfo::productType() );
}

void AppController::useSeparateIdentity()
{
  m_client.useSeparateIdentity();
}

void AppController::readIdentityInUse()
{
  m_identityInUsePlace = m_client.state().app().identityInUsePlace();
  m_isIdentityInUseCopy = m_client.state().app().isIdentityInUseCopy();
}

bool AppController::clockLooksWrong() const
{
  return m_client.state().app().clockLooksWrong();
}

QString AppController::clockFloor() const
{
  return ClockGuard::floorToString( m_client.state().app().clockViolatedFloor() );
}

QString AppController::clockSystemDateText() const
{
  return birthDateText( BirthDateRules::toIsoText( m_client.state().app().clockSystemNow().toLocalTime().date() ) );
}

QString AppController::clockFloorDateText() const
{
  const CoreStateApp& app = m_client.state().app();
  QDateTime floor_value;
  switch( app.clockViolatedFloor() )
  {
  case ClockGuard::Floor::Build:
    floor_value = app.clockBuildFloor();
    break;
  case ClockGuard::Floor::Stored:
    floor_value = app.clockStoredFloor();
    break;
  case ClockGuard::Floor::None:
  case ClockGuard::Floor::NumFloors:
    break;
  }
  return floor_value.isValid() ? birthDateText( BirthDateRules::toIsoText( floor_value.toLocalTime().date() ) ) : QString();
}

QString AppController::clockEarliestDate() const
{
  const QDateTime build_floor = m_client.state().app().clockBuildFloor();
  return build_floor.isValid() ? BirthDateRules::toIsoText( build_floor.toLocalTime().date() ) : QStringLiteral( "1900-01-01" );
}

QVariantMap AppController::clockNow() const
{
  // The next whole minute, never the one already begun: the wheels have no
  // seconds, and the minute of a build date cut short would be refused.
  QDateTime now = m_client.state().app().clockNow();
  const int into_minute_ms = now.time().second() * 1000 + now.time().msec();
  if( into_minute_ms > 0 )
    now = now.addMSecs( 60 * 1000 - into_minute_ms );
  return { { QStringLiteral( "date" ), BirthDateRules::toIsoText( now.date() ) },
           { QStringLiteral( "hour" ), now.time().hour() },
           { QStringLiteral( "minute" ), now.time().minute() } };
}

void AppController::setClockTime( const QString& iso_date, int hour, int minute )
{
  const QDate date = BirthDateRules::fromIsoText( iso_date );
  const QTime time( hour, minute );
  if( !date.isValid() || !time.isValid() )
  {
    emit clockTimeAnswered( false );
    return;
  }
  m_client.acceptUserClockTime( QDateTime( date, time ), this, [ this ]( bool accepted ) { emit clockTimeAnswered( accepted ); } );
}

void AppController::confirmSystemClock()
{
  m_client.confirmSystemClock();
}

QStringList AppController::localReachableAddresses() const
{
  return reachableAddresses( LocalInterface::fromSystem() );
}

QStringList AppController::reachableAddresses( const QList<LocalInterface>& interfaces )
{
  QStringList addresses;
  // Two passes: the LAN's interfaces first, then the others (a VPN's), each address once.
  for( const bool peer_pass : { true, false } )
  {
    for( const LocalInterface& interface : interfaces )
    {
      if( ( interface.flags & QNetworkInterface::IsLoopBack )
          || !( interface.flags & QNetworkInterface::IsUp )
          || !( interface.flags & QNetworkInterface::IsRunning ) )
        continue;
      if( NetworkInterfaceFilter::isPeerInterface( interface.name, interface.flags, interface.type ) != peer_pass )
        continue;
      for( const QHostAddress& address : interface.addresses )
      {
        if( address.isLoopback() || address.isLinkLocal() )
          continue;
        const QString address_string = address.toString();
        if( !addresses.contains( address_string ) )
          addresses.append( address_string );
      }
    }
  }
  return addresses;
}

QString AppController::localPrimaryNetworkAddress() const
{
  return primaryNetworkAddress( LocalInterface::fromSystem() );
}

QString AppController::primaryNetworkAddress( const QList<LocalInterface>& interfaces )
{
  // Four tiers, checked in this order (see localPrimaryNetworkAddress()'s
  // header comment for why a peer interface beats any other, IPv4 beats
  // IPv6): a peer interface's own IPv6 outranks another's IPv4 -- a VPN/
  // container/bridge adapter's address is almost never reachable by the
  // LAN's peers at all, regardless of which protocol it happens to be,
  // while a real interface's IPv6 at least stands a chance.
  QString real_ipv6;
  QString virtual_ipv4;
  QString first_any;

  for( const LocalInterface& interface : interfaces )
  {
    if( ( interface.flags & QNetworkInterface::IsLoopBack )
        || !( interface.flags & QNetworkInterface::IsUp )
        || !( interface.flags & QNetworkInterface::IsRunning ) )
      continue;

    // "Virtual" in discovery's sense: Qt's Virtual, or a VPN's, container's or bridge's by name.
    const bool is_virtual = !NetworkInterfaceFilter::isPeerInterface( interface.name, interface.flags, interface.type );

    for( const QHostAddress& address : interface.addresses )
    {
      if( address.isLoopback() || address.isLinkLocal() )
        continue;

      const QString address_string = address.toString();
      if( first_any.isEmpty() )
        first_any = address_string;

      const bool is_ipv4 = address.protocol() == QAbstractSocket::IPv4Protocol;

      if( !is_virtual && is_ipv4 )
        return address_string; // best case -- a real interface's own IPv4, stop looking

      if( !is_virtual && real_ipv6.isEmpty() )
        real_ipv6 = address_string;
      else if( is_virtual && is_ipv4 && virtual_ipv4.isEmpty() )
        virtual_ipv4 = address_string;
    }
  }

  if( !real_ipv6.isEmpty() )
    return real_ipv6;
  if( !virtual_ipv4.isEmpty() )
    return virtual_ipv4;
  return first_any;
}

void AppController::updateProfile( const QString& display_name, const QString& first_name, const QString& last_name,
                                    const QString& email, const QString& phone_number, const QString& location, const QString& info,
                                    const QString& color_hex, const QString& birth_date_iso )
{
  bool readable = false;
  const QDate birth_date = BirthDateRules::fromIsoText( birth_date_iso, &readable );
  // On Core's thread, on the profile Core holds then, against Core's trusted date.
  m_client.updateLocalProfile( [ = ]( UserProfile& profile, const QDate& today )
  {
    if( readable && BirthDateRules::birthDateProblem( birth_date, today ) == BirthDateRules::BirthDateProblem::None )
      profile.setBirthDate( birth_date );
    profile.setDisplayName( display_name );
    profile.setFirstName( first_name );
    profile.setLastName( last_name );
    profile.setEmail( email );
    profile.setPhoneNumber( phone_number );
    profile.setLocation( location );
    profile.setInfo( info );
    profile.setColor( color_hex );
  } );
}

void AppController::updatePreferences( bool participates_in_default_chat, bool accepts_file_transfers, bool accepts_voice_messages )
{
  m_client.updateLocalPreferences( [ = ]( UserPreferences& preferences )
  {
    preferences.setParticipatesInDefaultChat( participates_in_default_chat );
    preferences.setAcceptsFileTransfers( accepts_file_transfers );
    preferences.setAcceptsVoiceMessages( accepts_voice_messages );
  } );
}

void AppController::updateRelayMode( const QString& relay_mode )
{
  bool ok = false;
  const UserPreferences::RelayMode mode = UserPreferences::relayModeFromString( relay_mode, &ok );
  if( !ok )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "ignoring an unknown relay mode" << relay_mode;
    return;
  }

  m_client.updateLocalPreferences( [ mode ]( UserPreferences& preferences ) { preferences.setRelayMode( mode ); } );
}

void AppController::updateNetworkPassword( bool use_network_password, const QString& password )
{
  m_client.updateNetworkPassword( use_network_password, password, this, [ this ]( bool changed, bool not_saved )
  {
    if( changed )
      emit networkPasswordSettingsChanged();
    if( not_saved )
      emit networkPasswordNotSaved();
  } );
}

void AppController::updatePanicMode( bool enabled )
{
  m_client.setPanicModeEnabled( enabled, this, [ this ]( bool changed )
  {
    if( changed )
      emit panicModeSettingChanged();
  } );
}

bool AppController::legacyBridgeAvailable() const noexcept
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  return true;
#else
  return false;
#endif
}

bool AppController::legacyBridgeEnabled() const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  return m_client.state().settings().legacyBridgeEnabled();
#else
  return false;
#endif
}

QString AppController::downloadFolder() const
{
  return QDir::toNativeSeparators( m_client.state().settings().downloadFolder() );
}

QUrl AppController::downloadFolderUrl() const
{
  return QUrl::fromLocalFile( m_client.state().settings().downloadFolder() );
}

QUrl AppController::homeFolderUrl()
{
  return QUrl::fromLocalFile( QDir::homePath() );
}

bool AppController::isDownloadFolderDefault() const
{
  return m_client.state().settings().isDownloadFolderDefault();
}

void AppController::setDownloadFolder( const QUrl& folder_url )
{
  if( !folder_url.isLocalFile() || folder_url.toLocalFile().isEmpty() )
    return;
  if( SignInFolders::contains( folder_url.toLocalFile(), SignInFolders::forThisSystem() ) )
  {
    emit notificationReceived( tr( "Received files cannot be saved in the computer's startup folder." ) );
    return;
  }
  m_client.setDownloadFolder( folder_url.toLocalFile() );
}

void AppController::resetDownloadFolder()
{
  m_client.setDownloadFolder( QString() );
}

bool AppController::useBonjour() const
{
  return m_client.state().settings().useBonjour();
}

void AppController::updateUseBonjour( bool enabled )
{
  m_client.setUseBonjour( enabled ); // bonjourChanged() follows Core's own signal
}

bool AppController::bluetoothAlwaysOn() const
{
  return m_client.state().settings().isBluetoothAlwaysOnEnabled();
}

void AppController::updateBluetoothAlwaysOn( bool enabled )
{
  m_client.setBluetoothAlwaysOnEnabled( enabled ); // bluetoothAlwaysOnSettingsChanged() follows Core's own signal
}

void AppController::stopUsingBluetooth()
{
  updateUsesBluetooth( false ); // the one switch, never the two choices below it: turned on again, they are as they were
}

void AppController::updateUsesBluetooth( bool used )
{
  m_client.setBluetoothUsed( used ); // bluetoothSearchProblemChanged() follows Core's own signal
}

bool AppController::hearsPeopleNearbyOverBluetooth() const
{
  return m_client.state().settings().hearsPeopleNearbyOverBluetooth();
}

bool AppController::isHearPeopleNearbyLocked() const
{
  return m_client.state().settings().isHearPeopleNearbyLocked();
}

bool AppController::deletesSecurely() const
{
  return m_client.state().settings().deletesSecurely();
}

bool AppController::isSecureDeleteLocked() const
{
  return m_client.state().settings().isSecureDeleteLocked();
}

void AppController::updateDeletesSecurely( bool on )
{
  m_client.setDeletesSecurely( on ); // secureDeleteChanged() follows Core's own signal
}

void AppController::updateHearsPeopleNearbyOverBluetooth( bool hears )
{
  m_client.setHearsPeopleNearbyOverBluetooth( hears ); // bluetoothAlwaysOnSettingsChanged() follows Core's own signal
}

bool AppController::showsBusinessesAnnouncements() const
{
  return m_client.state().settings().showsBusinessesAnnouncements();
}

bool AppController::isShowBusinessesLocked() const
{
  return m_client.state().settings().isShowBusinessesLocked();
}

void AppController::updateShowsBusinessesAnnouncements( bool shows )
{
  m_client.setShowsBusinessesAnnouncements( shows ); // bluetoothAlwaysOnSettingsChanged() follows Core's own signal
}

QString AppController::beepDistanceOverBluetooth() const
{
  return m_client.state().settings().beepDistanceOverBluetooth();
}

bool AppController::isBeepDistanceLocked() const
{
  return m_client.state().settings().isBeepDistanceLocked();
}

void AppController::updateBeepDistanceOverBluetooth( const QString& word )
{
  m_client.setBeepDistanceOverBluetooth( word ); // bluetoothAlwaysOnSettingsChanged() follows Core's own signal
}

int AppController::earlierBeepsOverBluetooth() const
{
  return m_client.state().settings().earlierBeepsOverBluetooth();
}

bool AppController::isEarlierBeepsLocked() const
{
  return m_client.state().settings().isEarlierBeepsLocked();
}

void AppController::updateEarlierBeepsOverBluetooth( int beeps )
{
  m_client.setEarlierBeepsOverBluetooth( beeps ); // bluetoothAlwaysOnSettingsChanged() follows Core's own signal
}

QVariantList AppController::blockedBusinesses() const
{
  QVariantList businesses;
  for( const auto& [ key, name ] : m_client.state().settings().blockedVenues() )
  {
    ChatMessagePublicSender sender;
    sender.key = key;
    businesses.append( QVariantMap{ { QStringLiteral( "id" ), QString::fromLatin1( key.toHex() ) },
                                    { QStringLiteral( "name" ), name },
                                    { QStringLiteral( "fingerprint" ), sender.shortFingerprint() } } );
  }
  return businesses;
}

void AppController::unblockBusiness( const QString& id )
{
  const QByteArray key = QByteArray::fromHex( id.toLatin1() );
  if( key.size() == ChatMessagePublicSender::c_keySize )
    m_client.unblockVenue( key ); // bluetoothAlwaysOnSettingsChanged() follows Core's own signal
}

QString AppController::bluetoothRecognisedByDefault()
{
  return BluetoothRecognisedByWords::recognisedByWord( BluetoothDefaults::c_recognisedByDefault );
}

QString AppController::bluetoothRecognisedBy() const
{
  return BluetoothRecognisedByWords::recognisedByWord( m_client.state().settings().bluetoothRecognisedBy() );
}

void AppController::updateBluetoothRecognisedBy( const QString& recognised_by )
{
  BluetoothRecognisedBy choice = BluetoothRecognisedBy::Contacts;
  if( !BluetoothRecognisedByWords::recognisedByFromWord( recognised_by, &choice ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "ignoring an unknown Bluetooth recognition choice" << recognised_by;
    return;
  }
  m_client.setBluetoothRecognisedBy( choice ); // bluetoothAlwaysOnSettingsChanged() follows Core's own signal
}

bool AppController::preferIPv6() const
{
  return m_client.state().settings().preferIPv6();
}

void AppController::updatePreferIPv6( bool prefer_ipv6 )
{
  m_client.setPreferIPv6( prefer_ipv6 ); // preferIPv6Changed() follows Core's own signal
}

void AppController::updateLegacyBridgeEnabled( bool enabled )
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  m_client.setLegacyBridgeEnabled( enabled ); // legacyBridgeEnabledChanged() follows Core's own signal
#else
  Q_UNUSED( enabled )
#endif
}

void AppController::updateAutoAcceptKeyChanges( bool enabled )
{
  m_client.setAutoAcceptE2EKeyChanges( enabled, this, [ this ]( bool changed )
  {
    if( changed )
      emit autoAcceptKeyChangesChanged();
  } );
}

bool AppController::isChatMuted( VNumber chat_id ) const
{
  return m_client.state().chats().isChatMuted( chat_id );
}

void AppController::setChatMuted( VNumber chat_id, bool muted )
{
  m_client.setChatMuted( chat_id, muted );
}

bool AppController::isChatArchived( VNumber chat_id ) const
{
  const CoreState& state = m_client.state();
  return state.chats().isChatArchived( chat_id, state.users() );
}

bool AppController::isChatArchivedByHand( VNumber chat_id ) const
{
  return m_client.state().chats().isChatArchivedByHand( chat_id );
}

void AppController::setChatArchived( VNumber chat_id, bool archived )
{
  m_client.setChatArchived( chat_id, archived );
}

void AppController::clearChat( VNumber chat_id )
{
  m_client.clearChat( chat_id );
}

bool AppController::isUserBlocked( VNumber user_id ) const
{
  return m_client.state().users().facts( user_id ).blocked;
}

void AppController::blockUser( VNumber user_id, bool empties_kept_data, bool removes_from_groups )
{
  m_client.blockUser( user_id, empties_kept_data, removes_from_groups );
}

void AppController::unblockUser( VNumber user_id )
{
  m_client.unblockUser( user_id );
}

QStringList AppController::administeredGroupsWith( VNumber user_id ) const
{
  QStringList names;
  const QList<Group> groups = m_client.state().users().customGroups();
  for( const Group& group : groups )
  {
    if( group.isAdministeredHereWith( user_id ) )
      names.append( group.name() );
  }
  names.sort( Qt::CaseInsensitive );
  return names;
}

void AppController::removeFromList( VNumber user_id, const QString& display_name )
{
  m_client.removeFromList( user_id, this, [ this, user_id, display_name ]( RemovalFromList removal )
  {
    if( removal == RemovalFromList::Hidden || removal == RemovalFromList::Erased )
      emit removedFromList( user_id, tr( "%1 is no longer in your list" ).arg( display_name ) );
  } );
}

void AppController::updateDropGroupInvitationsFromNonContacts( bool enabled )
{
  m_client.setDropGroupInvitationsFromNonContacts( enabled, this, [ this ]( bool changed )
  {
    if( changed )
      emit dropGroupInvitationsFromNonContactsChanged();
  } );
}

void AppController::updateAcceptGroupInvitationsFromContacts( bool enabled )
{
  m_client.setAcceptGroupInvitationsFromContacts( enabled, this, [ this ]( bool changed )
  {
    if( changed )
      emit acceptGroupInvitationsFromContactsChanged();
  } );
}

void AppController::updateGroupMemberDays( int days )
{
  m_client.setGroupMemberDays( days ); // groupMemberDaysChanged() follows from Core on a real change
}

void AppController::updateInactiveUserDays( int days )
{
  m_client.setInactiveUserDays( days ); // inactiveUserDaysChanged() follows from Core on a real change
}

void AppController::updateAutoAcceptMaxSizeMiB( int size_mib )
{
  m_client.setAutoAcceptMaxSizeMiB( size_mib, this, [ this ]( bool changed )
  {
    if( changed )
      emit autoAcceptMaxSizeMiBChanged();
  } );
}

void AppController::updateShareMode( bool contacts_only )
{
  // Without settings (a bare Core) nothing is kept. shareModesChanged()
  // follows Core's own signal, which a console change raises too.
  m_client.setProfileShareContactsOnly( contacts_only );
}

void AppController::updateStatusShare( bool contacts )
{
  m_client.setStatusSharedWithContacts( contacts );
}

void AppController::setBusyForHours( int hours )
{
  if( !busyHoursChoices().contains( hours ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "refuses a Busy of" << hours << "hours -- not one the menu offers";
    return;
  }
  m_client.setOwnPresence( PresenceStatus::Busy, static_cast<qint64>( hours ) * 3600 );
}

void AppController::setAvailable()
{
  m_client.setOwnPresence( PresenceStatus::Available, 0 );
}

void AppController::updateAwayAfterMinutes( int minutes )
{
  if( !awayAfterMinutesChoices().contains( minutes ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "refusing" << minutes << "minutes before Away: not a choice of its page";
    return;
  }
  m_client.setAwayAfterMinutes( minutes );
}

void AppController::updateAvatar( const QByteArray& png_bytes )
{
  if( png_bytes.isEmpty() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "no avatar image to set";
    return;
  }
  m_client.updateLocalAvatar( png_bytes );
}

void AppController::removeAvatar()
{
  m_client.removeLocalAvatar();
}

void AppController::confirmLocalProfile( const QString& network_password )
{
  const bool typed = !network_password.trimmed().isEmpty();
  m_client.confirmLocalProfile( network_password, this, [ this, typed ]( bool confirmed )
  {
    if( !confirmed )
      emit firstRunNetworkPasswordNotSaved();
    else if( typed )
      emit networkPasswordSettingsChanged();
  } );
}

QString AppController::newerVersion() const
{
  return m_client.state().app().newerVersion();
}

QString AppController::newerVersionPage() const
{
  return m_client.state().app().newerVersionPage();
}

bool AppController::isNewerVersionBannerShown() const
{
  return m_client.state().app().showsNewerVersionBanner();
}

void AppController::dismissNewerVersion()
{
  m_client.dismissNewerVersion();
}

void AppController::startWithNewKeys()
{
  m_client.startWithNewKeys();
}

void AppController::startFreshDatabase()
{
  m_client.startFreshDatabase();
}

void AppController::retryDatabaseOpen()
{
  m_client.retryDatabaseOpen();
}

void AppController::searchUsersAgain()
{
  if( !m_client.state().settings().searchMechanisms().bluetooth )
  {
    m_client.searchUsersAgain();
    return;
  }
  m_bluetoothAskedBySearch = true;
  m_bluetoothGate.whenAllowed( [ this ]()
  {
    setBluetoothRefusal( QString() );
    setBluetoothAllowed( true );
    m_client.searchUsersAgain();
  } );
}

void AppController::allowBluetooth()
{
  m_bluetoothAskedBySearch = false;
  m_bluetoothGate.whenAllowed( [ this ]()
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "Bluetooth allowed from its switch";
    setBluetoothRefusal( QString() );
    setBluetoothAllowed( true );
  } );
}

void AppController::setBluetoothAllowed( bool allowed )
{
  m_client.setBluetoothPermissionGranted( allowed );
  if( allowed == m_bluetoothAllowed )
    return;
  m_bluetoothAllowed = allowed;
  emit bluetoothAllowedChanged();
}

void AppController::onBluetoothDenied()
{
  const QString text = bluetoothDeniedText();
  setBluetoothRefusal( text );
  setBluetoothAllowed( false );
  if( !m_bluetoothAskedBySearch )
    return;
  // Read again, on Core's thread: the system's question may have lasted while a switch moved.
  m_client.searchUsersWithoutBluetooth();
}
