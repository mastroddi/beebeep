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


#include "ConsoleEventWords.h"

namespace ConsoleEventWords
{

QString eventWord( ConsoleEvent event )
{
  switch( event )
  {
  case ConsoleEvent::UserConnected:
    return QStringLiteral( "userConnected" );
  case ConsoleEvent::UserDisconnected:
    return QStringLiteral( "userDisconnected" );
  case ConsoleEvent::DialGaveUp:
    return QStringLiteral( "dialGaveUp" );
  case ConsoleEvent::HostNotFound:
    return QStringLiteral( "hostNotFound" );
  case ConsoleEvent::DialRefused:
    return QStringLiteral( "dialRefused" );
  case ConsoleEvent::UserNotResponding:
    return QStringLiteral( "userNotResponding" );
  case ConsoleEvent::UserRespondingAgain:
    return QStringLiteral( "userRespondingAgain" );
  case ConsoleEvent::LeaseExpired:
    return QStringLiteral( "leaseExpired" );
  case ConsoleEvent::NearbyHeard:
    return QStringLiteral( "nearbyHeard" );
  case ConsoleEvent::NearbyLost:
    return QStringLiteral( "nearbyLost" );
  case ConsoleEvent::MeshHeard:
    return QStringLiteral( "meshHeard" );
  case ConsoleEvent::MeshLost:
    return QStringLiteral( "meshLost" );
  case ConsoleEvent::MeshDelivered:
    return QStringLiteral( "meshDelivered" );
  case ConsoleEvent::ByeReceived:
    return QStringLiteral( "byeReceived" );
  case ConsoleEvent::ConnectionProblems:
    return QStringLiteral( "connectionProblems" );
  case ConsoleEvent::ConnectionProblemsCleared:
    return QStringLiteral( "connectionProblemsCleared" );
  case ConsoleEvent::PeerCheckSent:
    return QStringLiteral( "peerCheckSent" );
  case ConsoleEvent::PeerCheckReceived:
    return QStringLiteral( "peerCheckReceived" );
  case ConsoleEvent::DefaultChatSendingChanged:
    return QStringLiteral( "defaultChatSendingChanged" );
  case ConsoleEvent::UserUpdated:
    return QStringLiteral( "userUpdated" );
  case ConsoleEvent::UserRemoved:
    return QStringLiteral( "userRemoved" );
  case ConsoleEvent::GroupUpdated:
    return QStringLiteral( "groupUpdated" );
  case ConsoleEvent::GroupInvitationReceived:
    return QStringLiteral( "groupInvitationReceived" );
  case ConsoleEvent::GroupInvitationAnswered:
    return QStringLiteral( "groupInvitationAnswered" );
  case ConsoleEvent::GroupJoined:
    return QStringLiteral( "groupJoined" );
  case ConsoleEvent::ChatMessageAdded:
    return QStringLiteral( "chatMessageAdded" );
  case ConsoleEvent::ChatMessageReceiptChanged:
    return QStringLiteral( "chatMessageReceiptChanged" );
  case ConsoleEvent::ChatMessagesMarkedRead:
    return QStringLiteral( "chatMessagesMarkedRead" );
  case ConsoleEvent::WaitingMessagesChanged:
    return QStringLiteral( "waitingMessagesChanged" );
  case ConsoleEvent::ChatMessageRecipientsWithdrawn:
    return QStringLiteral( "chatMessageRecipientsWithdrawn" );
  case ConsoleEvent::PluginInviteReceived:
    return QStringLiteral( "pluginInviteReceived" );
  case ConsoleEvent::PluginInviteAnswered:
    return QStringLiteral( "pluginInviteAnswered" );
  case ConsoleEvent::PluginSessionStarted:
    return QStringLiteral( "pluginSessionStarted" );
  case ConsoleEvent::PluginSessionSuspended:
    return QStringLiteral( "pluginSessionSuspended" );
  case ConsoleEvent::PluginDataReceived:
    return QStringLiteral( "pluginDataReceived" );
  case ConsoleEvent::PluginDataWaiting:
    return QStringLiteral( "pluginDataWaiting" );
  case ConsoleEvent::PluginDeliveryFailed:
    return QStringLiteral( "pluginDeliveryFailed" );
  case ConsoleEvent::PluginParticipantChanged:
    return QStringLiteral( "pluginParticipantChanged" );
  case ConsoleEvent::PluginSessionEnded:
    return QStringLiteral( "pluginSessionEnded" );
  case ConsoleEvent::LiveChannelPathChanged:
    return QStringLiteral( "liveChannelPathChanged" );
  case ConsoleEvent::LiveChannelProbeSent:
    return QStringLiteral( "liveChannelProbeSent" );
  case ConsoleEvent::LiveChannelProbeReport:
    return QStringLiteral( "liveChannelProbeReport" );
  case ConsoleEvent::UnreadCountChanged:
    return QStringLiteral( "unreadCountChanged" );
  case ConsoleEvent::TypingStateChanged:
    return QStringLiteral( "typingStateChanged" );
  case ConsoleEvent::ChatMessageReactionChanged:
    return QStringLiteral( "chatMessageReactionChanged" );
  case ConsoleEvent::ChatMessageEdited:
    return QStringLiteral( "chatMessageEdited" );
  case ConsoleEvent::ChatMessageDeleted:
    return QStringLiteral( "chatMessageDeleted" );
  case ConsoleEvent::ChatMessageChangeRefused:
    return QStringLiteral( "chatMessageChangeRefused" );
  case ConsoleEvent::ChatMessageChangeMissedLegacyPeers:
    return QStringLiteral( "chatMessageChangeMissedLegacyPeers" );
  case ConsoleEvent::NotificationRaised:
    return QStringLiteral( "notificationRaised" );
  case ConsoleEvent::ChatSystemLine:
    return QStringLiteral( "chatSystemLine" );
  case ConsoleEvent::FileTransferOfferReceived:
    return QStringLiteral( "fileTransferOfferReceived" );
  case ConsoleEvent::FileTransferWarning:
    return QStringLiteral( "fileTransferWarning" );
  case ConsoleEvent::FileTransferSameFileAsked:
    return QStringLiteral( "fileTransferSameFileAsked" );
  case ConsoleEvent::FileTransferError:
    return QStringLiteral( "fileTransferError" );
  case ConsoleEvent::FileTransferProgress:
    return QStringLiteral( "fileTransferProgress" );
  case ConsoleEvent::FileTransferStateChanged:
    return QStringLiteral( "fileTransferStateChanged" );
  case ConsoleEvent::FileTransferRejected:
    return QStringLiteral( "fileTransferRejected" );
  case ConsoleEvent::FileTransferUnavailable:
    return QStringLiteral( "fileTransferUnavailable" );
  case ConsoleEvent::FileTransferRecordRemoved:
    return QStringLiteral( "fileTransferRecordRemoved" );
  case ConsoleEvent::UnclassifiedNetworkJoined:
    return QStringLiteral( "unclassifiedNetworkJoined" );
  case ConsoleEvent::NetworkCategoryChanged:
    return QStringLiteral( "networkCategoryChanged" );
  case ConsoleEvent::NetworkPromotionsRevocable:
    return QStringLiteral( "networkPromotionsRevocable" );
  case ConsoleEvent::ClockStateChanged:
    return QStringLiteral( "clockStateChanged" );
  case ConsoleEvent::DataFolderUnwritable:
    return QStringLiteral( "dataFolderUnwritable" );
  case ConsoleEvent::DataFolderWritableAgain:
    return QStringLiteral( "dataFolderWritableAgain" );
  case ConsoleEvent::LowDiskSpace:
    return QStringLiteral( "lowDiskSpace" );
  case ConsoleEvent::DiskSpaceRecovered:
    return QStringLiteral( "diskSpaceRecovered" );
  case ConsoleEvent::SearchCompleted:
    return QStringLiteral( "searchCompleted" );
  case ConsoleEvent::ConsoleClosing:
    return QStringLiteral( "consoleClosing" );
  case ConsoleEvent::FirewallVerdictChanged:
    return QStringLiteral( "firewallVerdictChanged" );
  case ConsoleEvent::CirclesChanged:
    return QStringLiteral( "circlesChanged" );
  case ConsoleEvent::ChatArchivesImported:
    return QStringLiteral( "chatArchivesImported" );
  case ConsoleEvent::InactiveUsersRemoved:
    return QStringLiteral( "inactiveUsersRemoved" );
  case ConsoleEvent::GroupRulesApplied:
    return QStringLiteral( "groupRulesApplied" );
  case ConsoleEvent::PresetMessagesChanged:
    return QStringLiteral( "presetMessagesChanged" );
  case ConsoleEvent::ConnectionTestStep:
    return QStringLiteral( "connectionTestStep" );
  case ConsoleEvent::ConnectionTestFinished:
    return QStringLiteral( "connectionTestFinished" );
  case ConsoleEvent::ChatCleared:
    return QStringLiteral( "chatCleared" );
  case ConsoleEvent::ChatPollVoteChanged:
    return QStringLiteral( "chatPollVoteChanged" );
  case ConsoleEvent::ChatPollClosed:
    return QStringLiteral( "chatPollClosed" );
  case ConsoleEvent::ChatPollActRefused:
    return QStringLiteral( "chatPollActRefused" );
  case ConsoleEvent::GuiStall:
    return QStringLiteral( "guiStall" );
  case ConsoleEvent::SessionActivityChanged:
    return QStringLiteral( "sessionActivityChanged" );
  case ConsoleEvent::LanFromBluetooth:
    return QStringLiteral( "lanFromBluetooth" );
  case ConsoleEvent::IdentityInUse:
    return QStringLiteral( "identityInUse" );
  case ConsoleEvent::NewerVersionAvailable:
    return QStringLiteral( "newerVersionAvailable" );
  case ConsoleEvent::CatalogueRead:
    return QStringLiteral( "catalogueRead" );
  case ConsoleEvent::CatalogueInstalled:
    return QStringLiteral( "catalogueInstalled" );
  case ConsoleEvent::SettingsFileUnwritable:
    return QStringLiteral( "settingsFileUnwritable" );
  case ConsoleEvent::SettingsFileWritableAgain:
    return QStringLiteral( "settingsFileWritableAgain" );
  case ConsoleEvent::PresenceStatusChanged:
    return QStringLiteral( "presenceStatusChanged" );
  case ConsoleEvent::OwnPresenceStatusChanged:
    return QStringLiteral( "ownPresenceStatusChanged" );
  case ConsoleEvent::NumConsoleEvents:
    break;
  }
  return QString();
}

ConsoleScope eventScope( ConsoleEvent event ) noexcept
{
  return event == ConsoleEvent::LiveChannelProbeSent || event == ConsoleEvent::LiveChannelProbeReport ? ConsoleScope::Debug : ConsoleScope::Read;
}

bool eventFromWord( const QString& word, ConsoleEvent* event )
{
  for( int value = 0; value < static_cast<int>( ConsoleEvent::NumConsoleEvents ); ++value )
  {
    const ConsoleEvent candidate = static_cast<ConsoleEvent>( value );
    if( word == eventWord( candidate ) )
    {
      *event = candidate;
      return true;
    }
  }
  return false;
}

} // namespace ConsoleEventWords
