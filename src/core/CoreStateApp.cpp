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

#include "CoreStateApp.h"
#include "ChatArchiveService.h"
#include "Core.h"
#include "PresetMessageList.h"

#include <algorithm>

CoreStateApp CoreStateApp::fromCore( const Core& core, const ConsoleServer* console_server, const ChatArchiveService* chat_archive_service )
{
  CoreStateApp app;
  app.m_online = core.networkMonitor().isOnline();
  app.m_searchProgress = core.searchProgress();
  app.m_officeOffer = core.officeOffer();
  app.m_bluetoothSearchProblem = core.bluetoothSearchProblem();
  app.m_reachablePeerSetQuietAt = QDeadlineTimer( std::max<qint64>( 0, core.gossipConfig().quietMsecs - core.msecsSinceReachablePeerSetChanged() ) );
  app.m_connectionProblemInterfaces = core.connectionProblemInterfaces();
  app.m_defaultChatSendingAllowed = core.isDefaultChatSendingAllowed();
  app.m_maxDefaultChatTextBytes = core.maxDefaultChatTextBytes();
  app.m_defaultChatReach = core.defaultChatReach();
  app.m_defaultChatConfig = core.defaultChatConfig();
  app.m_keepaliveConfig = core.keepaliveConfig();
  app.m_localListenPort = core.localListenPort();
  app.m_autoAcceptsE2EKeyChanges = core.autoAcceptsE2EKeyChanges();
  app.m_autoAcceptKeyChangesLocked = core.isAutoAcceptKeyChangesLocked();
  app.m_dropsGroupInvitationsFromNonContacts = core.dropsGroupInvitationsFromNonContacts();
  app.m_acceptsGroupInvitationsFromContacts = core.acceptsGroupInvitationsFromContacts();
  app.m_inactiveUserDays = core.inactiveUserDays();
  app.m_groupMemberDays = core.groupMemberDays();
  app.m_autoAcceptMaxSizeMiB = core.autoAcceptMaxSizeMiB();
  app.m_databaseUnavailable = core.isDatabaseUnavailable();
  app.m_databaseOpenFailure = core.databaseOpenFailure();
  app.m_databasePasswordUnsavedInKeyring = core.isDatabasePasswordUnsavedInKeyring();
  app.m_databasePasswordUnreadableInKeyring = core.isDatabasePasswordUnreadableInKeyring();
  app.m_identityUnavailable = core.isIdentityUnavailable();
  app.m_dataFolderUnwritable = core.isDataFolderUnwritable();
  app.m_dataFolderChecked = core.dataFolderChecked();
  app.m_settingsFileUnwritable = core.isSettingsFileUnwritable();
  app.m_settingsFileChecked = core.settingsFileChecked();
  app.m_setAsideEntries = core.setAsideEntries();
  app.m_dataFolderNotPrivate = core.isDataFolderNotPrivate();
  app.m_masterKeptWithData = core.isMasterKeptWithData();
  app.m_masterWithoutKeyring = core.isMasterWithoutKeyring();
  app.m_localNetworkUnreachable = core.isLocalNetworkUnreachable();
  app.m_legacyOwnProfileSeen = core.isLegacyOwnProfileSeen();
  app.m_networkStartProblem = core.networkStartProblem();
  app.m_networkStartProblemPort = core.networkStartProblemPort();
  app.m_lowDiskSpace = core.isLowDiskSpace();
  app.m_lowDiskOwnMessagesLost = core.isLowDiskOwnMessagesLost();
  app.m_cacheUnavailable = core.isCacheUnavailable();
  app.m_newerVersion = core.newerVersion();
  app.m_newerVersionPage = core.newerVersionPage();
  app.m_showsNewerVersionBanner = core.showsNewerVersionBanner();

  const ClockGuard& clock_guard = core.clockGuard();
  app.m_clockLooksWrong = core.clockLooksWrong();
  app.m_clockReadAt.start();
  app.m_clockNow = clock_guard.now();
  app.m_clockSystemNow = clock_guard.systemClockNow();
  app.m_clockViolatedFloor = clock_guard.violatedFloor();
  app.m_clockStoredFloor = clock_guard.storedFloor();
  app.m_clockBuildFloor = clock_guard.buildFloor();

  app.m_savedDataLoaded = core.isSavedDataLoaded();
  app.m_identityInUsePlace = core.identityInUsePlace();
  app.m_identityInUseIsCopy = core.isIdentityInUseCopy();
  app.m_presetMessages = core.presetMessages().presetMessages();
  app.m_console = ConsoleFacts::of( console_server );
  if( chat_archive_service )
  {
    app.m_chatArchives = chat_archive_service->archives();
    app.m_chatArchivesLoaded = chat_archive_service->isLoaded();
  }

  return app;
}

int CoreStateApp::defaultInactiveUserDays() noexcept
{
  return Core::c_defaultInactiveUserDays;
}

int CoreStateApp::maxInactiveUserDays() noexcept
{
  return Core::c_maxInactiveUserDays;
}

int CoreStateApp::defaultGroupMemberDays() noexcept
{
  return Core::c_defaultGroupMemberDays;
}

int CoreStateApp::defaultAutoAcceptMaxSizeMiB() noexcept
{
  return Core::defaultAutoAcceptMaxSizeMiB();
}

QDateTime CoreStateApp::clockNow() const
{
  return m_clockReadAt.isValid() && m_clockNow.isValid() ? m_clockNow.addMSecs( m_clockReadAt.elapsed() ) : m_clockNow;
}

QDateTime CoreStateApp::clockSystemNow() const
{
  return m_clockReadAt.isValid() && m_clockSystemNow.isValid() ? m_clockSystemNow.addMSecs( m_clockReadAt.elapsed() ) : m_clockSystemNow;
}
