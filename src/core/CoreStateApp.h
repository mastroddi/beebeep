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

#ifndef MM_CORESTATEAPP_H
#define MM_CORESTATEAPP_H

#include "SetAsideEntry.h"
#include "BluetoothSearchProblem.h"
#include "ChatArchive.h"
#include "ClockGuard.h"
#include "ConsoleFacts.h"
#include "CoreTypes.h"
#include "DatabaseOpenFailure.h"
#include "DefaultChatConfig.h"
#include "KeepaliveConfig.h"
#include "NetworkStartProblem.h"
#include "OfficeOffer.h"
#include "PresetMessage.h"
#include "SearchProgress.h"

#include <QDateTime>
#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

class ChatArchiveService;
class Core;

/**
 * @class CoreStateApp
 * @brief What the application's own screens read of Core's members: the problems, the search, the default chat's cap, the clock, the numbers Core keeps in memory.
 *
 * One domain of CoreState. The getters keep Core's own names.
 *
 * **Deliberately rebuilt whole at every publication, with no signal of
 * its own to track**: every value here is a member of Core or of one of
 * its value objects, a few dozen copies that cost less than knowing which
 * of thirty signals changed which. A change Core makes without a signal
 * (a number the console set) is in the next state anyway. What Core reads
 * from its settings or its secret store is CoreStateSettings', read again
 * only when told.
 *
 * **Two values move on between publications**, as they did in Core: the
 * trusted clock (clockNow(), clockSystemNow()), read at the rebuild and
 * advanced on a monotonic clock, and the reachable set's quiet, a deadline
 * that expires by itself.
 */
class CoreStateApp
{
public:
  CoreStateApp() = default;

  /**
   * @brief Reads Core as it is now, the facts of console_server, and the archives chat_archive_service lists.
   * @param core Read on Core's thread; nothing of it is kept.
   * @param console_server The console the services run; null for none.
   * @param chat_archive_service The archives of this installation; null where Core runs without ServiceHost.
   */
  [[nodiscard]] static CoreStateApp fromCore( const Core& core, const ConsoleServer* console_server = nullptr,
                                              const ChatArchiveService* chat_archive_service = nullptr );

  /** @brief Core::c_defaultInactiveUserDays. */
  [[nodiscard]] static int defaultInactiveUserDays() noexcept;

  /** @brief Core::c_maxInactiveUserDays, also groupMemberDays()' bound. */
  [[nodiscard]] static int maxInactiveUserDays() noexcept;

  /** @brief Core::c_defaultGroupMemberDays. */
  [[nodiscard]] static int defaultGroupMemberDays() noexcept;

  /** @brief Core::defaultAutoAcceptMaxSizeMiB(). */
  [[nodiscard]] static int defaultAutoAcceptMaxSizeMiB() noexcept;

  /** @brief NetworkMonitor::isOnline(). */
  [[nodiscard]] inline bool isOnline() const noexcept;

  /** @brief Core::isSearching(). */
  [[nodiscard]] inline bool isSearching() const noexcept;

  /** @brief Core::searchProgress(). */
  [[nodiscard]] inline const SearchProgress& searchProgress() const noexcept;

  /** @brief Core::officeOffer(): what the Users list, empty, offers about Office -- its evidence (computers heard, peers out of sight, nobody online) has no one signal. */
  [[nodiscard]] inline OfficeOffer::Offer officeOffer() const noexcept;

  /** @brief Core::bluetoothSearchProblem(). */
  [[nodiscard]] inline BluetoothSearchProblem bluetoothSearchProblem() const noexcept;

  /** @brief Core::isReachablePeerSetQuiet(), as of now: true once the set has stayed unchanged for GossipConfig::quietMsecs. */
  [[nodiscard]] inline bool isReachablePeerSetQuiet() const noexcept;

  /** @brief Core::connectionProblemInterfaces(). */
  [[nodiscard]] inline const QSet<QString>& connectionProblemInterfaces() const noexcept;

  /** @brief Core::isDefaultChatSendingAllowed(). */
  [[nodiscard]] inline bool isDefaultChatSendingAllowed() const noexcept;

  /** @brief Core::maxDefaultChatTextBytes(). */
  [[nodiscard]] inline int maxDefaultChatTextBytes() const noexcept;

  /** @brief Core::defaultChatReach(). */
  [[nodiscard]] inline int defaultChatReach() const noexcept;

  /** @brief Core::defaultChatConfig(). */
  [[nodiscard]] inline const DefaultChatConfig& defaultChatConfig() const noexcept;

  /** @brief Core::keepaliveConfig(). */
  [[nodiscard]] inline const KeepaliveConfig& keepaliveConfig() const noexcept;

  /** @brief Core::localListenPort(). */
  [[nodiscard]] inline quint16 localListenPort() const noexcept;

  /** @brief Core::autoAcceptsE2EKeyChanges(). */
  [[nodiscard]] inline bool autoAcceptsE2EKeyChanges() const noexcept;

  /** @brief Core::isAutoAcceptKeyChangesLocked(). */
  [[nodiscard]] inline bool isAutoAcceptKeyChangesLocked() const noexcept;

  /** @brief Core::dropsGroupInvitationsFromNonContacts(). */
  [[nodiscard]] inline bool dropsGroupInvitationsFromNonContacts() const noexcept;

  /** @brief Core::acceptsGroupInvitationsFromContacts(). */
  [[nodiscard]] inline bool acceptsGroupInvitationsFromContacts() const noexcept;

  /** @brief Core::inactiveUserDays(). */
  [[nodiscard]] inline int inactiveUserDays() const noexcept;

  /** @brief Core::groupMemberDays(). */
  [[nodiscard]] inline int groupMemberDays() const noexcept;

  /** @brief Core::autoAcceptMaxSizeMiB(). */
  [[nodiscard]] inline int autoAcceptMaxSizeMiB() const noexcept;

  /** @brief Core::isDatabaseUnavailable(). */
  [[nodiscard]] inline bool isDatabaseUnavailable() const noexcept;

  /** @brief Core::databaseOpenFailure(). */
  [[nodiscard]] inline DatabaseOpenFailure databaseOpenFailure() const noexcept;

  /** @brief Core::isDatabaseWrongPassword(). */
  [[nodiscard]] inline bool isDatabaseWrongPassword() const noexcept;

  /** @brief Core::isDatabasePasswordUnsavedInKeyring(). */
  [[nodiscard]] inline bool isDatabasePasswordUnsavedInKeyring() const noexcept;

  /** @brief Core::isDatabasePasswordUnreadableInKeyring(). */
  [[nodiscard]] inline bool isDatabasePasswordUnreadableInKeyring() const noexcept;

  /** @brief Core::isIdentityUnavailable(). */
  [[nodiscard]] inline bool isIdentityUnavailable() const noexcept;

  /** @brief Core::isDataFolderUnwritable(). */
  [[nodiscard]] inline bool isDataFolderUnwritable() const noexcept;

  /** @brief Core::dataFolderChecked(). */
  [[nodiscard]] inline const QString& dataFolderChecked() const noexcept;

  /** @brief Core::isSettingsFileUnwritable(). */
  [[nodiscard]] inline bool isSettingsFileUnwritable() const noexcept;

  /** @brief Core::settingsFileChecked(). */
  [[nodiscard]] inline const QString& settingsFileChecked() const noexcept;

  /** @brief Core::setAsideEntries(). */
  [[nodiscard]] inline const QList<SetAsideEntry>& setAsideEntries() const noexcept;

  /** @brief Core::isDataFolderNotPrivate(). */
  [[nodiscard]] inline bool isDataFolderNotPrivate() const noexcept;

  /** @brief Core::isMasterKeptWithData(). */
  [[nodiscard]] inline bool isMasterKeptWithData() const noexcept;

  /** @brief Core::isMasterWithoutKeyring(). */
  [[nodiscard]] inline bool isMasterWithoutKeyring() const noexcept;


  /** @brief Core::isLocalNetworkUnreachable(). */
  [[nodiscard]] inline bool isLocalNetworkUnreachable() const noexcept;
  /** @brief Core::isLegacyOwnProfileSeen(). */
  [[nodiscard]] inline bool isLegacyOwnProfileSeen() const noexcept;

  /** @brief Core::networkStartProblem(). */
  [[nodiscard]] inline NetworkStartProblem networkStartProblem() const noexcept;

  /** @brief Core::networkStartProblemPort(). */
  [[nodiscard]] inline quint16 networkStartProblemPort() const noexcept;

  /** @brief Core::isLowDiskSpace(). */
  [[nodiscard]] inline bool isLowDiskSpace() const noexcept;
  /** @brief Core::isLowDiskOwnMessagesLost(). */
  [[nodiscard]] inline bool isLowDiskOwnMessagesLost() const noexcept;

  /** @brief Core::isCacheUnavailable(). */
  [[nodiscard]] inline bool isCacheUnavailable() const noexcept;

  /** @brief Core::newerVersion(). */
  [[nodiscard]] inline const QString& newerVersion() const noexcept;

  /** @brief Core::newerVersionPage(). */
  [[nodiscard]] inline const QString& newerVersionPage() const noexcept;

  /** @brief Core::showsNewerVersionBanner(). */
  [[nodiscard]] inline bool showsNewerVersionBanner() const noexcept;

  /** @brief Core::clockLooksWrong(). */
  [[nodiscard]] inline bool clockLooksWrong() const noexcept;

  /** @brief ClockGuard::now(), moved on by the time elapsed since the rebuild. */
  [[nodiscard]] QDateTime clockNow() const;

  /** @brief ClockGuard::systemClockNow(), moved on by the time elapsed since the rebuild. */
  [[nodiscard]] QDateTime clockSystemNow() const;

  /** @brief ClockGuard::violatedFloor(). */
  [[nodiscard]] inline ClockGuard::Floor clockViolatedFloor() const noexcept;

  /** @brief ClockGuard::storedFloor(). */
  [[nodiscard]] inline const QDateTime& clockStoredFloor() const noexcept;

  /** @brief ClockGuard::buildFloor(). */
  [[nodiscard]] inline const QDateTime& clockBuildFloor() const noexcept;

  /** @brief PresetMessageList::presetMessages(): the user's preset messages, in the user's order. */
  [[nodiscard]] inline const QList<PresetMessage>& presetMessages() const noexcept;

  /** @brief ConsoleFacts::of() the console the services run; all off where none runs, or Core runs without the services. */
  [[nodiscard]] inline const ConsoleFacts& console() const noexcept;

  /** @brief ChatArchiveService::archives(), shared with the service's own list: the most recent last entry first; empty where Core runs without ServiceHost. */
  [[nodiscard]] inline const QList<ChatArchive>& chatArchives() const noexcept;

  /** @brief ChatArchiveService::isLoaded(): chatArchives() is the stored list, not yet the empty one before it is read; true where Core runs without ServiceHost. */
  [[nodiscard]] inline bool chatArchivesLoaded() const noexcept;

  /** @brief Core::isSavedDataLoaded(): the stored data has landed, said by Core::savedDataLoaded() before or after this client attached. */
  [[nodiscard]] inline bool savedDataLoaded() const noexcept;

  /** @brief Core::identityInUsePlace(): where another installation presenting this identity was last told; empty while none was, before or after this client attached. */
  [[nodiscard]] inline const QString& identityInUsePlace() const noexcept;

  /** @brief Core::isIdentityInUseCopy(): identityInUsePlace() names a copy of this installation, not another key. */
  [[nodiscard]] inline bool isIdentityInUseCopy() const noexcept;

private:
  bool m_online{ false };
  OfficeOffer::Offer m_officeOffer{ OfficeOffer::None };
  SearchProgress m_searchProgress;
  BluetoothSearchProblem m_bluetoothSearchProblem{ BluetoothSearchProblem::None };
  QDeadlineTimer m_reachablePeerSetQuietAt; /**< Expires when Core's isReachablePeerSetQuiet() turns true, the set unchanged. */
  QSet<QString> m_connectionProblemInterfaces;
  bool m_defaultChatSendingAllowed{ true };
  int m_maxDefaultChatTextBytes{ 0 };
  int m_defaultChatReach{ 0 };
  DefaultChatConfig m_defaultChatConfig;
  KeepaliveConfig m_keepaliveConfig;
  quint16 m_localListenPort{ 0 };
  bool m_autoAcceptsE2EKeyChanges{ false };
  bool m_autoAcceptKeyChangesLocked{ false };
  bool m_dropsGroupInvitationsFromNonContacts{ false };
  bool m_acceptsGroupInvitationsFromContacts{ false };
  int m_inactiveUserDays{ 0 };
  int m_groupMemberDays{ 0 };
  int m_autoAcceptMaxSizeMiB{ 0 };
  bool m_databaseUnavailable{ false };
  DatabaseOpenFailure m_databaseOpenFailure{ DatabaseOpenFailure::None };
  bool m_databasePasswordUnsavedInKeyring{ false };
  bool m_databasePasswordUnreadableInKeyring{ false };
  bool m_identityUnavailable{ false };
  bool m_dataFolderUnwritable{ false };
  QString m_dataFolderChecked;
  bool m_settingsFileUnwritable{ false };
  QString m_settingsFileChecked;
  QList<SetAsideEntry> m_setAsideEntries;
  bool m_dataFolderNotPrivate{ false };
  bool m_masterKeptWithData{ false };
  bool m_masterWithoutKeyring{ false };
  bool m_localNetworkUnreachable{ false };
  bool m_legacyOwnProfileSeen{ false };
  NetworkStartProblem m_networkStartProblem{ NetworkStartProblem::None };
  quint16 m_networkStartProblemPort{ 0 };
  bool m_lowDiskSpace{ false };
  bool m_lowDiskOwnMessagesLost{ false };
  bool m_cacheUnavailable{ false };
  QString m_newerVersion;
  QString m_newerVersionPage;
  bool m_showsNewerVersionBanner{ false };
  bool m_clockLooksWrong{ false };
  QDateTime m_clockNow;          /**< ClockGuard::now() at the rebuild. */
  QDateTime m_clockSystemNow;    /**< ClockGuard::systemClockNow() at the rebuild. */
  QElapsedTimer m_clockReadAt;   /**< Started at the rebuild: how far both have moved on since. */
  ClockGuard::Floor m_clockViolatedFloor{ ClockGuard::Floor::None };
  QDateTime m_clockStoredFloor;
  QDateTime m_clockBuildFloor;
  QList<PresetMessage> m_presetMessages; /**< Shared with Core's own list: at most TextRules::c_maxPresetMessages. */
  ConsoleFacts m_console;
  QList<ChatArchive> m_chatArchives;
  bool m_chatArchivesLoaded = true;
  bool m_savedDataLoaded = false;
  QString m_identityInUsePlace;
  bool m_identityInUseIsCopy = false;
};

inline bool CoreStateApp::isOnline() const noexcept { return m_online; }
inline OfficeOffer::Offer CoreStateApp::officeOffer() const noexcept { return m_officeOffer; }
inline bool CoreStateApp::isSearching() const noexcept { return m_searchProgress.state == SearchProgress::State::Searching; }
inline const SearchProgress& CoreStateApp::searchProgress() const noexcept { return m_searchProgress; }
inline BluetoothSearchProblem CoreStateApp::bluetoothSearchProblem() const noexcept { return m_bluetoothSearchProblem; }
inline bool CoreStateApp::isReachablePeerSetQuiet() const noexcept { return m_reachablePeerSetQuietAt.hasExpired(); }
inline const QSet<QString>& CoreStateApp::connectionProblemInterfaces() const noexcept { return m_connectionProblemInterfaces; }
inline bool CoreStateApp::isDefaultChatSendingAllowed() const noexcept { return m_defaultChatSendingAllowed; }
inline int CoreStateApp::maxDefaultChatTextBytes() const noexcept { return m_maxDefaultChatTextBytes; }
inline int CoreStateApp::defaultChatReach() const noexcept { return m_defaultChatReach; }
inline const DefaultChatConfig& CoreStateApp::defaultChatConfig() const noexcept { return m_defaultChatConfig; }
inline const KeepaliveConfig& CoreStateApp::keepaliveConfig() const noexcept { return m_keepaliveConfig; }
inline quint16 CoreStateApp::localListenPort() const noexcept { return m_localListenPort; }
inline bool CoreStateApp::autoAcceptsE2EKeyChanges() const noexcept { return m_autoAcceptsE2EKeyChanges; }
inline bool CoreStateApp::isAutoAcceptKeyChangesLocked() const noexcept { return m_autoAcceptKeyChangesLocked; }
inline bool CoreStateApp::dropsGroupInvitationsFromNonContacts() const noexcept { return m_dropsGroupInvitationsFromNonContacts; }
inline bool CoreStateApp::acceptsGroupInvitationsFromContacts() const noexcept { return m_acceptsGroupInvitationsFromContacts; }
inline int CoreStateApp::inactiveUserDays() const noexcept { return m_inactiveUserDays; }
inline int CoreStateApp::groupMemberDays() const noexcept { return m_groupMemberDays; }
inline int CoreStateApp::autoAcceptMaxSizeMiB() const noexcept { return m_autoAcceptMaxSizeMiB; }
inline bool CoreStateApp::isDatabaseUnavailable() const noexcept { return m_databaseUnavailable; }
inline DatabaseOpenFailure CoreStateApp::databaseOpenFailure() const noexcept { return m_databaseOpenFailure; }
inline bool CoreStateApp::isDatabaseWrongPassword() const noexcept { return m_databaseOpenFailure == DatabaseOpenFailure::WrongPassword; }
inline bool CoreStateApp::isDatabasePasswordUnsavedInKeyring() const noexcept { return m_databasePasswordUnsavedInKeyring; }
inline bool CoreStateApp::isDatabasePasswordUnreadableInKeyring() const noexcept { return m_databasePasswordUnreadableInKeyring; }
inline bool CoreStateApp::isIdentityUnavailable() const noexcept { return m_identityUnavailable; }
inline bool CoreStateApp::isDataFolderUnwritable() const noexcept { return m_dataFolderUnwritable; }
inline const QString& CoreStateApp::dataFolderChecked() const noexcept { return m_dataFolderChecked; }
inline bool CoreStateApp::isSettingsFileUnwritable() const noexcept { return m_settingsFileUnwritable; }
inline const QString& CoreStateApp::settingsFileChecked() const noexcept { return m_settingsFileChecked; }
inline const QList<SetAsideEntry>& CoreStateApp::setAsideEntries() const noexcept { return m_setAsideEntries; }
inline bool CoreStateApp::isDataFolderNotPrivate() const noexcept { return m_dataFolderNotPrivate; }
inline bool CoreStateApp::isMasterKeptWithData() const noexcept { return m_masterKeptWithData; }
inline bool CoreStateApp::isMasterWithoutKeyring() const noexcept { return m_masterWithoutKeyring; }
inline bool CoreStateApp::isLocalNetworkUnreachable() const noexcept { return m_localNetworkUnreachable; }
inline bool CoreStateApp::isLegacyOwnProfileSeen() const noexcept { return m_legacyOwnProfileSeen; }
inline NetworkStartProblem CoreStateApp::networkStartProblem() const noexcept { return m_networkStartProblem; }
inline quint16 CoreStateApp::networkStartProblemPort() const noexcept { return m_networkStartProblemPort; }
inline bool CoreStateApp::isLowDiskSpace() const noexcept { return m_lowDiskSpace; }
inline bool CoreStateApp::isLowDiskOwnMessagesLost() const noexcept { return m_lowDiskOwnMessagesLost; }
inline bool CoreStateApp::isCacheUnavailable() const noexcept { return m_cacheUnavailable; }
inline const QString& CoreStateApp::newerVersion() const noexcept { return m_newerVersion; }
inline const QString& CoreStateApp::newerVersionPage() const noexcept { return m_newerVersionPage; }
inline bool CoreStateApp::showsNewerVersionBanner() const noexcept { return m_showsNewerVersionBanner; }
inline bool CoreStateApp::clockLooksWrong() const noexcept { return m_clockLooksWrong; }
inline ClockGuard::Floor CoreStateApp::clockViolatedFloor() const noexcept { return m_clockViolatedFloor; }
inline const QDateTime& CoreStateApp::clockStoredFloor() const noexcept { return m_clockStoredFloor; }
inline const QDateTime& CoreStateApp::clockBuildFloor() const noexcept { return m_clockBuildFloor; }
inline const QList<PresetMessage>& CoreStateApp::presetMessages() const noexcept { return m_presetMessages; }
inline const ConsoleFacts& CoreStateApp::console() const noexcept { return m_console; }
inline const QList<ChatArchive>& CoreStateApp::chatArchives() const noexcept { return m_chatArchives; }
inline bool CoreStateApp::chatArchivesLoaded() const noexcept { return m_chatArchivesLoaded; }
inline bool CoreStateApp::savedDataLoaded() const noexcept { return m_savedDataLoaded; }
inline const QString& CoreStateApp::identityInUsePlace() const noexcept { return m_identityInUsePlace; }
inline bool CoreStateApp::isIdentityInUseCopy() const noexcept { return m_identityInUseIsCopy; }

#endif // MM_CORESTATEAPP_H
