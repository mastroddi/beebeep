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


#include "NetworkStatsJson.h"
#include "AnnounceConfigStore.h"
#include "ConnectionTestConfigStore.h"
#include "ConsoleConfigStore.h"
#include "Core.h"
#include "DatabaseConfigStore.h"
#include "DefaultChatConfigStore.h"
#include "DiagnosticsConfigStore.h"
#include "DialConfigStore.h"
#include "NetworkLimitsConfigStore.h"
#include "DialOutcome.h"
#include "DialReason.h"
#include "EffortLevel.h"
#include "GossipConfigStore.h"
#include "GroupsConfigStore.h"
#include "KeepaliveConfigStore.h"
#include "MeshConfigStore.h"
#include "MessageChangeConfigStore.h"
#include "StrangerChatConfigStore.h"
#include "NetworkStats.h"
#include "NetworkClassifierConfigStore.h"
#include "PluginConfigStore.h"
#include "PluginHost.h"
#include "SmartSendClass.h"
#include "WakeConfigStore.h"
#include "UpdateConfigStore.h"

#include <QJsonArray>

QJsonObject NetworkStatsJson::of( Core& core )
{
  QJsonObject data;
  NetworkStats& stats = core.networkStats();
  const NetworkStatsSnapshot taken = stats.snapshot();

  QJsonObject by_type;
  quint64 messages_in = 0;
  quint64 bytes_in = 0;
  quint64 messages_out = 0;
  quint64 bytes_out = 0;

  for( std::size_t slot = 0; slot < taken.traffic.size(); ++slot )
  {
    const MessageTypeTraffic& traffic = taken.traffic[ slot ];
    messages_in += traffic.messagesIn;
    bytes_in += traffic.bytesIn;
    messages_out += traffic.messagesOut;
    bytes_out += traffic.bytesOut;

    if( traffic.messagesIn == 0 && traffic.messagesOut == 0 )
      continue;

    by_type[ Message::typeName( static_cast<Message::Type>( slot ) ) ] = QJsonObject{
      { "messagesIn", static_cast<qint64>( traffic.messagesIn ) },
      { "bytesIn", static_cast<qint64>( traffic.bytesIn ) },
      { "messagesOut", static_cast<qint64>( traffic.messagesOut ) },
      { "bytesOut", static_cast<qint64>( traffic.bytesOut ) }
    };
  }

  data["uptimeMs"] = taken.uptimeMsecs;
  // The numbers this window was measured under: a CSV that does not
  // record them cannot be compared with another run.
  data["parameters"] = scalingParameters( core );
  data["byType"] = by_type;
  data["messagesIn"] = static_cast<qint64>( messages_in );
  data["bytesIn"] = static_cast<qint64>( bytes_in );
  data["messagesOut"] = static_cast<qint64>( messages_out );
  data["bytesOut"] = static_cast<qint64>( bytes_out );
  data["undecodableFramesIn"] = static_cast<qint64>( taken.undecodableFramesIn );
  data["undecodableBytesIn"] = static_cast<qint64>( taken.undecodableBytesIn );
  data["framesBelowOldestVersionIn"] = static_cast<qint64>( taken.framesBelowOldestVersionIn );
  data["connections"] = taken.connectionsEstablished;
  // The keepalive schedule in force: what the stretch made of this tick's
  // native connections.
  data["keepaliveNativeConnections"] = taken.keepaliveNativeConnections;
  data["keepaliveIntervalMsecs"] = taken.keepaliveIntervalMsecs;
  data["keepaliveCalleeIdleMsecs"] = taken.keepaliveCalleeIdleMsecs;
  data["keepaliveIdleDeadMsecs"] = taken.keepaliveIdleDeadMsecs;
  data["keepaliveAdoptedIntervalLinks"] = taken.keepaliveAdoptedIntervalLinks;
  data["keepaliveLargestAdoptedIntervalMsecs"] = taken.keepaliveLargestAdoptedIntervalMsecs;
  data["keepaliveHeardPaceLinks"] = taken.keepaliveHeardPaceLinks;
  data["effortLevel"] = EffortLevels::toString( core.keepaliveConfig().effortLevel );
  data["dialsInProgress"] = taken.dialsInProgress;
  data["handshakesCompleted"] = static_cast<qint64>( taken.handshakesCompleted );
  data["dialsAttempted"] = static_cast<qint64>( taken.dialsAttempted );
  data["dialsFailed"] = static_cast<qint64>( taken.dialsFailed );
  data["inboundAccepted"] = static_cast<qint64>( taken.inboundAccepted );

  // The dial discipline's own counters: what asked for the dials, and how
  // each one ended.
  QJsonObject dials_by_reason;
  for( std::size_t slot = 0; slot < taken.dialsByReason.size(); ++slot )
    dials_by_reason[ QLatin1String( dialReasonName( static_cast<DialReason>( slot ) ) ) ] = static_cast<qint64>( taken.dialsByReason[ slot ] );
  QJsonObject dials_by_outcome;
  for( std::size_t slot = 0; slot < taken.dialsByOutcome.size(); ++slot )
    dials_by_outcome[ QLatin1String( dialOutcomeName( static_cast<DialOutcome>( slot ) ) ) ] = static_cast<qint64>( taken.dialsByOutcome[ slot ] );
  data["dialsByReason"] = dials_by_reason;
  data["dialsByOutcome"] = dials_by_outcome;
  data["dialsDeferred"] = static_cast<qint64>( taken.dialsDeferred );
  data["dialRequestsDroppedAlreadyConnected"] = static_cast<qint64>( taken.dialRequestsDroppedAlreadyConnected );
  data["dialQueuePeakDepth"] = taken.dialQueuePeakDepth;
  data["dialRetriesScheduled"] = static_cast<qint64>( taken.dialRetriesScheduled );
  data["dialRetriesDroppedAtRecheck"] = static_cast<qint64>( taken.dialRetriesDroppedAtRecheck );
  data["dialRetriesDialed"] = static_cast<qint64>( taken.dialRetriesDialed );
  data["dialRechecksPostponed"] = static_cast<qint64>( taken.dialRechecksPostponed );
  data["dialerInFlight"] = taken.dialerInFlight;
  data["dialQueueDepth"] = taken.dialQueueDepth;
  data["prefixesGood"] = taken.prefixesGood;
  data["prefixesFiltered"] = taken.prefixesFiltered;
  // The room of whoever is online now: its gauges and its state, then
  // what the cap, the deadline and the pace did.
  data["defaultChatOnlineUsers"] = core.defaultChatOnlineUsers();
  data["defaultChatOnlineUsersPeak"] = core.defaultChatOnlineUsersPeak();
  data["defaultChatReach"] = core.defaultChatReach();
  data["gossipHints"] = core.gossipHintCount();
  data["defaultChatSendingAllowed"] = core.isDefaultChatSendingAllowed();
  data["defaultChatSendsRefused"] = static_cast<qint64>( taken.defaultChatSendsRefused );
  data["defaultChatCopiesFailed"] = static_cast<qint64>( taken.defaultChatCopiesFailed );
  data["defaultChatPaceDropped"] = static_cast<qint64>( taken.defaultChatPaceDropped );
  data["strangerChatAckedDropped"] = static_cast<qint64>( taken.strangerChatAckedDropped );
  data["strangerChatBestEffortDropped"] = static_cast<qint64>( taken.strangerChatBestEffortDropped );
  data["chatMessagesUuidTaken"] = static_cast<qint64>( taken.chatMessagesUuidTaken );
  // The witnesses: who judged a silence, and how.
  data["witnessPingsSent"] = static_cast<qint64>( taken.witnessPingsSent );
  data["verdictsByEvidence"] = static_cast<qint64>( taken.silenceVerdictsByEvidence );
  data["verdictsPeer"] = static_cast<qint64>( taken.silenceVerdictsPeer );
  data["verdictsMe"] = static_cast<qint64>( taken.silenceVerdictsMe );
  data["connectionProblemsCleared"] = static_cast<qint64>( taken.connectionProblemsCleared );
  data["judgmentsForgivenByLateTick"] = static_cast<qint64>( taken.judgmentsForgivenByLateTick );
  data["connectionProblemsInterfaces"] = taken.connectionProblemsInterfaces;
  // "Please check X": what we told, what we were told, what we did with it.
  data["peerChecksConfirmed"] = static_cast<qint64>( taken.peerChecksConfirmed );
  data["peerChecksSent"] = static_cast<qint64>( taken.peerChecksSent );
  data["fileTransferStallsAsked"] = static_cast<qint64>( taken.fileTransferStallsAsked );
  data["fileTransferStallsGivenUp"] = static_cast<qint64>( taken.fileTransferStallsGivenUp );
  data["fileChunksFromAnotherPeer"] = static_cast<qint64>( taken.fileChunksFromAnotherPeer );
  data["fileChunksOutOfBounds"] = static_cast<qint64>( taken.fileChunksOutOfBounds );
  data["peerChecksReceived"] = static_cast<qint64>( taken.peerChecksReceived );
  data["peerChecksActedOn"] = static_cast<qint64>( taken.peerChecksActedOn );
  data["linksProven"] = static_cast<qint64>( taken.linksProven );
  data["linksKeyMismatch"] = static_cast<qint64>( taken.linksKeyMismatch );
  data["unknownTypesReceived"] = static_cast<qint64>( taken.unknownTypesReceived );
  data["relayEnvelopesHeld"] = static_cast<qint64>( taken.relayEnvelopesHeld );
  data["relayEnvelopesReleased"] = static_cast<qint64>( taken.relayEnvelopesReleased );
  data["relayEnvelopesExpired"] = static_cast<qint64>( taken.relayEnvelopesExpired );
  data["relayEnvelopesReplayedByCounter"] = static_cast<qint64>( taken.relayEnvelopesReplayedByCounter );
  data["relayEnvelopesSentPlainOwnCard"] = static_cast<qint64>( taken.relayEnvelopesSentPlainOwnCard );
  data["relayEnvelopesPlainRefused"] = static_cast<qint64>( taken.relayEnvelopesPlainRefused );
  data["pluginDataReceived"] = static_cast<qint64>( taken.pluginDataReceived );
  data["pluginDataDropped"] = static_cast<qint64>( taken.pluginDataDropped );
  data["pluginDataDuplicates"] = static_cast<qint64>( taken.pluginDataDuplicates );
  data["pluginDeliveriesFailed"] = static_cast<qint64>( taken.pluginDeliveriesFailed );
  data["pluginDataHeld"] = static_cast<qint64>( taken.pluginDataHeld );
  data["pluginInvitesSent"] = static_cast<qint64>( taken.pluginInvitesSent );
  data["pluginInvitesReceived"] = static_cast<qint64>( taken.pluginInvitesReceived );
  data["pluginInvitesDropped"] = static_cast<qint64>( taken.pluginInvitesDropped );
  data["pluginInvitesSuppressed"] = static_cast<qint64>( taken.pluginInvitesSuppressed );
  data["pluginBridgeLaunches"] = static_cast<qint64>( taken.pluginBridgeLaunches );
  data["pluginBridgeLaunchesFailed"] = static_cast<qint64>( taken.pluginBridgeLaunchesFailed );
  data["pluginBridgeConnections"] = static_cast<qint64>( taken.pluginBridgeConnections );
  data["pluginBridgeAuthFailed"] = static_cast<qint64>( taken.pluginBridgeAuthFailed );
  data["pluginBridgeCommandsRefused"] = static_cast<qint64>( taken.pluginBridgeCommandsRefused );
  data["pluginBridgeOversize"] = static_cast<qint64>( taken.pluginBridgeOversize );
  data["pluginBridgeBacklogDropped"] = static_cast<qint64>( taken.pluginBridgeBacklogDropped );
  data["miniAppPagesServed"] = static_cast<qint64>( taken.miniAppPagesServed );
  data["miniAppRequestsRefused"] = static_cast<qint64>( taken.miniAppRequestsRefused );
  data["miniAppUpgradesRefused"] = static_cast<qint64>( taken.miniAppUpgradesRefused );
  data["miniAppResumes"] = static_cast<qint64>( taken.miniAppResumes );
  data["liveChannelSent"] = static_cast<qint64>( taken.liveChannelSent );
  data["liveChannelFallbackSent"] = static_cast<qint64>( taken.liveChannelFallbackSent );
  data["liveChannelNotSent"] = static_cast<qint64>( taken.liveChannelNotSent );
  data["liveChannelReceived"] = static_cast<qint64>( taken.liveChannelReceived );
  data["liveChannelFallbackReceived"] = static_cast<qint64>( taken.liveChannelFallbackReceived );
  data["liveChannelOutOfOrder"] = static_cast<qint64>( taken.liveChannelOutOfOrder );
  data["liveChannelReplayed"] = static_cast<qint64>( taken.liveChannelReplayed );
  data["liveChannelDroppedLate"] = static_cast<qint64>( taken.liveChannelDroppedLate );
  data["liveChannelAuthFailed"] = static_cast<qint64>( taken.liveChannelAuthFailed );
  data["liveChannelUnframed"] = static_cast<qint64>( taken.liveChannelUnframed );
  data["liveChannels"] = core.pluginHost().liveChannelsJson(); // paths, addresses, counters, tokens -- never a key
  data["signingKeysPinned"] = static_cast<qint64>( taken.signingKeysPinned );
  data["signingKeysRejected"] = static_cast<qint64>( taken.signingKeysRejected );
  data["identityCardsIntroduced"] = static_cast<qint64>( taken.identityCardsIntroduced );
  data["identityCardsDiscarded"] = static_cast<qint64>( taken.identityCardsDiscarded );
  data["identityCardsRejected"] = static_cast<qint64>( taken.identityCardsRejected );
  data["pinsKeptAgainstGossip"] = static_cast<qint64>( taken.pinsKeptAgainstGossip );
  data["linksRefusedOverTotal"] = static_cast<qint64>( taken.linksRefusedOverTotal );
  data["linksRefusedOverOtherKeyCeiling"] = static_cast<qint64>( taken.linksRefusedOverOtherKeyCeiling );
  data["newIdentitiesRefused"] = static_cast<qint64>( taken.newIdentitiesRefused );
  data["sendsWithheldFromAnotherKey"] = static_cast<qint64>( taken.sendsWithheldFromAnotherKey );
  data["legacyDialsWithheld"] = static_cast<qint64>( taken.legacyDialsWithheld );
  data["legacyBeepsRepeated"] = static_cast<qint64>( taken.legacyBeepsRepeated );
  data["legacyBeepUnicastsSent"] = static_cast<qint64>( taken.legacyBeepUnicastsSent );
  data["legacyInboundRefusedForPassword"] = static_cast<qint64>( taken.legacyInboundRefusedForPassword );
  data["identityCardRequestsSent"] = static_cast<qint64>( taken.identityCardRequestsSent );
  data["identityCardsSent"] = static_cast<qint64>( taken.identityCardsSent );
  data["identityCardsReceived"] = static_cast<qint64>( taken.identityCardsReceived );
  data["identityCardsUnasked"] = static_cast<qint64>( taken.identityCardsUnasked );
  data["unmetCardRowsSwept"] = static_cast<qint64>( taken.unmetCardRowsSwept );
  data["cardRowsRefused"] = static_cast<qint64>( taken.cardRowsRefused );
  data["gossipHintsEvicted"] = static_cast<qint64>( taken.gossipHintsEvicted );
  data["peerListAnswersCut"] = static_cast<qint64>( taken.peerListAnswersCut );
  data["sendQueueOverflows"] = static_cast<qint64>( taken.sendQueueOverflows );
  data["gossipHintKeyDisagreements"] = static_cast<qint64>( taken.gossipHintKeyDisagreements );
  data["relayedPeerListMessagesDropped"] = static_cast<qint64>( taken.relayedPeerListMessagesDropped );
  data["identityRequestsThroughRelay"] = static_cast<qint64>( taken.identityRequestsThroughRelay );
  data["groupSnapshotsSigned"] = static_cast<qint64>( taken.groupSnapshotsSigned );
  data["groupSnapshotsRefused"] = static_cast<qint64>( taken.groupSnapshotsRefused );
  data["groupDigestsSent"] = static_cast<qint64>( taken.groupDigestsSent );
  data["groupRequestsSent"] = static_cast<qint64>( taken.groupRequestsSent );
  data["groupSnapshotsAnswered"] = static_cast<qint64>( taken.groupSnapshotsAnswered );
  data["groupInvitationsAccepted"] = static_cast<qint64>( taken.groupInvitationsAccepted );
  data["groupInvitationsDeclined"] = static_cast<qint64>( taken.groupInvitationsDeclined );
  data["groupAcceptancesRefused"] = static_cast<qint64>( taken.groupAcceptancesRefused );
  data["groupAdoptionsRefused"] = static_cast<qint64>( taken.groupAdoptionsRefused );
  data["groupInvitationsDropped"] = static_cast<qint64>( taken.groupInvitationsDropped );
  // The links' send queues: per class, what waits now summed over
  // links (gauges), the deepest one link's queue has been, what was
  // written, and what died with a link.
  QJsonObject send_queues;
  for( quint8 index = 0; index < static_cast<quint8>( SmartSendClass::Class::NumClasses ); ++index )
  {
    const auto send_class = static_cast<SmartSendClass::Class>( index );
    QJsonObject one;
    one["queuedFrames"] = taken.sendQueuedFrames[ index ];
    one["queuedBytes"] = taken.sendQueuedBytes[ index ];
    one["peakLinkBytes"] = taken.sendQueuePeakLinkBytes[ index ];
    one["framesWritten"] = static_cast<qint64>( taken.sendQueueFramesWritten[ index ] );
    one["bytesWritten"] = static_cast<qint64>( taken.sendQueueBytesWritten[ index ] );
    send_queues[ SmartSendClass::name( send_class ) ] = one;
  }
  data["sendQueues"] = send_queues;
  data["sendQueueFramesDropped"] = static_cast<qint64>( taken.sendQueueFramesDropped );
  // The lease on the LAN: what was sent and heard in discovery datagrams.
  data["announcesSent"] = static_cast<qint64>( taken.announcesSent );
  data["byesSent"] = static_cast<qint64>( taken.byesSent );
  data["bootstrapAnswersSent"] = static_cast<qint64>( taken.bootstrapAnswersSent );
  data["unicastWritesLost"] = static_cast<qint64>( taken.unicastWritesLost );
  data["announcesHeard"] = static_cast<qint64>( taken.announcesHeard );
  data["announcesStale"] = static_cast<qint64>( taken.announcesStale );
  data["announcesRejected"] = static_cast<qint64>( taken.announcesRejected );
  data["byesHeard"] = static_cast<qint64>( taken.byesHeard );
  QJsonObject unicast_announces_sent;
  unicast_announces_sent["savedAddresses"] = static_cast<qint64>( taken.unicastAnnouncesSentToSavedAddresses );
  unicast_announces_sent["subnetLines"] = static_cast<qint64>( taken.unicastAnnouncesSentToSubnetLines );
  unicast_announces_sent["ownSubnet"] = static_cast<qint64>( taken.unicastAnnouncesSentToOwnSubnet );
  data["unicastAnnouncesSent"] = unicast_announces_sent;
  data["unicastAnnouncesAnswered"] = static_cast<qint64>( taken.unicastAnnouncesAnswered );
  data["unreachedAnswersSent"] = static_cast<qint64>( taken.unreachedAnswersSent );
  data["announcesWithheldNotPrivate"] = static_cast<qint64>( taken.announcesWithheldNotPrivate );
  data["knownAddressDialsSkipped"] = static_cast<qint64>( taken.knownAddressDialsSkipped );
  data["notListedRefused"] = QJsonObject{ { "datagrams", static_cast<qint64>( taken.notListedDatagramsDropped ) },
                                          { "links", static_cast<qint64>( taken.notListedLinksRefused ) } };
  data["discoveryDialsRefused"] = QJsonObject{ { "offLink", static_cast<qint64>( taken.discoveryDialsOffLinkDropped ) },
                                               { "newcomerBudget", static_cast<qint64>( taken.newcomerDialsRefused ) } };
  data["helloRefusals"] = QJsonObject{ { "refused", static_cast<qint64>( taken.hellosRefused ) },
                                       { "warnings", static_cast<qint64>( taken.helloRefusalWarnings ) },
                                       { "held", static_cast<qint64>( taken.helloRefusalsHeld ) } };
  data["discoveryDatagramsDropped"] = static_cast<qint64>( taken.discoveryDatagramsDropped );
  data["discoveryDatagramsOtherPassword"] = static_cast<qint64>( taken.discoveryDatagramsOtherPassword );
  data["announcesOutOfSight"] = static_cast<qint64>( taken.announcesOutOfSight );
  data["dialsWithheldOutOfSight"] = static_cast<qint64>( taken.dialsWithheldOutOfSight );
  data["peersClosedOutOfSight"] = static_cast<qint64>( taken.peersClosedOutOfSight );
  data["peersClosedSightNotDeclared"] = static_cast<qint64>( taken.peersClosedSightNotDeclared );
  data["circlesHoldOverflows"] = static_cast<qint64>( taken.circlesHoldOverflows );
  data["linksClosedByPeerOutOfSight"] = static_cast<qint64>( taken.linksClosedByPeerOutOfSight );
  data["groupCopiesWithdrawnOutOfSight"] = static_cast<qint64>( taken.groupCopiesWithdrawnOutOfSight );
  data["relayEnvelopesRefusedOutOfSight"] = static_cast<qint64>( taken.relayEnvelopesRefusedOutOfSight );
  data["legacyPeersRefusedOutOfSight"] = static_cast<qint64>( taken.legacyPeersRefusedOutOfSight );
  data["legacyHandshakesEndedOutOfSight"] = static_cast<qint64>( taken.legacyHandshakesEndedOutOfSight );
  data["leasesExpired"] = static_cast<qint64>( taken.leasesExpired );
  data["probesOnSilence"] = static_cast<qint64>( taken.probesOnSilence );
  data["connectRequestsSkipped"] = static_cast<qint64>( taken.connectRequestsSkipped );
  data["announcedVersionRequests"] = static_cast<qint64>( taken.announcedVersionRequests );
  data["gossipEventsWithheld"] = static_cast<qint64>( taken.gossipEventsWithheld );
  data["peerListRequestsForUnreached"] = static_cast<qint64>( taken.peerListRequestsForUnreached );
  data["announcePeriodMsecs"] = taken.announcePeriodMsecs;
  data["announceHeardPeers"] = taken.announceHeardPeers;
  QJsonObject peer_checks_ignored;
  for( auto it = taken.peerChecksIgnored.cbegin(); it != taken.peerChecksIgnored.cend(); ++it )
    peer_checks_ignored.insert( it.key(), static_cast<qint64>( it.value() ) );
  data["peerChecksIgnored"] = peer_checks_ignored;
  data["worstCoreTickLatenessMs"] = taken.worstCoreTickLatenessMsecs;
  data["worstNetworkTickLatenessMs"] = taken.worstNetworkTickLatenessMsecs;
  data["worstCoreTickAtMs"] = taken.worstCoreTickAtMsecsSinceEpoch;
  data["worstNetworkTickAtMs"] = taken.worstNetworkTickAtMsecsSinceEpoch;
  data["guiStallCount"] = static_cast<qint64>( taken.guiStalls );
  data["worstGuiStallMs"] = taken.worstGuiStallMsecs;
  data["worstGuiStallAtMs"] = taken.worstGuiStallAtMsecsSinceEpoch;
  data["guiStallOngoingMs"] = taken.guiStallOngoingMsecs;
  data["onlineUserCount"] = core.userManager().countOnlineUsers();
  data["previousExit"] = core.previousExitReason();
  return data;
}

QJsonObject NetworkStatsJson::scalingParameters( const Core& core )
{
  QJsonObject parameters = GossipConfigStore::toJsonObject( core.gossipConfig() );
  const QJsonObject keepalive = KeepaliveConfigStore::toJsonObject( core.keepaliveConfig(), core.outboxConfig() );
  for( auto it = keepalive.constBegin(); it != keepalive.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject dial = DialConfigStore::toJsonObject( core.dialConfig() );
  for( auto it = dial.constBegin(); it != dial.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject limits = NetworkLimitsConfigStore::toJsonObject( core.networkLimitsConfig() );
  for( auto it = limits.constBegin(); it != limits.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject announce = AnnounceConfigStore::toJsonObject( core.announceConfig() );
  for( auto it = announce.constBegin(); it != announce.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject default_chat = DefaultChatConfigStore::toJsonObject( core.defaultChatConfig() );
  for( auto it = default_chat.constBegin(); it != default_chat.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject stranger_chat = StrangerChatConfigStore::toJsonObject( core.strangerChatConfig() );
  for( auto it = stranger_chat.constBegin(); it != stranger_chat.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject groups = GroupsConfigStore::toJsonObject( core.groupsConfig() );
  for( auto it = groups.constBegin(); it != groups.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject message_change = MessageChangeConfigStore::toJsonObject( core.messageChangeConfig() );
  for( auto it = message_change.constBegin(); it != message_change.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject connection_test = ConnectionTestConfigStore::toJsonObject( core.connectionTestConfig() );
  for( auto it = connection_test.constBegin(); it != connection_test.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject database = DatabaseConfigStore::toJsonObject( core.databaseConfig() );
  for( auto it = database.constBegin(); it != database.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject classifier = NetworkClassifierConfigStore::toJsonObject( core.networkClassifier().config() );
  for( auto it = classifier.constBegin(); it != classifier.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject plugins = PluginConfigStore::toJsonObject( core.pluginConfig() );
  for( auto it = plugins.constBegin(); it != plugins.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject console = ConsoleConfigStore::toJsonObject( core.consoleConfig() );
  for( auto it = console.constBegin(); it != console.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject mesh = MeshConfigStore::toJsonObject( core.meshConfig() );
  for( auto it = mesh.constBegin(); it != mesh.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject wake = WakeConfigStore::toJsonObject( core.wakeConfig() );
  for( auto it = wake.constBegin(); it != wake.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject update = UpdateConfigStore::toJsonObject( core.updateConfig() );
  for( auto it = update.constBegin(); it != update.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  const QJsonObject diagnostics = DiagnosticsConfigStore::toJsonObject( core.diagnosticsConfig() );
  for( auto it = diagnostics.constBegin(); it != diagnostics.constEnd(); ++it )
    parameters.insert( it.key(), it.value() );
  return parameters;
}
