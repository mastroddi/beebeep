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


#ifndef MM_CONSOLEEVENT_H
#define MM_CONSOLEEVENT_H

#include <QtGlobal>

/**
 * @brief Every event the console sends, in the order the protocol lists them.
 *
 * **The one table of the event names**: ConsoleEventWords gives each its
 * wire name and the scope a connection needs to hear it, and
 * ConsoleServer::broadcastEvent() takes this enum, never a string -- so a
 * call site cannot invent a name `help` does not list, nor give an event a
 * scope of its own. Never serialized (the wire carries the name), so the
 * values carry no compatibility promise; NumConsoleEvents bounds a walk.
 */
enum class ConsoleEvent : quint8
{
  UserConnected,
  UserDisconnected,
  DialGaveUp,
  HostNotFound,
  DialRefused,
  UserNotResponding,
  UserRespondingAgain,
  LeaseExpired,
  NearbyHeard,
  NearbyLost,
  MeshHeard,
  MeshLost,
  MeshDelivered,
  ByeReceived,
  ConnectionProblems,
  ConnectionProblemsCleared,
  PeerCheckSent,
  PeerCheckReceived,
  DefaultChatSendingChanged,
  UserUpdated,
  UserRemoved,
  InactiveUsersRemoved,
  GroupUpdated,
  GroupInvitationReceived,
  GroupInvitationAnswered,
  GroupJoined,
  GroupRulesApplied,
  ChatMessageAdded,
  ChatMessageReceiptChanged,
  ChatMessagesMarkedRead,
  WaitingMessagesChanged,
  ChatMessageRecipientsWithdrawn,
  PluginInviteReceived,
  PluginInviteAnswered,
  PluginSessionStarted,
  PluginSessionSuspended,
  PluginDataReceived,
  PluginDataWaiting,
  PluginDeliveryFailed,
  PluginParticipantChanged,
  PluginSessionEnded,
  LiveChannelPathChanged,
  LiveChannelProbeSent,
  LiveChannelProbeReport,
  UnreadCountChanged,
  TypingStateChanged,
  ChatMessageReactionChanged,
  ChatMessageEdited,
  ChatMessageDeleted,
  ChatMessageChangeRefused,
  ChatMessageChangeMissedLegacyPeers,
  NotificationRaised,
  ChatSystemLine,
  FileTransferOfferReceived,
  FileTransferWarning,
  FileTransferSameFileAsked,
  FileTransferError,
  FileTransferProgress,
  FileTransferStateChanged,
  FileTransferRejected,
  FileTransferUnavailable,
  FileTransferRecordRemoved,
  UnclassifiedNetworkJoined,
  NetworkCategoryChanged,
  NetworkPromotionsRevocable,
  ClockStateChanged,
  DataFolderUnwritable,
  DataFolderWritableAgain,
  LowDiskSpace,
  DiskSpaceRecovered,
  SearchCompleted,
  ConsoleClosing,
  FirewallVerdictChanged,
  CirclesChanged,
  ChatArchivesImported,
  PresetMessagesChanged,
  ConnectionTestStep,
  ConnectionTestFinished,
  ChatCleared,
  ChatPollVoteChanged,
  ChatPollClosed,
  ChatPollActRefused,
  GuiStall,
  SessionActivityChanged,
  LanFromBluetooth,
  IdentityInUse,
  NewerVersionAvailable,
  CatalogueRead,
  CatalogueInstalled,
  SettingsFileUnwritable,
  SettingsFileWritableAgain,
  PresenceStatusChanged,
  OwnPresenceStatusChanged,
  NumConsoleEvents
};

#endif // MM_CONSOLEEVENT_H
