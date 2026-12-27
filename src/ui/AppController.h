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

#ifndef MM_APPCONTROLLER_H
#define MM_APPCONTROLLER_H

#include "BluetoothDefaults.h"
#include "CoreTypes.h"
#include "PermissionGate.h"
#include "SystemSettingsOpener.h"
#include "SmartSearchingLine.h"

#include <QElapsedTimer>
#include <QLocale>
#include "LocalInterface.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

#include <functional>

class CoreClient;

/**
 * @class AppController
 * @brief QML-facing view of, and editing surface for, the local user's own identity.
 *
 * A thin QObject over CoreClient (constructed and wired in src/app/Main.cpp,
 * the sole composition root). Every property reads the state Core published
 * last: the local user from the users domain, the problems, the search and
 * Core's numbers from CoreStateApp, the choices kept in the settings from
 * CoreStateSettings. localUseNetworkPassword and localPanicModeEnabled are
 * plain installation settings, not `User` fields; the network password
 * itself is never a property (requestNetworkPassword()).
 * The identity's properties refresh together off Core's own generic
 * userUpdated(ID_LOCAL_USER) signal, whichever path changed the profile.
 *
 * **Deliberately no answers from Core in a return value**: every change is
 * posted to Core's thread and comes back as the property's own notify
 * signal, after the state that holds it. Where this controller announces a
 * change Core has no signal for (the network password, the panic log, the
 * E2E and invitation switches, the download size), it asks Core whether
 * anything changed and notifies when the answer arrives; setClockTime(),
 * whose refusal the clock screen shows, answers with clockTimeAnswered().
 *
 * **Whole-object update, QML-friendly signature**: updateProfile()/
 * updatePreferences() take every field as a plain parameter (no partial
 * JSON-merge dance like ConsoleServer's own handlers do for scripting
 * convenience) -- a settings screen always has every field visible and
 * editable at once, so there is no real partial-update case to support
 * here.
 */
class AppController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( VNumber localUserId READ localUserId CONSTANT )
  Q_PROPERTY( QString localDisplayName READ localDisplayName NOTIFY localIdentityChanged )
  Q_PROPERTY( QString localColorHex READ localColorHex NOTIFY localIdentityChanged )
  Q_PROPERTY( QString localFirstName READ localFirstName NOTIFY localIdentityChanged )
  Q_PROPERTY( QString localLastName READ localLastName NOTIFY localIdentityChanged )
  Q_PROPERTY( QString localEmail READ localEmail NOTIFY localIdentityChanged )
  Q_PROPERTY( QString localPhoneNumber READ localPhoneNumber NOTIFY localIdentityChanged )
  Q_PROPERTY( QString localLocation READ localLocation NOTIFY localIdentityChanged )
  Q_PROPERTY( QString localInfo READ localInfo NOTIFY localIdentityChanged )
  Q_PROPERTY( QString localBirthDate READ localBirthDate NOTIFY localIdentityChanged )
  Q_PROPERTY( bool localParticipatesInDefaultChat READ localParticipatesInDefaultChat NOTIFY localIdentityChanged )
  Q_PROPERTY( bool localAcceptsFileTransfers READ localAcceptsFileTransfers NOTIFY localIdentityChanged )
  Q_PROPERTY( bool localAcceptsVoiceMessages READ localAcceptsVoiceMessages NOTIFY localIdentityChanged )
  Q_PROPERTY( bool voiceMessagesLocked READ isVoiceMessagesLocked CONSTANT )
  Q_PROPERTY( bool mayRecordVoiceMessages READ mayRecordVoiceMessages CONSTANT )
  Q_PROPERTY( bool mayBeepSend READ mayBeepSend CONSTANT )
  Q_PROPERTY( bool displayNameLocked READ isDisplayNameLocked CONSTANT )
  Q_PROPERTY( QString displayNameSource READ displayNameSource CONSTANT )
  Q_PROPERTY( QString fullNameOrder READ fullNameOrder CONSTANT )
  Q_PROPERTY( QString localRelayMode READ localRelayMode NOTIFY localIdentityChanged )
  Q_PROPERTY( QString defaultRelayMode READ defaultRelayMode CONSTANT )
  Q_PROPERTY( qint64 localAvatarVersion READ localAvatarVersion NOTIFY localIdentityChanged )
  Q_PROPERTY( bool localAvatarSet READ isLocalAvatarSet NOTIFY localIdentityChanged )
  Q_PROPERTY( bool localProfileConfigured READ localProfileConfigured NOTIFY localIdentityChanged )
  Q_PROPERTY( bool isOnline READ isOnline NOTIFY onlineStateChanged )
  Q_PROPERTY( QStringList availableColors READ availableColors CONSTANT )
  Q_PROPERTY( QStringList swatchColors READ swatchColors CONSTANT )
  Q_PROPERTY( bool isSearching READ isSearching NOTIFY isSearchingChanged )
  Q_PROPERTY( bool searchingForPeers READ isSearchingForPeers NOTIFY searchingForPeersChanged )
  Q_PROPERTY( QString startTab READ startTab NOTIFY startTabChanged )
  Q_PROPERTY( bool searchByNetwork READ searchByNetwork WRITE setSearchByNetwork NOTIFY searchMechanismsChanged )
  Q_PROPERTY( bool searchByBluetooth READ searchByBluetooth WRITE setSearchByBluetooth NOTIFY searchMechanismsChanged )
  Q_PROPERTY( bool searchByMulticast READ searchByMulticast WRITE setSearchByMulticast NOTIFY searchMechanismsChanged )
  Q_PROPERTY( QString bluetoothRefusal READ bluetoothRefusal NOTIFY bluetoothRefusalChanged )
  Q_PROPERTY( QString bluetoothSearchProblem READ bluetoothSearchProblem NOTIFY bluetoothSearchProblemChanged )
  Q_PROPERTY( bool bluetoothSearchProblemIsWarning READ isBluetoothSearchProblemWarning NOTIFY bluetoothSearchProblemChanged )
  /** Where this BeeBEEP leaves Bluetooth alone (the administrator's beebeep.rc, Windows for now, or the person's "Use Bluetooth" off), the sentence that says so; empty where it is used. Every option about Bluetooth is off and disabled while it is set. */
  Q_PROPERTY( QString bluetoothTurnedOffNote READ bluetoothTurnedOffNote NOTIFY bluetoothSearchProblemChanged )
  /** The note for the search's own Bluetooth option: as bluetoothTurnedOffNote, the person's own switch named in full. */
  Q_PROPERTY( QString bluetoothSearchTurnedOffNote READ bluetoothSearchTurnedOffNote NOTIFY bluetoothSearchProblemChanged )
  /** The person's "Use Bluetooth" switch, off too where somebody else turned Bluetooth off. */
  Q_PROPERTY( bool usesBluetooth READ usesBluetooth NOTIFY bluetoothSearchProblemChanged )
  /** Why "Use Bluetooth" is not the person's to change; empty while it is. */
  Q_PROPERTY( QString bluetoothUseHeldNote READ bluetoothUseHeldNote NOTIFY bluetoothSearchProblemChanged )
  /** The administrator's beebeep.rc is why: the options carry the administrator's mark too. */
  Q_PROPERTY( bool bluetoothTurnedOffByAdministrator READ isBluetoothTurnedOffByAdministrator NOTIFY bluetoothSearchProblemChanged )
  Q_PROPERTY( bool bluetoothBarShown READ isBluetoothBarShown NOTIFY bluetoothBarChanged )
  Q_PROPERTY( QString bluetoothBarText READ bluetoothBarText NOTIFY bluetoothBarChanged )
  Q_PROPERTY( bool bluetoothBarOpensSettings READ bluetoothBarOpensSettings NOTIFY bluetoothBarChanged )
  Q_PROPERTY( bool bluetoothBarTurnsOn READ bluetoothBarTurnsOn NOTIFY bluetoothBarChanged )
  Q_PROPERTY( bool bluetoothBarTriesAgain READ bluetoothBarTriesAgain NOTIFY bluetoothBarChanged )
  Q_PROPERTY( bool connectionProblems READ hasConnectionProblems NOTIFY connectionProblemsChanged )
  Q_PROPERTY( bool localNetworkBarShown READ isLocalNetworkBarShown NOTIFY localNetworkBarChanged )
  /** True once a BeeBEEP 5.x open with this person's profile announced itself in this run -- Shell.qml's banner on top. */
  Q_PROPERTY( bool legacyOwnProfileSeen READ isLegacyOwnProfileSeen NOTIFY legacyOwnProfileSeenChanged )
  Q_PROPERTY( bool defaultChatSendingAllowed READ isDefaultChatSendingAllowed NOTIFY defaultChatSendingChanged )
  Q_PROPERTY( QString defaultChatTitle READ defaultChatTitle CONSTANT )
  Q_PROPERTY( QString defaultChatTitleWithAudience READ defaultChatTitleWithAudience CONSTANT )
  Q_PROPERTY( int defaultChatReach READ defaultChatReach NOTIFY defaultChatReachChanged )
  Q_PROPERTY( int maxDefaultChatBytes READ maxDefaultChatBytes NOTIFY maxDefaultChatBytesChanged )
  Q_PROPERTY( QString effortLevel READ effortLevel NOTIFY effortLevelChanged )
  Q_PROPERTY( bool effortLevelManaged READ isEffortLevelManaged NOTIFY effortLevelChanged )
  Q_PROPERTY( int localListenPort READ localListenPort NOTIFY localListenPortChanged )
  Q_PROPERTY( bool localUseNetworkPassword READ localUseNetworkPassword NOTIFY networkPasswordSettingsChanged )
  Q_PROPERTY( int minimumPasswordProtection READ minimumPasswordProtection NOTIFY networkPasswordSettingsChanged )
  /** The network password comes from the administrator (--network-password-file): no screen asks for one. */
  Q_PROPERTY( bool networkPasswordFromAdministrator READ isNetworkPasswordFromAdministrator NOTIFY networkPasswordSettingsChanged )
  Q_PROPERTY( bool localPanicModeEnabled READ localPanicModeEnabled NOTIFY panicModeSettingChanged )
  Q_PROPERTY( bool legacyBridgeAvailable READ legacyBridgeAvailable CONSTANT )
  Q_PROPERTY( bool legacyBridgeEnabled READ legacyBridgeEnabled NOTIFY legacyBridgeEnabledChanged )
  Q_PROPERTY( bool useBonjour READ useBonjour NOTIFY bonjourChanged )
  Q_PROPERTY( bool bluetoothAlwaysOn READ bluetoothAlwaysOn NOTIFY bluetoothAlwaysOnSettingsChanged )
  /** True on a desktop, where Bluetooth is experimental and off by default (BluetoothDefaults::c_isExperimental): the option says so. */
  Q_PROPERTY( bool bluetoothExperimental READ bluetoothExperimental CONSTANT )
  Q_PROPERTY( bool bluetoothAllowed READ isBluetoothAllowed NOTIFY bluetoothAllowedChanged )
  Q_PROPERTY( QString bluetoothRecognisedByDefault READ bluetoothRecognisedByDefault CONSTANT )
  Q_PROPERTY( QString bluetoothRecognisedBy READ bluetoothRecognisedBy NOTIFY bluetoothAlwaysOnSettingsChanged )
  Q_PROPERTY( bool hearsPeopleNearbyOverBluetooth READ hearsPeopleNearbyOverBluetooth NOTIFY bluetoothAlwaysOnSettingsChanged )
  Q_PROPERTY( bool hearPeopleNearbyLocked READ isHearPeopleNearbyLocked NOTIFY bluetoothAlwaysOnSettingsChanged )
  Q_PROPERTY( bool showsBusinessesAnnouncements READ showsBusinessesAnnouncements NOTIFY bluetoothAlwaysOnSettingsChanged )
  Q_PROPERTY( bool showBusinessesLocked READ isShowBusinessesLocked NOTIFY bluetoothAlwaysOnSettingsChanged )
  /** How far this person's BEEPs travel over Bluetooth: "Near", "Normal", "Far", or "" for another number. */
  Q_PROPERTY( QString beepDistanceOverBluetooth READ beepDistanceOverBluetooth NOTIFY bluetoothAlwaysOnSettingsChanged )
  Q_PROPERTY( bool beepDistanceLocked READ isBeepDistanceLocked NOTIFY bluetoothAlwaysOnSettingsChanged )
  Q_PROPERTY( int earlierBeepsOverBluetooth READ earlierBeepsOverBluetooth NOTIFY bluetoothAlwaysOnSettingsChanged )
  Q_PROPERTY( bool earlierBeepsLocked READ isEarlierBeepsLocked NOTIFY bluetoothAlwaysOnSettingsChanged )
  /** The businesses blocked over Bluetooth, in the order blocked: each a map of `id` (the key in hex), `name` (as its row showed it, may be empty) and `fingerprint` (the key's short one). */
  Q_PROPERTY( QVariantList blockedBusinesses READ blockedBusinesses NOTIFY bluetoothAlwaysOnSettingsChanged )
  Q_PROPERTY( QString downloadFolder READ downloadFolder NOTIFY downloadFolderChanged )
  Q_PROPERTY( QUrl downloadFolderUrl READ downloadFolderUrl NOTIFY downloadFolderChanged )
  Q_PROPERTY( QUrl homeFolderUrl READ homeFolderUrl CONSTANT )
  Q_PROPERTY( bool downloadFolderIsDefault READ isDownloadFolderDefault NOTIFY downloadFolderChanged )
  Q_PROPERTY( bool preferIPv6 READ preferIPv6 NOTIFY preferIPv6Changed )
  Q_PROPERTY( bool autoAcceptKeyChanges READ autoAcceptKeyChanges NOTIFY autoAcceptKeyChangesChanged )
  Q_PROPERTY( bool autoAcceptKeyChangesLocked READ isAutoAcceptKeyChangesLocked CONSTANT )
  Q_PROPERTY( bool deletesSecurely READ deletesSecurely NOTIFY secureDeleteChanged )
  Q_PROPERTY( bool secureDeleteLocked READ isSecureDeleteLocked NOTIFY secureDeleteChanged )
  Q_PROPERTY( bool dropGroupInvitationsFromNonContacts READ dropGroupInvitationsFromNonContacts NOTIFY dropGroupInvitationsFromNonContactsChanged )
  Q_PROPERTY( bool acceptGroupInvitationsFromContacts READ acceptGroupInvitationsFromContacts NOTIFY acceptGroupInvitationsFromContactsChanged )
  Q_PROPERTY( int inactiveUserDays READ inactiveUserDays NOTIFY inactiveUserDaysChanged )
  Q_PROPERTY( int defaultInactiveUserDays READ defaultInactiveUserDays CONSTANT )
  Q_PROPERTY( int maxInactiveUserDays READ maxInactiveUserDays CONSTANT )
  Q_PROPERTY( int groupMemberDays READ groupMemberDays NOTIFY groupMemberDaysChanged )
  Q_PROPERTY( int defaultGroupMemberDays READ defaultGroupMemberDays CONSTANT )
  Q_PROPERTY( int autoAcceptMaxSizeMiB READ autoAcceptMaxSizeMiB NOTIFY autoAcceptMaxSizeMiBChanged )
  Q_PROPERTY( int defaultAutoAcceptMaxSizeMiB READ defaultAutoAcceptMaxSizeMiB CONSTANT )
  Q_PROPERTY( bool profileShareContactsOnly READ profileShareContactsOnly NOTIFY shareModesChanged )
  Q_PROPERTY( bool statusSharedWithContacts READ statusSharedWithContacts NOTIFY shareModesChanged )
  Q_PROPERTY( QString ownPresence READ ownPresence NOTIFY ownPresenceChanged )
  Q_PROPERTY( QDateTime ownBusyEndsAt READ ownBusyEndsAt NOTIFY ownPresenceChanged )
  Q_PROPERTY( QList<int> busyHoursChoices READ busyHoursChoices CONSTANT )
  Q_PROPERTY( int awayAfterMinutes READ awayAfterMinutes NOTIFY awayAfterMinutesChanged )
  Q_PROPERTY( QList<int> awayAfterMinutesChoices READ awayAfterMinutesChoices NOTIFY awayAfterMinutesChanged )
  Q_PROPERTY( bool awayByItself READ awayByItself CONSTANT )
  Q_PROPERTY( QStringList contactsOnlyProfileFields READ contactsOnlyProfileFields CONSTANT )
  Q_PROPERTY( bool databaseUnavailable READ isDatabaseUnavailable NOTIFY databaseAvailabilityChanged )
  // TextRules' limits, so QML fields and the composer never restate a
  // number.
  Q_PROPERTY( int maxFirstNameLength READ maxFirstNameLength CONSTANT )
  Q_PROPERTY( int maxLastNameLength READ maxLastNameLength CONSTANT )
  Q_PROPERTY( int maxEmailLength READ maxEmailLength CONSTANT )
  Q_PROPERTY( int maxPhoneNumberLength READ maxPhoneNumberLength CONSTANT )
  Q_PROPERTY( int maxLocationLength READ maxLocationLength CONSTANT )
  Q_PROPERTY( int maxInfoLength READ maxInfoLength CONSTANT )
  Q_PROPERTY( int maxChatTextLength READ maxChatTextLength CONSTANT )
  /** The poll's limits, as SmartPollRules keeps them: PollCreateScreen.qml's fields and its list's growth. */
  Q_PROPERTY( int pollMaxQuestionLength READ pollMaxQuestionLength CONSTANT )
  Q_PROPERTY( int pollMaxAnswerLength READ pollMaxAnswerLength CONSTANT )
  Q_PROPERTY( int pollMinAnswers READ pollMinAnswers CONSTANT )
  Q_PROPERTY( int pollMaxAnswers READ pollMaxAnswers CONSTANT )
  Q_PROPERTY( QString earliestBirthDate READ earliestBirthDate CONSTANT )
  /** BeeBEEP's language as a locale -- the month names, a date in full, the DatePicker's wheels (TranslationLoader::locale()). */
  Q_PROPERTY( QLocale languageLocale READ languageLocale CONSTANT )
  /** The build's year minus BeeBEEP's first one, for the About screen's credit line; 0 when the build carries no date. */
  Q_PROPERTY( int yearsOfBeebeep READ yearsOfBeebeep CONSTANT )
  Q_PROPERTY( bool databaseWrongPassword READ isDatabaseWrongPassword NOTIFY databaseAvailabilityChanged )
  /** Why the database did not open, as the console's word ("wrongPassword", "newerBuild", "cannotOpen"); "" while it is open or only its password could not be kept or read. Main.qml shows DatabaseRecoveryScreen while it is not "". */
  Q_PROPERTY( QString databaseOpenFailure READ databaseOpenFailure NOTIFY databaseAvailabilityChanged )
  /** The data folder, read again whenever the database's state changes: the recovery screen names the folder of the file that did not open. */
  Q_PROPERTY( QString databaseFolder READ dataFolder NOTIFY databaseAvailabilityChanged )
  /** Where a newer BeeBEEP is downloaded: the page a newer version named, or the site's download page. */
  Q_PROPERTY( QString downloadPage READ downloadPage NOTIFY newerVersionChanged )
  Q_PROPERTY( bool databasePasswordUnsaved READ isDatabasePasswordUnsaved NOTIFY databaseAvailabilityChanged )
  Q_PROPERTY( bool databasePasswordUnreadable READ isDatabasePasswordUnreadable NOTIFY databaseAvailabilityChanged )
  Q_PROPERTY( bool identityUnavailable READ isIdentityUnavailable NOTIFY identityAvailabilityChanged )
  Q_PROPERTY( bool dataFolderUnwritable READ isDataFolderUnwritable NOTIFY dataFolderAccessChanged )
  /** Why the network did not start, as the console's word ("noPort", "passwordKeys"); "" while it did. */
  Q_PROPERTY( QString networkStartProblem READ networkStartProblem NOTIFY networkStartProblemChanged )
  /** The discovery port networkStartProblem names when it is "discoveryPortBusy"; 0 otherwise. */
  Q_PROPERTY( int networkStartProblemPort READ networkStartProblemPort NOTIFY networkStartProblemChanged )
  Q_PROPERTY( QString dataFolder READ dataFolder NOTIFY dataFolderAccessChanged )
  Q_PROPERTY( bool settingsFileUnwritable READ isSettingsFileUnwritable NOTIFY settingsFileAccessChanged )
  Q_PROPERTY( QString settingsFile READ settingsFile NOTIFY settingsFileAccessChanged )
  Q_PROPERTY( QVariantList archiveEntries READ archiveEntries NOTIFY archiveEntriesChanged )
  Q_PROPERTY( bool lowDiskSpace READ isLowDiskSpace NOTIFY lowDiskSpaceChanged )
  Q_PROPERTY( bool lowDiskOwnMessagesLost READ isLowDiskOwnMessagesLost NOTIFY lowDiskSpaceChanged )
  /** beecache.db did not open this start: voice notes and previews cannot be kept -- Shell.qml's bar on top. */
  Q_PROPERTY( bool cacheUnavailable READ isCacheUnavailable NOTIFY cacheAvailabilityChanged )
  /** A newer BeeBEEP known this run ("6.0.1"), "" while none -- Settings > About's row. */
  Q_PROPERTY( QString newerVersion READ newerVersion NOTIFY newerVersionChanged )
  /** Its download page, opened in the browser. */
  Q_PROPERTY( QString newerVersionPage READ newerVersionPage NOTIFY newerVersionChanged )
  /** True while the bar on top says it: known and not dismissed by "Not now". */
  Q_PROPERTY( bool newerVersionBannerShown READ isNewerVersionBannerShown NOTIFY newerVersionChanged )
  Q_PROPERTY( QString identityInUsePlace READ identityInUsePlace NOTIFY identityInUseChanged )
  Q_PROPERTY( bool identityInUseIsCopy READ isIdentityInUseCopy NOTIFY identityInUseChanged )
  Q_PROPERTY( bool separateIdentityOffered READ isSeparateIdentityOffered CONSTANT )
  /** True while the system clock is below one of ClockGuard's floors by more than its tolerance -- Shell.qml's banner on top. */
  Q_PROPERTY( bool clockLooksWrong READ clockLooksWrong NOTIFY clockStateChanged )
  /** Which floor the clock is below: "Build" (certain), "Stored" (behind now or ahead then) or "None". */
  Q_PROPERTY( QString clockFloor READ clockFloor NOTIFY clockStateChanged )
  /** The date the system clock says, in BeeBEEP's language -- "Your device's clock says ...". */
  Q_PROPERTY( QString clockSystemDateText READ clockSystemDateText NOTIFY clockStateChanged )
  /** The floor's date in BeeBEEP's language: the build date for "Build", the last time BeeBEEP ran for "Stored"; "" for "None". */
  Q_PROPERTY( QString clockFloorDateText READ clockFloorDateText NOTIFY clockStateChanged )
  /** The earliest date "Set the time" accepts, ISO: the build date (nothing runs before it), else the DatePicker's own floor. */
  Q_PROPERTY( QString clockEarliestDate READ clockEarliestDate CONSTANT )

public:
  /**
   * @brief Constructs the controller and subscribes to the client's signals.
   * @param client Core's door: what every property reads, where every change goes; must outlive this controller.
   * @param language_locale BeeBEEP's language as a locale (TranslationLoader::locale(), at start: a language changes at the next start) -- languageLocale.
   * @param parent Optional QObject parent.
   */
  explicit AppController( CoreClient& client, const QLocale& language_locale = QLocale(), QObject* parent = nullptr );

  /** @brief The local user's own id -- always ID_LOCAL_USER, exposed by name so QML never hardcodes the numeric constant. */
  [[nodiscard]] VNumber localUserId() const noexcept;

  /** @brief The local user's current display name, or an empty string before any identity exists. */
  [[nodiscard]] QString localDisplayName() const;

  /** @brief The local user's current profile color as a hex string (e.g. "#FF8040"), or empty if none is set yet. */
  [[nodiscard]] QString localColorHex() const;

  [[nodiscard]] QString localFirstName() const;
  [[nodiscard]] QString localLastName() const;
  [[nodiscard]] QString localEmail() const;
  [[nodiscard]] QString localPhoneNumber() const;
  [[nodiscard]] QString localLocation() const;
  [[nodiscard]] QString localInfo() const;

  /** @brief The local user's birth date as ISO text ("yyyy-MM-dd"), "" when not set -- the one form a date crosses QML in (BirthDateRules::fromIsoText()). */
  [[nodiscard]] QString localBirthDate() const;

  [[nodiscard]] bool localParticipatesInDefaultChat() const;
  [[nodiscard]] bool localAcceptsFileTransfers() const;
  [[nodiscard]] bool localAcceptsVoiceMessages() const;

  /** @brief True while the administrator's rc sets localAcceptsVoiceMessages() -- see Core::isVoiceMessagesLocked(); set before the interface starts, so constant. */
  [[nodiscard]] bool isVoiceMessagesLocked() const;

  /** @brief False while the administrator's rc turns voice messages off: the composer offers no recording -- see Core::mayRecordVoiceMessages(); constant. */
  [[nodiscard]] bool mayRecordVoiceMessages() const;

  /** @brief False while the administrator's rc lets this installation only receive in BEEP: no composer there -- see Core::mayBeepSend(); constant. */
  [[nodiscard]] bool mayBeepSend() const;

  /** @brief True while the administrator's rc sets the local user's display name -- see Core::isDisplayNameLocked(); constant. */
  [[nodiscard]] bool isDisplayNameLocked() const;

  /** @brief "account", "fullname" or "directory" while the rc sets the name, else empty; constant. */
  [[nodiscard]] QString displayNameSource() const;

  /** @brief "firstLast" or "lastFirst" while the rc sets the name, else empty; constant. */
  [[nodiscard]] QString fullNameOrder() const;

  /** @brief The local user's relay mode as "Off", "ContactsOnly" or "Everyone" -- the same names ConsoleServer's set_preferences uses (UserPreferences::relayModeToString()). */
  [[nodiscard]] QString localRelayMode() const;

  /** @brief The relay mode this platform uses until the user picks one, same names as localRelayMode() -- see LocalUserStore::defaultLocalRelayMode(). */
  [[nodiscard]] QString defaultRelayMode() const;

  /** @brief A value that changes whenever the local avatar does, for AvatarImage.qml's own cache-busting URL -- see its own comment. 0 if no avatar has ever been set; a removed one has a version too (isLocalAvatarSet()). */
  [[nodiscard]] qint64 localAvatarVersion() const;

  /** @brief True while the local user has a picture of their own, false when the initials are drawn. */
  [[nodiscard]] bool isLocalAvatarSet() const;

  /** @brief True once the local user has gone through the blocking first-run review screen -- see Core::isLocalProfileConfigured(). */
  [[nodiscard]] bool localProfileConfigured() const;

  /** @brief Whether a usable network interface is currently available -- see NetworkMonitor's own class comment on what "online" means here (LAN reachability, not internet access). */
  [[nodiscard]] bool isOnline() const;

  /** @brief The full curated set of hex colors a user profile can be set to -- see ColorPalette::all(). Fixed for the life of the process. */
  [[nodiscard]] QStringList availableColors() const;

  /** @brief The welcome's row of swatches, six of availableColors() -- see ColorPalette::swatches(). */
  [[nodiscard]] QStringList swatchColors() const;

  /** @brief Whether a search is still within its shared timeout window -- see Core::isSearching(). Find users' Search button binds its label and enabled state to this; there is no per-mechanism variant. */
  [[nodiscard]] bool isSearching() const;

  /** @brief Find users' Network switch, kept: the next searches look on the LAN -- see Core::searchMechanisms(). */
  [[nodiscard]] bool searchByNetwork() const;
  void setSearchByNetwork( bool enabled );

  /** @brief Find users' Bluetooth switch, kept -- see Core::searchMechanisms(). */
  [[nodiscard]] bool searchByBluetooth() const;
  void setSearchByBluetooth( bool enabled );

  /** @brief Find users' Multicast switch, kept -- see Core::searchMechanisms(). */
  [[nodiscard]] bool searchByMulticast() const;
  void setSearchByMulticast( bool enabled );

  /**
   * @brief Where the system allows Bluetooth, while it refused it at the last search; empty otherwise.
   *
   * Find users' line under its Bluetooth switch. Set when a search with
   * Bluetooth on finds the permission refused (that search went on without
   * Bluetooth), cleared by the next search the system allows it for.
   */
  [[nodiscard]] QString bluetoothRefusal() const;

  /**
   * @brief Why the last Bluetooth search went off the air, in a sentence with what to do; empty while it is on or none was tried.
   *
   * Find users' line under its Bluetooth switch after bluetoothRefusal(),
   * which comes first: Core::bluetoothSearchProblem() in words.
   */
  [[nodiscard]] QString bluetoothSearchProblem() const;

  /**
   * @brief The sentence for an option about Bluetooth where this BeeBEEP leaves it alone (Core::turnBluetoothOff()); empty where it is used.
   *
   * **One sentence for the whole interface** (the administrator's where
   * their beebeep.rc turned it off, else the system's), and the one test for it in QML:
   * while it is set an option is off, disabled and says this, no bar is
   * shown, and no text advises Bluetooth as a way out.
   */
  [[nodiscard]] QString bluetoothTurnedOffNote() const;

  /** @brief bluetoothTurnedOffNote() for the search's Bluetooth option: where the person turned it off, says too that a search cannot use it. */
  [[nodiscard]] QString bluetoothSearchTurnedOffNote() const;

  /** @brief The "Use Bluetooth" switch: false while anything turns Bluetooth off (Core::isBluetoothTurnedOff()). */
  [[nodiscard]] bool usesBluetooth() const;

  /** @brief bluetoothTurnedOffNote() where it is the administrator's or the system's, so the "Use Bluetooth" switch cannot be used; empty otherwise. */
  [[nodiscard]] QString bluetoothUseHeldNote() const;

  /** @brief Turns all of BeeBEEP's Bluetooth on or off, saved and applied live -- Core::setBluetoothUsed(). */
  Q_INVOKABLE void updateUsesBluetooth( bool used );

  /** @brief True where the administrator's beebeep.rc turned Bluetooth off: each option about it carries the administrator's mark beside bluetoothTurnedOffNote(). */
  [[nodiscard]] bool isBluetoothTurnedOffByAdministrator() const;

  /** @brief True while bluetoothSearchProblem() is the network password's keys: no Bluetooth at all, so the line warns. */
  [[nodiscard]] bool isBluetoothSearchProblemWarning() const;

  /**
   * @brief Whether the bar on top says Bluetooth cannot search: its switch on, and refused or off the air for a cause the person can act on.
   *
   * **Deliberately a bar, not a snackbar**: a refusal or an adapter
   * switched off lasts, so it is said while it lasts, on whichever tab,
   * with its two ways out (openBluetoothSettings(), and the switch off).
   * **Never for no adapter**: a desktop without one is normal, and only the
   * line under Find users' switch says it. Gone by itself once the
   * permission is granted (read again when the app comes back to the
   * front), at the first search on the air, or with the switch off.
   */
  [[nodiscard]] bool isBluetoothBarShown() const;

  /** @brief The bar's short sentence for its cause; the line under the switch keeps the longer one with what to do. Empty while hidden. */
  [[nodiscard]] QString bluetoothBarText() const;

  /** @brief Whether the bar offers the system's settings: refused, or location off, where this platform can open the page. */
  [[nodiscard]] bool bluetoothBarOpensSettings() const;

  /** @brief The bar's Settings: the system's page where the cause is undone -- BeeBEEP's permissions, or the location's. */
  Q_INVOKABLE void openBluetoothSettings();

  /** @brief Whether the bar offers to turn Bluetooth on: switched off, where the system can ask the person (Android). */
  [[nodiscard]] bool bluetoothBarTurnsOn() const;

  /** @brief The bar's Turn on: the system's own question to switch Bluetooth on; BeeBEEP comes back on the air by itself once it is. */
  Q_INVOKABLE void turnOnBluetooth();

  /** @brief Whether the bar offers to try again: Bluetooth refused to start for no cause the person can undo. */
  [[nodiscard]] bool bluetoothBarTriesAgain() const;

  /** @brief The bar's Try again: a search, which starts BeeBEEP's Bluetooth afresh. */
  Q_INVOKABLE void tryBluetoothAgain();

  /**
   * @brief Whether the bar on top says BeeBEEP cannot reach this network: the system refuses every discovery write, where its page can be opened.
   *
   * **Deliberately macOS only for now**: there a refusal is the Local
   * Network permission, and its page opens (SystemSettingsOpener's
   * LocalNetwork); elsewhere the same fact stays in the log and the
   * console, with no bar. A state: gone by itself at the first write that
   * goes.
   */
  [[nodiscard]] bool isLocalNetworkBarShown() const;

  /**
   * @brief True once a BeeBEEP 5.x open with this person's own profile -- on this computer, or on another of the
   * network under the same account and domain -- announced itself in this run: Core::isLegacyOwnProfileSeen().
   *
   * **Deliberately once per run, never cleared**: the 5.x is refused as ourselves each time it calls, so nothing
   * tells when it closed; the banner closed by the person stays closed until the next start.
   */
  [[nodiscard]] bool isLegacyOwnProfileSeen() const;

  /** @brief The bar's Settings: Privacy & Security > Local Network. */
  Q_INVOKABLE void openLocalNetworkSettings();

  /** @brief Test seam: replaces SystemSettingsOpener for openBluetoothSettings(), and what this platform can open. */
  void setSettingsOpener( std::function<bool( SystemSettingsOpener::Page )> can_open, std::function<bool( SystemSettingsOpener::Page )> open );

  /** @brief Reads the Bluetooth permission again (the app is back in front, maybe from the system's settings): granted, the refusal goes. */
  void recheckBluetoothPermission();

  /** @brief Whether the system allows Bluetooth, as last read or answered -- what always-on Bluetooth waits for. */
  [[nodiscard]] bool isBluetoothAllowed() const noexcept { return m_bluetoothAllowed; }

  /**
   * @brief The always-on switch's "Allow Bluetooth": asks the system now, through bluetoothGate().
   *
   * **Only a person's tap asks**: nothing at start or in the background
   * does -- this, or a search with Bluetooth on. Granted, the device goes
   * on the air (Core decides); refused, bluetoothRefusal() says where to
   * allow it, as after a search, and nothing else follows.
   */
  Q_INVOKABLE void allowBluetooth();

  /** @brief The gate a search with Bluetooth on goes through -- test seam for the system's permission. */
  [[nodiscard]] PermissionGate& bluetoothGate() noexcept { return m_bluetoothGate; }

  /**
   * @brief Whether the Users list's banner says BeeBEEP is looking by itself -- see SmartSearchingLine.
   *
   * On from construction (the app starting), again when the network
   * services start, the network comes back or our joined networks change,
   * and on a manual search; off once no search runs, the reachable set is
   * quiet and the line has been on for NetworkDefaults::c_searchIntervalMs
   * (a search with Bluetooth keeps it on for its whole window). Evaluated on
   * this controller's own timer, which runs only while the line is on.
   */
  [[nodiscard]] bool isSearchingForPeers() const noexcept;

  /**
   * @brief The key of the tab a cold start opens on -- SmartStartTab's -- or empty until the saved data has landed.
   *
   * Decided once, when Core::savedDataLoaded() and the 5.x archives' list
   * have both arrived, from what is stored: never
   * again in the run, so a tab chosen by a person or a notification is
   * never taken back. Shell.qml applies it once.
   */
  [[nodiscard]] const QString& startTab() const noexcept { return m_startTab; }

  /**
   * @brief Whether the witnesses concluded the fault is on our side (Core::connectionProblemInterfaces() not empty) -- the header says "Connection problems" instead.
   */
  [[nodiscard]] bool hasConnectionProblems() const;

  /**
   * @brief Whether a message may go to the chat with all contacts right now -- Core::isDefaultChatSendingAllowed().
   *
   * Above the cap (the recent peak of people online in the room,
   * `[Scaling]`'s `defaultChat*`) ConversationScreen.qml shows its own
   * sentence in place of that chat's composer; the chat stays readable.
   */
  [[nodiscard]] bool isDefaultChatSendingAllowed() const noexcept;

  /**
   * @brief The name of the room of whoever is online now, "BEEP" -- DefaultChatName::title().
   *
   * **Every QML string naming the room takes it as `%1`**, so renaming the
   * room stays one string and its translations. CONSTANT: a language
   * changes at the next start.
   */
  [[nodiscard]] static QString defaultChatTitle();

  /** @brief "BEEP (Everyone)", for the room's row and its conversation's header -- DefaultChatName::titleWithAudience(). */
  [[nodiscard]] static QString defaultChatTitleWithAudience();

  /** @brief How many people a message to the room would reach now -- Core::defaultChatReach(), the recipients' own rule, never the online count. */
  [[nodiscard]] int defaultChatReach() const;

  /** @brief How many bytes of UTF-8 a message to the room may hold now -- Core::maxDefaultChatTextBytes(). */
  [[nodiscard]] int maxDefaultChatBytes() const noexcept;

  /**
   * @brief The size of text in bytes of UTF-8 -- TextRules::utf8Size().
   *
   * **The composer counts with Core's own rule**: the room's counter is
   * maxDefaultChatBytes() minus this, so the number shown and the refusal
   * Core applies can never disagree, as a second count in JavaScript
   * could.
   */
  [[nodiscard]] Q_INVOKABLE int utf8Size( const QString& text ) const;

  /**
   * @brief How long the room's Send waits after a message, in milliseconds -- the pace's interval (DefaultChatConfig::paceIntervalMsecs).
   *
   * **Asked at each send, not a property**: the number is a runtime
   * parameter (`set_parameter`), and the composer reads the one in force
   * when it starts the pause.
   */
  [[nodiscard]] Q_INVOKABLE int defaultChatSendPauseMsecs() const;

  /** @brief The effort level in force, "Normal", "High" or "Max" -- Core::keepaliveConfig().effortLevel. */
  [[nodiscard]] QString effortLevel() const;

  /**
   * @brief Whether the budgets in force are not the level's preset -- "Custom (managed)", read-only on the Settings > Network page.
   *
   * **Derived, not a flag of its own**: an explicit `[Scaling]` budget
   * (`keepaliveBudgetPacketsPerSecond`, `connectionBudget` in `beebeep.rc`,
   * or `--param`/`set_parameter` for a test) overrides the level's preset
   * (KeepaliveConfigStore::setEffortLevel()), so the budgets differing
   * from EffortLevels::keepaliveBudgetFor()/connectionBudgetFor() of the
   * level is exactly "somebody set them by hand".
   */
  [[nodiscard]] bool isEffortLevelManaged() const;

  /** @brief This installation's own TCP listening port -- see Core::localListenPort(). 0 until the network thread has actually started; Settings' Network page (SettingsNetworkScreen.qml). */
  [[nodiscard]] int localListenPort() const;

  /** @brief Whether this installation currently applies a pre-shared network password to new connections -- see Core::useNetworkPassword(). */
  [[nodiscard]] bool localUseNetworkPassword() const;

  /** @brief The administrator's minimum for the network password: -1 for none, else 0 weak, 1 medium, 2 strong -- see Core::minimumPasswordProtection(). */
  [[nodiscard]] int minimumPasswordProtection() const;

  /** @brief Whether this run's network password came from the administrator -- see Core::isNetworkPasswordOverridden(). */
  [[nodiscard]] bool isNetworkPasswordFromAdministrator() const;

  /**
   * @brief How well @p password would protect the network: 0 weak, 1 medium, 2 strong (SmartPasswordProtection).
   *
   * Pure and local: the meter asks at every keystroke, and nothing of the
   * typed password reaches Core before Apply.
   */
  Q_INVOKABLE int passwordProtection( const QString& password ) const;

  /**
   * @brief Asks Core for the saved pre-shared network password, independent of localUseNetworkPassword(); networkPasswordAnswered() brings it.
   *
   * **Deliberately a question, never a property**: the password lives in
   * the secret store, read only when a screen that shows it opens, and
   * kept by that screen no longer than it is open.
   */
  Q_INVOKABLE void requestNetworkPassword();

  /** @brief Whether panic mode (BeeBEEP's logging categories and a named few of Qt's, verbose) is currently persisted as enabled -- see Core::panicModeEnabled(). Only actually applied at this process's own next start, same restart caveat as localUseNetworkPassword(). */
  [[nodiscard]] bool localPanicModeEnabled() const;

  /** @brief Whether a changed E2E key of a contact not verified in person is accepted automatically -- see Core::autoAcceptsE2EKeyChanges(). */
  [[nodiscard]] bool autoAcceptKeyChanges() const;

  /** @brief True while the administrator's rc makes every changed key wait for the person -- see Core::isAutoAcceptKeyChangesLocked(); set before the interface starts, so constant. */
  [[nodiscard]] bool isAutoAcceptKeyChangesLocked() const;

  /** @brief "Always delete data securely" -- Core::deletesSecurely() (`[Security] AlwaysDeleteSecurely`, or the rc's). */
  [[nodiscard]] bool deletesSecurely() const;

  /** @brief True while the rc sets deletesSecurely(): shown with the administrator's mark, not editable. */
  [[nodiscard]] bool isSecureDeleteLocked() const;

  /** @brief Turns "Always delete data securely" on or off (Core::setDeletesSecurely(), refused there while the rc locks it); secureDeleteChanged() follows Core's own signal. */
  Q_INVOKABLE void updateDeletesSecurely( bool on );

  /** @brief Whether a group invitation from someone not our Contact is dropped -- see Core::dropsGroupInvitationsFromNonContacts(). */
  [[nodiscard]] bool dropGroupInvitationsFromNonContacts() const;

  /** @brief Whether a Contact's group invitation is accepted without asking -- see Core::acceptsGroupInvitationsFromContacts(). */
  [[nodiscard]] bool acceptGroupInvitationsFromContacts() const;

  /** @brief The active days a user may go unseen before being removed from the lists, 0 for never -- see Core::inactiveUserDays(). */
  [[nodiscard]] int inactiveUserDays() const;
  /** @brief Core::c_defaultInactiveUserDays: what the switch turned on again starts from. */
  [[nodiscard]] static int defaultInactiveUserDays() noexcept;
  /** @brief Core::c_maxInactiveUserDays: the days field's top. */
  [[nodiscard]] static int maxInactiveUserDays() noexcept;
  /** @brief The remove rule's days copied into each new group, 0 for off -- see Core::groupMemberDays(). */
  [[nodiscard]] int groupMemberDays() const;
  /** @brief Core::c_defaultGroupMemberDays: what the switch turned on again starts from. */
  [[nodiscard]] static int defaultGroupMemberDays() noexcept;

  /** @brief The largest file, in MiB, that downloads without asking from a contact; 0 for no limit -- see Core::autoAcceptMaxSizeMiB(). */
  [[nodiscard]] int autoAcceptMaxSizeMiB() const;

  /** @brief This platform's default for autoAcceptMaxSizeMiB() -- see Core::defaultAutoAcceptMaxSizeMiB(). */
  [[nodiscard]] static int defaultAutoAcceptMaxSizeMiB() noexcept;

  /** @brief Whether the extended profile goes to contacts only -- see Core::isProfileShareContactsOnly(). */
  [[nodiscard]] bool profileShareContactsOnly() const;

  /** @brief Whether our presence status goes to contacts (true) or nobody -- see Core::isStatusSharedWithContacts(). */
  [[nodiscard]] bool statusSharedWithContacts() const;

  /** @brief Our own presence as ShownPresence::keyOf() names it: "" (Available), "busy" or "inCall". */
  [[nodiscard]] QString ownPresence() const;

  /** @brief When our Busy ends, in local time; invalid unless Busy with an end. */
  [[nodiscard]] QDateTime ownBusyEndsAt() const;

  /**
   * @brief The hours a Busy may last, as the menu offers them: the only lengths setBusyForHours() takes.
   *
   * **Deliberately hours only, never "until changed"**: a
   * forgotten Busy always ends by itself.
   */
  [[nodiscard]] static QList<int> busyHoursChoices();

  /** @brief Core's awayAfterMinutes(): minutes without input before Away, 0 never. */
  [[nodiscard]] int awayAfterMinutes() const;

  /**
   * @brief The minutes the page offers: 0 (Never), 5, 10, 15, 30, and the current value if it is none of them (an administrator's 7).
   *
   * The only values updateAwayAfterMinutes() takes.
   */
  [[nodiscard]] QList<int> awayAfterMinutesChoices() const;

  /** @brief True on a computer: Away by itself. **Never on a phone**: backgrounding is its normal state, so its row is hidden there. */
  [[nodiscard]] static bool awayByItself();


  /**
   * @brief The profile fields only the full profile carries, by their console keys ("email", "birthDate", ...) -- ProfileSharing::contactsOnlyFields().
   *
   * HomeScreen.qml marks those fields while profileShareContactsOnly() is
   * true: with the full profile shared with everyone the mark would lie.
   */
  [[nodiscard]] static QStringList contactsOnlyProfileFields();

  [[nodiscard]] static int maxFirstNameLength() noexcept;
  [[nodiscard]] static int maxLastNameLength() noexcept;
  [[nodiscard]] static int maxEmailLength() noexcept;
  [[nodiscard]] static int maxPhoneNumberLength() noexcept;
  [[nodiscard]] static int maxLocationLength() noexcept;
  [[nodiscard]] static int maxInfoLength() noexcept;
  [[nodiscard]] static int maxChatTextLength() noexcept;
  [[nodiscard]] static int pollMaxQuestionLength() noexcept;
  [[nodiscard]] static int pollMaxAnswerLength() noexcept;
  [[nodiscard]] static int pollMinAnswers() noexcept;
  [[nodiscard]] static int pollMaxAnswers() noexcept;
  /** @brief 1 January of BirthDateRules::c_earliestYear as ISO text -- the date picker's first day, so QML never restates it. */
  [[nodiscard]] static QString earliestBirthDate();

  /**
   * @brief Why name can't be saved as a display name or group name, ready to show under the field -- empty if it can.
   *
   * TextRules::validateName() worded for the user; Core applies the very
   * same check when the name is saved, so a field that shows no message
   * never has its save refused.
   */
  [[nodiscard]] Q_INVOKABLE QString nameProblem( const QString& name ) const;

  /**
   * @brief Today by Core's trusted clock as ISO text ("yyyy-MM-dd") -- the birth date's last day.
   *
   * The date picker's latestDate, so the future is never offered; the same
   * day BirthDateRules judges against when updateProfile() saves.
   */
  [[nodiscard]] Q_INVOKABLE QString today() const;

  /**
   * @brief iso_date written the way BeeBEEP's language writes a date in full, with no weekday -- birthDateText( iso_date, languageLocale() ).
   * @return E.g. "2 gennaio 1970" in Italian, "January 2, 1970" in US English; "" for "" or a text that does not read.
   */
  [[nodiscard]] Q_INVOKABLE QString birthDateText( const QString& iso_date ) const;

  /** @brief DurationText::compact() for QML: a length that is over, "4s", "4m,32s". */
  [[nodiscard]] Q_INVOKABLE QString compactDuration( qint64 msecs ) const;
  /** @brief DurationText::clock() for QML: a length that runs, "0:04", "4:12". */
  [[nodiscard]] Q_INVOKABLE QString clockDuration( qint64 msecs ) const;

  /** @brief Milliseconds on a clock no date change moves and that runs while the machine sleeps (BootClock): only a difference of two readings means anything. */
  [[nodiscard]] Q_INVOKABLE qint64 bootMsecs() const noexcept;

  /** @brief The locale of BeeBEEP's language, given at construction (TranslationLoader::locale()). */
  [[nodiscard]] inline QLocale languageLocale() const noexcept { return m_languageLocale; }

  /**
   * @brief The year of this build's own commit minus 2010, BeeBEEP's first year -- the About screen's "%n years of BeeBEEP".
   *
   * **Deliberately the build's date, never the system clock**: a clock
   * set wrong must not turn the line into "3 years" or "60 years", and
   * the build date (ClockGuard's build floor) is the one date a running
   * binary is certain of.
   * @return 0 when the build carries no date, and the line is then not shown.
   */
  [[nodiscard]] int yearsOfBeebeep() const;

  /**
   * @brief birthDateText() for locale.
   *
   * **The locale's long format without its weekday**: a birth date is a
   * day of the year, the weekday it fell on says nothing; the short
   * format's two-digit year would make 1920 and 2020 look the same.
   */
  [[nodiscard]] static QString birthDateText( const QString& iso_date, const QLocale& locale );

  /** @brief True if the database is currently known to be unusable -- see Core::isDatabaseUnavailable(). Main.qml shows a recovery screen instead of Shell/FirstRunScreen while this is true. */
  [[nodiscard]] bool isDatabaseUnavailable() const;

  /** @brief True only when isDatabaseUnavailable() is true specifically because of a wrong password -- see Core::isDatabaseWrongPassword(). The one case the recovery screen offers a fresh start for. */
  [[nodiscard]] bool isDatabaseWrongPassword() const;

  /** @brief Core::databaseOpenFailure() as its word; "" for None. */
  [[nodiscard]] QString databaseOpenFailure() const;

  /** @brief newerVersionPage() when one is known, else the site's download page. */
  [[nodiscard]] QString downloadPage() const;

  /** @brief True while the database stays closed because its password could not be saved in the OS keyring -- see Core::isDatabasePasswordUnsavedInKeyring(). Shell.qml's banner says it. */
  [[nodiscard]] bool isDatabasePasswordUnsaved() const;

  /** @brief True while the database stays closed because its password could not be read from the OS keyring -- see Core::isDatabasePasswordUnreadableInKeyring(). Shell.qml's banner says it; never the recovery screen. */
  [[nodiscard]] bool isDatabasePasswordUnreadable() const;

  /** @brief True while the network is down because this installation's E2E identity could not be read -- see Core::isIdentityUnavailable(). Main.qml shows IdentityUnavailableScreen instead of Shell/FirstRunScreen while this is true. */
  [[nodiscard]] bool isIdentityUnavailable() const;

  /** @brief True while the data folder was found not writable at the start -- see Core::isDataFolderUnwritable(). Shell.qml's banner on top while true. */
  [[nodiscard]] bool isDataFolderUnwritable() const;

  /** @brief True while the settings file is read-only -- see Core::isSettingsFileUnwritable(). Shell.qml's banner on top while true. */
  [[nodiscard]] bool isSettingsFileUnwritable() const;

  /** @brief The read-only settings file, native separators -- what its banner names. */
  [[nodiscard]] QString settingsFile() const;

  /** @brief Settings > Data's Archive, oldest first: each entry a map of name, when (a date), reason (its word: "newKeys", "startFresh", "restore", "secretsUnreadable") and bytes -- see Core::setAsideEntries(). */
  [[nodiscard]] QVariantList archiveEntries() const;

  /** @brief Deletes the archive's entry named name, as the person confirmed -- see Core::deleteSetAside(). */
  Q_INVOKABLE void deleteArchiveEntry( const QString& name );

  /** @brief Why the network did not start, Core::networkStartProblem() as its word; "" while it did. Shell.qml's banner on top, naming the cause, while not empty. */
  [[nodiscard]] QString networkStartProblem() const;

  /** @brief The discovery port held by another program while networkStartProblem() is "discoveryPortBusy"; 0 otherwise. */
  [[nodiscard]] int networkStartProblemPort() const;

  /** @brief The data folder the start checked, native separators -- what the banner names. */
  [[nodiscard]] QString dataFolder() const;

  /** @brief True while the database holds its writes in memory for lack of disk space -- see Core::isLowDiskSpace(). Shell.qml's banner on top while true. */
  [[nodiscard]] bool isLowDiskSpace() const;
  /** @brief Core::isLowDiskOwnMessagesLost(): the low-disk banner says the user's own messages were lost. */
  [[nodiscard]] bool isLowDiskOwnMessagesLost() const;

  /** @brief True while voice notes and pictures' previews cannot be kept this start -- see Core::isCacheUnavailable(). */
  [[nodiscard]] bool isCacheUnavailable() const;

  /** @brief Core::newerVersion(), read live. */
  [[nodiscard]] QString newerVersion() const;

  /** @brief Core::newerVersionPage(), read live. */
  [[nodiscard]] QString newerVersionPage() const;

  /** @brief Core::showsNewerVersionBanner(), read live. */
  [[nodiscard]] bool isNewerVersionBannerShown() const;

  /** @brief Where another installation last presented this identity under another key (an address, or "Bluetooth"); empty when nothing is to say. Shell.qml's banner on top while not empty. */
  [[nodiscard]] inline const QString& identityInUsePlace() const noexcept { return m_identityInUsePlace; }

  /**
   * @brief Whether what identityInUsePlace() names is a copy of this installation (our key, another run) rather than another key: the banner's text follows it.
   *
   * **Another key wins** once both were seen in this run: that is the
   * warning about security, and a copy cannot hide it.
   */
  [[nodiscard]] inline bool isIdentityInUseCopy() const noexcept { return m_isIdentityInUseCopy; }

  /**
   * @brief "Use a separate identity on this computer", after its confirmation: Core makes this data folder a new
   * identity for the next start, then restartRequested() asks the application to start again (Main.cpp).
   */
  Q_INVOKABLE void useSeparateIdentity();

  /**
   * @brief Whether the banner offers "Use a separate identity" on the system named os (QSysInfo::productType()'s words).
   *
   * The offer ends in the application starting again by itself: every desktop does it, Android through BeeRestart
   * (proved on a phone); **iOS cannot start an app again**, so there the offer is never made.
   */
  [[nodiscard]] static bool separateIdentityOfferedOn( const QString& os ) noexcept;
  /** @brief separateIdentityOfferedOn() for this system. */
  [[nodiscard]] static bool isSeparateIdentityOffered() noexcept;

  /**
   * @brief True while the system clock looks wrong -- Core::clockLooksWrong(), read live.
   *
   * **Read live, never cached from the signal**: the first verdict is
   * reached while the core starts, before this controller exists, so
   * Core::clockStateChanged() is only the reason to read again.
   */
  [[nodiscard]] bool clockLooksWrong() const;

  /** @brief ClockGuard's broken floor as its word: "Build", "Stored" or "None". */
  [[nodiscard]] QString clockFloor() const;

  /** @brief The system clock's date in full, in BeeBEEP's language, no weekday. */
  [[nodiscard]] QString clockSystemDateText() const;

  /** @brief The broken floor's date in full: the build date for "Build", the stored floor for "Stored"; "" when nothing is broken. */
  [[nodiscard]] QString clockFloorDateText() const;

  /** @brief The build date as ISO "yyyy-MM-dd", the earliest "Set the time" accepts; "1900-01-01" for a build with none. */
  [[nodiscard]] QString clockEarliestDate() const;

  /** @brief BeeBEEP's own idea of now as {date: "yyyy-MM-dd", hour, minute}, local time, at the next whole minute -- where "Set the time" starts. */
  [[nodiscard]] Q_INVOKABLE QVariantMap clockNow() const;

  /**
   * @brief "Use this time": the local date and time the person set, handed to Core::acceptUserClockTime(); clockTimeAnswered() says whether it was taken.
   *
   * Not a valid time is answered at once, refused; below the build date
   * Core refuses it, and nothing changed.
   */
  Q_INVOKABLE void setClockTime( const QString& iso_date, int hour, int minute );

  /** @brief "The clock is right": Core::confirmSystemClock(), which refuses it below the build date. */
  Q_INVOKABLE void confirmSystemClock();

  /**
   * @brief Every address another machine could connect to, so a colleague outside this LAN's own broadcast/multicast reach can still be told how to connect.
   *
   * Deliberately *every* such address, both families, not just one "best
   * guess" -- which one a remote colleague can actually reach depends on
   * their own network position, not something this installation can
   * determine from its own side alone: **a VPN's included** (a colleague
   * on the same Tailscale reaches it there), after the LAN's own
   * (NetworkInterfaceFilter::isPeerInterface()). Never a loopback or a
   * link-local one (`fe80::...%utun2`: meaningless without this machine's
   * interface), nor one an interface down reports, and each address once
   * (an iPhone listed its Wi-Fi's twice). A plain invokable, not a
   * Q_PROPERTY: this machine's own interface set essentially never changes
   * mid-session, and re-querying QNetworkInterface directly here (rather
   * than reaching into Core, which has no business owning this
   * local-machine-only concern) needs no change-notification machinery to
   * be useful -- SettingsNetworkScreen.qml just calls it once per page open.
   * @return The addresses as plain strings (QHostAddress::toString()), the LAN's interfaces first.
   */
  [[nodiscard]] Q_INVOKABLE QStringList localReachableAddresses() const;
  /** @brief localReachableAddresses()'s choice over interfaces described (LocalInterface::fromSystem(), or a test's list). */
  [[nodiscard]] static QStringList reachableAddresses( const QList<LocalInterface>& interfaces );

  /**
   * @brief Best single guess at "the" address a friend should connect to, for MyProfileScreen.qml's and YouScreen.qml's headline "your address" line -- localReachableAddresses()'s deliberately-plural sibling, trading precision for a one-line answer.
   *
   * Unlike localReachableAddresses() above, a profile screen has room for
   * exactly one value, so this ranks candidates on two independent axes --
   * an interface peers can be on over one they cannot
   * (NetworkInterfaceFilter::isPeerInterface(), the rule discovery uses:
   * not `QNetworkInterface::Virtual` **and** not a VPN's, container's or
   * bridge's by name -- `tun0`, `utun`, `docker0`, `vethXXX` --, since a
   * VPN's tunnel is not always Virtual in Qt's sense: a phone's `tun0`
   * came first and showed its 100.64.0.1), and IPv4 over IPv6 (still
   * the common case for a home/office LAN peer-to-peer connection) --
   * always excluding loopback and link-local (an IPv6 link-local address
   * needs a zone id that means nothing to another machine anyway).
   * *Real* outranks *IPv4* when the two disagree: a real interface's own
   * IPv6 is tried before a virtual interface's IPv4, since a virtual
   * adapter's address is almost never externally reachable at all,
   * regardless of protocol. Four tiers in order -- real IPv4 (returned
   * immediately, stops looking), real IPv6, virtual IPv4, any address at
   * all -- rather than ever returning empty while localReachableAddresses()
   * itself isn't: a wrong guess here is still more useful than a blank
   * field, and the full list on Settings' Network page (SettingsNetworkScreen.qml)
   * is right there for when the guess doesn't match reality.
   * @return The best-guess address as a plain string, or empty if this machine reports no usable address at all.
   */
  [[nodiscard]] Q_INVOKABLE QString localPrimaryNetworkAddress() const;
  /** @brief localPrimaryNetworkAddress()'s choice over interfaces described (LocalInterface::fromSystem(), or a test's list). */
  [[nodiscard]] static QString primaryNetworkAddress( const QList<LocalInterface>& interfaces );

  /**
   * @brief Replaces every field of the local user's own profile and persists/re-announces it -- see Core::updateLocalProfile().
   * @param display_name The name shown to everyone; one TextRules::validateName() refuses keeps the saved one.
   * @param first_name Optional; empty clears it.
   * @param last_name Optional; empty clears it.
   * @param email Optional, shown to peers as typed; empty clears it.
   * @param phone_number Optional, shown to peers as typed; empty clears it.
   * @param location Optional free text; empty clears it.
   * @param info Optional free text about the person; empty clears it.
   * @param color_hex Must be one of availableColors() -- HomeScreen.qml's own color picker is a fixed swatch grid, never free-form text entry, so there is no invalid-hex case to reject here.
   * @param birth_date_iso "" clears the birth date, "yyyy-MM-dd" sets it; a date BirthDateRules refuses (by the trusted clock) keeps the saved one, as a refused display name does, and every other field is still saved.
   */
  Q_INVOKABLE void updateProfile( const QString& display_name, const QString& first_name, const QString& last_name,
                                   const QString& email, const QString& phone_number, const QString& location, const QString& info,
                                   const QString& color_hex, const QString& birth_date_iso );

  /**
   * @brief Replaces the local user's own preferences and persists/re-announces them -- see Core::updateLocalPreferences().
   */
  Q_INVOKABLE void updatePreferences( bool participates_in_default_chat, bool accepts_file_transfers, bool accepts_voice_messages );

  /**
   * @brief Changes only the local user's relay mode and persists/re-announces it -- see Core::updateLocalPreferences().
   *
   * **Deliberately separate from updatePreferences()**: Settings shows the
   * relay mode on its own page from the Network section
   * (RelayModeScreen.qml), not next to the three preference switches, so
   * neither control has to pass the other's current value along.
   * @param relay_mode "Off", "ContactsOnly" or "Everyone"; anything else changes nothing.
   */
  Q_INVOKABLE void updateRelayMode( const QString& relay_mode );

  /**
   * @brief Sets and saves the effort level -- Core::setEffortLevel( level, true ), `[Network] EffortLevel`.
   *
   * Refused while isEffortLevelManaged(): an administrator's budgets are
   * the administrator's channel, a user neither chooses nor leaves them.
   * @param level "Normal", "High" or "Max"; anything else changes nothing.
   */
  Q_INVOKABLE void setEffortLevel( const QString& level );

  /**
   * @brief Applies the "Use network password" toggle and the password field together, same whole-form-at-once shape as updateProfile()/updatePreferences().
   *
   * A thin QML-facing wrapper around Core::updateNetworkPassword() --
   * ConsoleServer's own `set_network_password` command calls the same Core
   * method directly, so the "did anything actually change" comparison and
   * the live-restart-if-so trigger (Core::restartNetworkServices()) live
   * in exactly one place, not duplicated between the QML and console
   * paths. On an actual change this also emits networkPasswordSettingsChanged()
   * -- QML's own signal, not something Core needs to know about.
   * @param use_network_password False: the network is not sealed by a password; the password field is then not applied.
   * @param password Raw user input; Core::setNetworkPassword() applies
   * `trimmed()` to it, never `simplified()` -- see that method's own doc
   * comment for why.
   */
  Q_INVOKABLE void updateNetworkPassword( bool use_network_password, const QString& password );

  /**
   * @brief Applies the panic-log toggle -- see Core::setPanicModeEnabled().
   *
   * Same "did it actually change" comparison updateNetworkPassword() does
   * itself, for the same reason: this is a local Core setting persisted
   * through `mp_settings`, not a User field with its own equality check to
   * lean on.
   */
  Q_INVOKABLE void updatePanicMode( bool enabled );

  /** @brief True in a build with the BeeBEEP 5.x bridge (`BEEBEEP_USE_LEGACY_BRIDGE`); SettingsNetworkScreen.qml shows the toggle only then. */
  [[nodiscard]] bool legacyBridgeAvailable() const noexcept;

  /** @brief Whether this installation talks to BeeBEEP 5.x peers -- see Core::legacyBridgeEnabled(); always false in a build without the bridge. */
  [[nodiscard]] bool legacyBridgeEnabled() const;

  /**
   * @brief Applies the BeeBEEP 5.x toggle -- see Core::setLegacyBridgeEnabled(), which also restarts the network.
   */
  Q_INVOKABLE void updateLegacyBridgeEnabled( bool enabled );

  /** @brief Where received files go, as a native path -- Core::downloadFolder(). */
  [[nodiscard]] QString downloadFolder() const;

  /** @brief downloadFolder() as a local file URL, for FolderDialog.currentFolder. */
  [[nodiscard]] QUrl downloadFolderUrl() const;

  /** @brief The person's home folder as a local file URL: where a file dialog opens first, whatever folder the process started in. */
  [[nodiscard]] static QUrl homeFolderUrl();

  /** @brief Whether no folder was chosen: the system Downloads folder -- Core::isDownloadFolderDefault(). */
  [[nodiscard]] bool isDownloadFolderDefault() const;

  /**
   * @brief Saves the folder received files go to -- Core::setDownloadFolder(); desktop only, the mobile apps keep their own documents area.
   * A folder the system runs at sign-in (SignInFolders) is refused here
   * with a word in the snackbar (notificationReceived()), as Core refuses
   * it: the person learns why the row did not change.
   * @param folder_url A local folder URL, as FolderDialog.selectedFolder gives it; an empty or non-local URL changes nothing.
   */
  Q_INVOKABLE void setDownloadFolder( const QUrl& folder_url );

  /** @brief Goes back to the system Downloads folder. */
  Q_INVOKABLE void resetDownloadFolder();

  /** @brief Whether Bonjour discovery is on -- Core::useBonjour() (`[Network] UseBonjour`). */
  [[nodiscard]] bool useBonjour() const;

  /**
   * @brief Turns Bonjour discovery on or off, saved and applied live -- Core::setUseBonjour().
   */
  Q_INVOKABLE void updateUseBonjour( bool enabled );

  /** @brief Whether this device goes on the air over Bluetooth between searches when it may -- Core::isBluetoothAlwaysOnEnabled() (`[Network] BluetoothAlwaysOn`). */
  [[nodiscard]] bool bluetoothAlwaysOn() const;

  /** @brief BluetoothDefaults::c_isExperimental: true on a desktop. */
  [[nodiscard]] static constexpr bool bluetoothExperimental() noexcept { return BluetoothDefaults::c_isExperimental; }

  /**
   * @brief Switches always-on Bluetooth on or off, saved and applied at once -- Core::setBluetoothAlwaysOnEnabled().
   */
  Q_INVOKABLE void updateBluetoothAlwaysOn( bool enabled );

  /**
   * @brief The Bluetooth bar's "Don't use Bluetooth": updateUsesBluetooth( false ), the one switch for all of it.
   *
   * **Deliberately not the search's switch nor always-on's**: those two are
   * choices of their own, kept for when Bluetooth is used again. The
   * caller's line says where that is.
   */
  Q_INVOKABLE void stopUsingBluetooth();

  /** @brief Who may recognise this device over Bluetooth, as Core::bluetoothRecognisedBy()'s word: "Nobody", "Contacts", "ContactsAndGroupMembers" or "Everyone". */
  [[nodiscard]] QString bluetoothRecognisedBy() const;
  /** @brief What bluetoothRecognisedBy() says on this device until the person chooses (BluetoothDefaults::c_recognisedByDefault): the choice marked as the default. */
  [[nodiscard]] static QString bluetoothRecognisedByDefault();

  /**
   * @brief Sets who may recognise this device over Bluetooth by its word -- Core::setBluetoothRecognisedBy(); an unknown word is ignored.
   */
  Q_INVOKABLE void updateBluetoothRecognisedBy( const QString& recognised_by );

  /** @brief Whether strangers' BEEPs over Bluetooth are heard -- Core::hearsPeopleNearbyOverBluetooth() (`[Privacy] HearPeopleNearbyOverBluetooth`, or the rc's). */
  [[nodiscard]] bool hearsPeopleNearbyOverBluetooth() const;
  /** @brief True while the rc sets hearsPeopleNearbyOverBluetooth(): shown with the administrator's mark, not editable. */
  [[nodiscard]] bool isHearPeopleNearbyLocked() const;
  /** @brief Core::setHearsPeopleNearbyOverBluetooth(), saved; refused while locked. */
  Q_INVOKABLE void updateHearsPeopleNearbyOverBluetooth( bool hears );

  /** @brief Whether businesses' announcements over Bluetooth are shown in BEEP, and relayed -- Core::showsBusinessesAnnouncements(). */
  [[nodiscard]] bool showsBusinessesAnnouncements() const;
  /** @brief True while the rc sets showsBusinessesAnnouncements(). */
  [[nodiscard]] bool isShowBusinessesLocked() const;
  /** @brief Core::setShowsBusinessesAnnouncements(), saved; refused while locked. */
  Q_INVOKABLE void updateShowsBusinessesAnnouncements( bool shows );

  /** @brief Core::beepDistanceOverBluetooth(). */
  [[nodiscard]] QString beepDistanceOverBluetooth() const;
  /** @brief True while the rc sets meshPublicBeepHopLimit. */
  [[nodiscard]] bool isBeepDistanceLocked() const;
  /** @brief Core::setBeepDistanceOverBluetooth(), saved; another word or a lock refuses it. */
  Q_INVOKABLE void updateBeepDistanceOverBluetooth( const QString& word );
  /** @brief Core::earlierBeepsOverBluetooth(): 0, 5, 10, 20, or a number the rc or a --param gives. */
  [[nodiscard]] int earlierBeepsOverBluetooth() const;
  /** @brief True while the rc sets earlierBeepsOverBluetooth(): shown with the administrator's mark, not editable. */
  [[nodiscard]] bool isEarlierBeepsLocked() const;
  /** @brief Core::setEarlierBeepsOverBluetooth(), saved; refused for another number or while locked. */
  Q_INVOKABLE void updateEarlierBeepsOverBluetooth( int beeps );

  /** @brief See the blockedBusinesses property. */
  [[nodiscard]] QVariantList blockedBusinesses() const;
  /** @brief Core::unblockVenue() for the entry whose `id` is id; an id that is not one is ignored. */
  Q_INVOKABLE void unblockBusiness( const QString& id );

  /** @brief Whether IPv6 is preferred over IPv4 for a peer reachable over both -- Core::preferIPv6() (`[Network] PreferIPv6`). */
  [[nodiscard]] bool preferIPv6() const;

  /**
   * @brief Prefers IPv6 or IPv4, saved and applied from the next link on -- Core::setPreferIPv6() (the IPv6 announce at startup follows at the next start).
   */
  Q_INVOKABLE void updatePreferIPv6( bool prefer_ipv6 );

  /**
   * @brief Turns automatic acceptance of changed E2E keys on or off -- see Core::setAutoAcceptE2EKeyChanges().
   */
  Q_INVOKABLE void updateAutoAcceptKeyChanges( bool enabled );

  /**
   * @brief Turns dropping group invitations from non-Contacts on or off -- see Core::setDropGroupInvitationsFromNonContacts().
   * @param enabled True to drop them.
   */
  Q_INVOKABLE void updateDropGroupInvitationsFromNonContacts( bool enabled );

  /**
   * @brief Turns accepting Contacts' group invitations without asking on or off -- see Core::setAcceptGroupInvitationsFromContacts().
   * @param enabled True to accept them by itself.
   */
  Q_INVOKABLE void updateAcceptGroupInvitationsFromContacts( bool enabled );

  /**
   * @brief Sets the active days before an unseen user is removed from the lists, 0 for never -- see Core::setInactiveUserDays().
   * @param days Clamped to [0, maxInactiveUserDays].
   */
  Q_INVOKABLE void updateInactiveUserDays( int days );

  /**
   * @brief Sets the remove rule's days copied into each new group, 0 for off -- see Core::setGroupMemberDays().
   */
  Q_INVOKABLE void updateGroupMemberDays( int days );

  /**
   * @brief Whether chat_id is muted -- see Core::isChatMuted().
   * @param chat_id The chat, as ChatListModel's chatId role gives it.
   * @return True if its notifications are held.
   */
  Q_INVOKABLE bool isChatMuted( VNumber chat_id ) const;

  /**
   * @brief Mutes or unmutes chat_id -- see Core::setChatMuted(); chatMutedChanged() follows on a real change.
   * @param chat_id The chat.
   * @param muted True to mute it.
   */
  Q_INVOKABLE void setChatMuted( VNumber chat_id, bool muted );

  /**
   * @brief Whether chat_id is under "Archive" -- see Core::isChatArchived(): archived by hand, or its peer hidden.
   * @param chat_id The chat, as ChatListModel's chatId role gives it.
   */
  Q_INVOKABLE bool isChatArchived( VNumber chat_id ) const;

  /** @brief Whether the local user archived chat_id -- see Core::isChatArchivedByHand(); what Unarchive can undo. */
  Q_INVOKABLE bool isChatArchivedByHand( VNumber chat_id ) const;

  /**
   * @brief Archives or unarchives chat_id by hand -- see Core::setChatArchived(); chatArchivedChanged() follows on a real change.
   * @param chat_id The chat.
   * @param archived True to archive it.
   */
  Q_INVOKABLE void setChatArchived( VNumber chat_id, bool archived );

  /**
   * @brief Deletes every message of chat_id from this installation -- the chat's details, "Delete conversation"; see Core::clearChat().
   * @param chat_id The chat.
   */
  Q_INVOKABLE void clearChat( VNumber chat_id );

  /**
   * @brief Whether user_id's identity is blocked -- see Core::isUserBlocked().
   * @param user_id A listed peer.
   * @return True if its connections are refused.
   */
  Q_INVOKABLE bool isUserBlocked( VNumber user_id ) const;

  /**
   * @brief Blocks user_id -- Core::blockUser(); UserListModel's isBlocked role follows.
   * @param user_id A listed peer, never the local user.
   * @param empties_kept_data True to delete the private chat's messages, the photo and the profile's details too.
   * @param removes_from_groups True to take them out of administeredGroupsWith() too.
   */
  Q_INVOKABLE void blockUser( VNumber user_id, bool empties_kept_data, bool removes_from_groups );

  /** @brief Unblocks user_id -- Core::unblockUser(). */
  Q_INVOKABLE void unblockUser( VNumber user_id );

  /** @brief The names of the groups administered here with user_id among the members, in order. */
  [[nodiscard]] Q_INVOKABLE QStringList administeredGroupsWith( VNumber user_id ) const;

  /**
   * @brief Takes user_id off the lists -- Core::removeFromList(), the person's page and the users list's row menu; removedFromList() once done.
   * **Deliberately no answer on a refusal**: the interface offers it only when
   * Core would take it (offline, not blocked); a refusal in between -- they
   * linked meanwhile -- leaves the person where they were, the entry muted.
   * @param user_id A listed peer, never the local user.
   * @param display_name The name the caller shows, for the notice.
   */
  Q_INVOKABLE void removeFromList( VNumber user_id, const QString& display_name );

  /**
   * @brief Sets the largest file, in MiB, that downloads without asking from a contact (0 for no limit) -- see Core::setAutoAcceptMaxSizeMiB().
   */
  Q_INVOKABLE void updateAutoAcceptMaxSizeMiB( int size_mib );

  /**
   * @brief Sets who gets the extended profile details -- Core::setProfileShareContactsOnly().
   * @param contacts_only True for contacts only, false for everyone.
   */
  Q_INVOKABLE void updateShareMode( bool contacts_only );

  /** @brief Sets who sees our presence status -- Core::setStatusSharedWithContacts(); shareModesChanged() follows. */
  Q_INVOKABLE void updateStatusShare( bool contacts );

  /** @brief Busy for hours, one of busyHoursChoices(); any other number is refused, nothing set. */
  Q_INVOKABLE void setBusyForHours( int hours );

  /** @brief Available again: Busy ends now. */
  Q_INVOKABLE void setAvailable();

  /** @brief Sets Core's awayAfterMinutes(), one of awayAfterMinutesChoices(); any other number is refused, nothing set. */
  Q_INVOKABLE void updateAwayAfterMinutes( int minutes );

  /**
   * @brief Sets png_bytes, the crop screen's square (AvatarCropper::crop()), as the local user's own new avatar -- see Core::updateLocalAvatar().
   *
   * **Bytes, never a file**: the person's photo goes from the crop to the
   * profile in memory. Empty changes nothing, with a warning.
   */
  Q_INVOKABLE void updateAvatar( const QByteArray& png_bytes );

  /** @brief Takes the local user's own picture away, the initials again -- see Core::removeLocalAvatar(). */
  Q_INVOKABLE void removeAvatar();

  /**
   * @brief Records that the local user has gone through the first-run review screen -- see Core::confirmLocalProfile(). Call unconditionally on that screen's "Get started", even if no field was actually edited.
   * @param network_password The network password typed there, saved as Settings > Network saves it with the switch on, before
   * anything is heard or sent; empty for none. Refused (the store, the administrator's minimum), nothing is confirmed and
   * firstRunNetworkPasswordNotSaved() says so -- CoreClient::confirmLocalProfile().
   */
  Q_INVOKABLE void confirmLocalProfile( const QString& network_password = QString() );

  /** @brief "Not now" on the bar of a newer BeeBEEP: Core::dismissNewerVersion(). */
  Q_INVOKABLE void dismissNewerVersion();

  /** @brief Abandons the database that currently won't open and starts a brand new one -- see Core::startFreshDatabase(). The recovery screen's way out of a wrong password. */
  Q_INVOKABLE void startFreshDatabase();

  /** @brief "Start with new keys" while databaseOpenFailure is "keyMissing" -- see Core::startWithNewKeys(); newKeysSetAside() answers. */
  Q_INVOKABLE void startWithNewKeys();

  /** @brief "Try again" while databaseOpenFailure is "cannotOpen": the same password, the same folder -- see Core::retryDatabaseOpen(). */
  Q_INVOKABLE void retryDatabaseOpen();

  /**
   * @brief Searches the ways Find users' switches say, all under one shared timeout -- see Core::searchUsersAgain().
   *
   * The one action of Find users' Search button, the Users list pulled
   * down and the first-contact panel's "Search again" -- isSearching()
   * drives the button's own "Search"/"Searching..." label and enabled
   * state, so this controller needs no per-mechanism start/stop pair.
   *
   * **Bluetooth asks first**: with its switch on, the search goes through
   * bluetoothGate() -- at once when allowed, after the system's question
   * when never asked. **Deliberately the other ways still go when it is
   * refused**: the network finds the colleagues it can; bluetoothRefusal()
   * says where to allow Bluetooth under the switch, and the bar on top
   * (isBluetoothBarShown()) while it lasts. Asked here, at the moment of use, not at the start, as WhatsApp
   * and Telegram ask for what a feature needs when it is first used.
   */
  Q_INVOKABLE void searchUsersAgain();

signals:
  /** @brief Emitted whenever anything about the local user's own profile, preferences, or avatar changes. */
  void localIdentityChanged();

  /** @brief Emitted whenever isOnline's underlying NetworkMonitor state actually changes. */
  void onlineStateChanged();

  /** @brief Relays Core::searchStarted() and Core::searchCompleted() -- fired whenever isSearching()'s value flips either way. */
  void isSearchingChanged();

  /** @brief One of Find users' kept switches changed (relays Core::searchMechanismsChanged()). */
  void searchMechanismsChanged();

  /** @brief bluetoothRefusal() changed. */
  void bluetoothRefusalChanged();

  /** @brief bluetoothSearchProblem() or its warning changed (relays Core::bluetoothSearchProblemChanged()). */
  void bluetoothSearchProblemChanged();

  /** @brief isBluetoothBarShown(), bluetoothBarText() or bluetoothBarOpensSettings() may have changed. */
  void bluetoothBarChanged();
  /** @brief isLocalNetworkBarShown() may have changed. */
  void localNetworkBarChanged();
  /** @brief isLegacyOwnProfileSeen() turned true. */
  void legacyOwnProfileSeenChanged();

  /** @brief isSearchingForPeers() flipped. */
  void searchingForPeersChanged();

  /** @brief startTab() has been decided -- once in a run. */
  void startTabChanged();

  /** @brief hasConnectionProblems() may have flipped (relays Core::connectionProblemsChanged()). */
  void connectionProblemsChanged();

  /** @brief isDefaultChatSendingAllowed() flipped (relays Core::defaultChatSendingChanged()). */
  void defaultChatSendingChanged();

  /** @brief maxDefaultChatBytes() changed (relays Core::maxDefaultChatTextBytesChanged()). */
  void maxDefaultChatBytesChanged();

  /** @brief defaultChatReach() changed (relays Core::defaultChatReachChanged()). */
  void defaultChatReachChanged();

  /** @brief effortLevel() or isEffortLevelManaged() may have changed (relays Core::keepaliveConfigChanged()). */
  void effortLevelChanged();

  /** @brief Relays Core::localListenPortChanged(). */
  void localListenPortChanged();

  /** @brief Emitted by updateNetworkPassword() when it actually changed either value -- see that method's own doc comment. */
  void networkPasswordSettingsChanged();
  /** @brief Emitted by updateNetworkPassword() when the secret store refused the password: nothing changed, the switch included, and the Settings page says so. */
  void networkPasswordNotSaved();
  /** @brief Emitted by confirmLocalProfile() when the first run's network password was not kept: the profile is not confirmed, and the screen says why. */
  void firstRunNetworkPasswordNotSaved();

  /** @brief Emitted by updatePanicMode() when it actually changed the value. */
  void panicModeSettingChanged();
  void legacyBridgeEnabledChanged();

  /** @brief downloadFolder() changed (relays Core::downloadFolderChanged()). */
  void downloadFolderChanged();

  /** @brief useBonjour() changed (relays Core::bonjourEnabledChanged()). */
  void bonjourChanged();

  /** @brief bluetoothAlwaysOn() or bluetoothRecognisedBy() changed (relays Core::bluetoothAlwaysOnSettingsChanged()). */
  void bluetoothAlwaysOnSettingsChanged();

  /** @brief isBluetoothAllowed() changed. */
  void bluetoothAllowedChanged();

  /** @brief preferIPv6() changed (relays Core::preferIPv6Changed()). */
  void preferIPv6Changed();

  /** @brief Emitted by updateAutoAcceptKeyChanges() when it actually changed the value. */
  void autoAcceptKeyChangesChanged();

  /** @brief deletesSecurely() or isSecureDeleteLocked() may have changed (relays Core::secureDeleteChanged()). */
  void secureDeleteChanged();

  /** @brief Emitted by updateDropGroupInvitationsFromNonContacts() when it actually changed the value. */
  void dropGroupInvitationsFromNonContactsChanged();

  /** @brief Emitted by updateAcceptGroupInvitationsFromContacts() when it actually changed the value. */
  void acceptGroupInvitationsFromContactsChanged();

  /** @brief Emitted whenever Core's inactiveUserDays() changes, from here or from the console. */
  void inactiveUserDaysChanged();

  /** @brief Emitted whenever Core's groupMemberDays() changes. */
  void groupMemberDaysChanged();

  /**
   * @brief Emitted once per inactive-user sweep that removed somebody from the lists: "%n contacts not seen for %1 days were removed", for the snackbar.
   * @param text The notice, translated.
   */
  void inactiveUsersRemovedNotice( const QString& text );

  /**
   * @brief A person taken off the lists by removeFromList(), hidden or erased: their page goes back, the snackbar says it.
   * @param user_id Who.
   * @param text "%1 is no longer in your list", translated.
   */
  void removedFromList( VNumber user_id, const QString& text );

  /**
   * @brief Relays Core::chatMutedChanged() -- ConversationScreen.qml's bell follows it.
   * @param chat_id The chat.
   * @param muted Its new state.
   */
  void chatMutedChanged( VNumber chat_id, bool muted );

  /**
   * @brief Relays Core::chatArchivedChanged() -- ConversationScreen.qml's archive button follows it.
   * @param chat_id The chat.
   * @param archived Its new state, Core::isChatArchived().
   */
  void chatArchivedChanged( VNumber chat_id, bool archived );

  /** @brief Emitted by updateAutoAcceptMaxSizeMiB() when it actually changed the value. */
  void autoAcceptMaxSizeMiBChanged();

  /** @brief Emitted by updateShareMode() when it actually changed a value. */
  void shareModesChanged();

  /** @brief Relays Core::ownPresenceStatusChanged(): ownPresence() or ownBusyEndsAt() changed. */
  void ownPresenceChanged();

  /** @brief Relays Core::awayAfterMinutesChanged(). */
  void awayAfterMinutesChanged();

  /** @brief Relays Core::databaseAvailabilityChanged(). */
  void databaseAvailabilityChanged();

  /**
   * @brief setClockTime()'s answer, once Core has judged the time: the clock's properties already say what follows from it.
   * @param accepted False when the time was refused, nothing changed.
   */
  void clockTimeAnswered( bool accepted );

  /**
   * @brief requestNetworkPassword()'s answer.
   * @param password The saved password, empty if none was ever saved.
   */
  void networkPasswordAnswered( const QString& password );

  /** @brief Relays Core::databaseNewKeysSetAside(): the recovery screen closes the window (the next start makes new keys). */
  void newKeysSetAside( bool done );

  /** @brief Relays Core::databaseRetryRefused(): retryDatabaseOpen() still cannot open the file. */
  void databaseRetryRefused();

  /** @brief Relays Core::identityAvailabilityChanged(). */
  void identityAvailabilityChanged();

  /** @brief Relays Core::dataFolderAccessChanged(). */
  void dataFolderAccessChanged();

  /** @brief Relays Core::settingsFileAccessChanged(). */
  void settingsFileAccessChanged();

  /** @brief Relays Core::setAsideEntriesChanged(). */
  void archiveEntriesChanged();

  /** @brief Relays Core::networkStartProblemChanged(). */
  void networkStartProblemChanged();

  /** @brief Relays Core::lowDiskSpaceChanged(). */
  void lowDiskSpaceChanged();

  /** @brief Relays Core::cacheAvailabilityChanged(). */
  void cacheAvailabilityChanged();

  /** @brief Relays Core::newerVersionChanged(). */
  void newerVersionChanged();

  /** @brief A separate identity is ready for the next start: the application quits and starts again (Main.cpp). */
  void restartRequested();

  /** @brief identityInUsePlace() changed. */
  void identityInUseChanged();

  /** @brief Relays Core::clockStateChanged(): the clock's verdict changed, every clock property is read again. */
  void clockStateChanged();

  /**
   * @brief Relays Core::notificationRaised() to QML as plain text -- a transient event, not a property.
   *
   * Only Notification::Type::System exists today (see Notification.h's
   * own class comment) -- text is already translated by Core itself, so
   * this signal carries just the human-readable string, nothing QML would
   * need to branch on by type yet.
   */
  void notificationReceived( const QString& text );

private:
  /** @brief A trigger of the searching line (see isSearchingForPeers()): on, and the timer running. */
  void startSearchingLine();

  /** @brief The searching line's timer: off once SmartSearchingLine says so, and the timer stops. */
  void evaluateSearchingLine();

  /** @brief Bluetooth refused, for a search or allowBluetooth(): the refusal is said, and for a search the other ways search. */
  void onBluetoothDenied();

  /** @brief Tells Core the permission's fact and keeps isBluetoothAllowed() with it. */
  void setBluetoothAllowed( bool allowed );

  /** @brief Decides startTab() from the chats that hold a message and the 5.x archives, once both are stored. */
  void decideStartTab();

  /** @brief identityInUsePlace() and isIdentityInUseCopy() from the state Core's fact travels in. */
  void readIdentityInUse();

  /** @brief Clears or sets bluetoothRefusal(), notifying on a change. */
  void setBluetoothRefusal( const QString& text );

  /** @brief "BeeBEEP may not use Bluetooth: allow it in ...", in the words of this system's settings. */
  [[nodiscard]] static QString bluetoothDeniedText();

  CoreClient& m_client;
  const QLocale m_languageLocale;

  /** The monotonic clock the searching line reads -- never the wall clock. */
  QElapsedTimer m_uiClock;
  SmartSearchingLine m_searchingLine;
  QTimer m_searchingLineTimer;

  QString m_startTab; /**< See startTab(). */
  bool m_savedDataLoaded = false; /**< Core::savedDataLoaded() arrived after the attach; the state's savedDataLoaded() says it arrived before. */

  PermissionGate m_bluetoothGate;
  QString m_bluetoothRefusal; /**< See bluetoothRefusal(). */
  QString m_identityInUsePlace; /**< See identityInUsePlace(). */
  bool m_isIdentityInUseCopy{ false }; /**< See isIdentityInUseCopy(). */
  bool m_bluetoothAllowed = false; /**< See isBluetoothAllowed(). */
  bool m_bluetoothAskedBySearch = false; /**< The gate's last question came from a search, not allowBluetooth(): a refusal searches the other ways. */
  std::function<bool( SystemSettingsOpener::Page )> m_canOpenSettings = &SystemSettingsOpener::canOpen; /**< See setSettingsOpener(). */
  std::function<bool( SystemSettingsOpener::Page )> m_openSettings = &SystemSettingsOpener::open; /**< See setSettingsOpener(). */

};

#endif // MM_APPCONTROLLER_H
