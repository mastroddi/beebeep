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


#include "NetworkStats.h"
#include <QDateTime>

#include <algorithm>

namespace
{

constexpr auto c_relaxed = std::memory_order_relaxed;

} // anonymous namespace

NetworkStats::NetworkStats()
{
  reset();
}

bool NetworkStats::isCountableType( Message::Type message_type ) noexcept
{
  const auto type_value = static_cast<qint32>( message_type );
  return type_value >= 0 && static_cast<std::size_t>( type_value ) < c_messageTypeCount;
}

void NetworkStats::countMessageSent( Message::Type message_type, qint64 wire_bytes ) noexcept
{
  if( !isCountableType( message_type ) )
    return;

  const auto slot = static_cast<std::size_t>( message_type );
  m_messagesOut[ slot ].fetch_add( 1, c_relaxed );
  m_bytesOut[ slot ].fetch_add( static_cast<quint64>( std::max<qint64>( wire_bytes, 0 ) ), c_relaxed );
}

void NetworkStats::countSendQueueChange( SmartSendClass::Class send_class, qint64 frames_delta, qint64 bytes_delta, qint64 link_queued_bytes ) noexcept
{
  const auto slot = static_cast<std::size_t>( send_class );
  if( slot >= c_sendClassCount )
    return;

  m_sendQueuedFrames[ slot ].fetch_add( frames_delta, c_relaxed );
  m_sendQueuedBytes[ slot ].fetch_add( bytes_delta, c_relaxed );
  qint64 peak = m_sendQueuePeakLinkBytes[ slot ].load( c_relaxed );
  while( link_queued_bytes > peak && !m_sendQueuePeakLinkBytes[ slot ].compare_exchange_weak( peak, link_queued_bytes, c_relaxed ) )
  {
  }
}

void NetworkStats::countSendQueueWritten( SmartSendClass::Class send_class, qint64 wire_bytes ) noexcept
{
  const auto slot = static_cast<std::size_t>( send_class );
  if( slot >= c_sendClassCount )
    return;

  m_sendQueueFramesWritten[ slot ].fetch_add( 1, c_relaxed );
  m_sendQueueBytesWritten[ slot ].fetch_add( static_cast<quint64>( std::max<qint64>( wire_bytes, 0 ) ), c_relaxed );
}

void NetworkStats::countSendQueueDropped( qint64 frames ) noexcept
{
  m_sendQueueFramesDropped.fetch_add( static_cast<quint64>( std::max<qint64>( frames, 0 ) ), c_relaxed );
}

void NetworkStats::countMessageReceived( Message::Type message_type, qint64 wire_bytes ) noexcept
{
  if( !isCountableType( message_type ) )
    return;

  const auto slot = static_cast<std::size_t>( message_type );
  m_messagesIn[ slot ].fetch_add( 1, c_relaxed );
  m_bytesIn[ slot ].fetch_add( static_cast<quint64>( std::max<qint64>( wire_bytes, 0 ) ), c_relaxed );
}

void NetworkStats::countUndecodableFrame( qint64 wire_bytes ) noexcept
{
  m_undecodableFramesIn.fetch_add( 1, c_relaxed );
  m_undecodableBytesIn.fetch_add( static_cast<quint64>( std::max<qint64>( wire_bytes, 0 ) ), c_relaxed );
}

void NetworkStats::countFrameBelowOldestVersion() noexcept
{
  m_framesBelowOldestVersionIn.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDialStarted( DialReason reason ) noexcept
{
  m_dialsAttempted.fetch_add( 1, c_relaxed );
  m_dialsInProgress.fetch_add( 1, c_relaxed );

  const auto slot = static_cast<std::size_t>( reason );
  if( slot < m_dialsByReason.size() )
    m_dialsByReason[ slot ].fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDialFinished( std::optional<DialOutcome> outcome ) noexcept
{
  m_dialsInProgress.fetch_sub( 1, c_relaxed );
  if( outcome != DialOutcome::Handshaked )
    m_dialsFailed.fetch_add( 1, c_relaxed );

  if( !outcome.has_value() )
    return;

  const auto slot = static_cast<std::size_t>( *outcome );
  if( slot < m_dialsByOutcome.size() )
    m_dialsByOutcome[ slot ].fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDialDeferred() noexcept
{
  m_dialsDeferred.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDialRequestDroppedAlreadyConnected() noexcept
{
  m_dialRequestsDroppedAlreadyConnected.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDialRetryScheduled() noexcept
{
  m_dialRetriesScheduled.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDialRetryDroppedAtRecheck() noexcept
{
  m_dialRetriesDroppedAtRecheck.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDialRetryDialed() noexcept
{
  m_dialRetriesDialed.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDialRecheckPostponed() noexcept
{
  m_dialRechecksPostponed.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDefaultChatSendRefused() noexcept
{
  m_defaultChatSendsRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDefaultChatCopiesFailed( int copies ) noexcept
{
  m_defaultChatCopiesFailed.fetch_add( static_cast<quint64>( std::max( 0, copies ) ), c_relaxed );
}

void NetworkStats::noteDefaultChatPaceDropped() noexcept
{
  m_defaultChatPaceDropped.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteStrangerChatAckedDropped() noexcept
{
  m_strangerChatAckedDropped.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteStrangerChatBestEffortDropped() noexcept
{
  m_strangerChatBestEffortDropped.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteChatMessageUuidTaken() noexcept
{
  m_chatMessagesUuidTaken.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteWitnessPingsSent( int pings ) noexcept
{
  m_witnessPingsSent.fetch_add( static_cast<quint64>( std::max( 0, pings ) ), c_relaxed );
}

void NetworkStats::noteSilenceVerdictByEvidence() noexcept
{
  m_silenceVerdictsByEvidence.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteSilenceVerdictPeer() noexcept
{
  m_silenceVerdictsPeer.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteSilenceVerdictMe() noexcept
{
  m_silenceVerdictsMe.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteConnectionProblemsCleared() noexcept
{
  m_connectionProblemsCleared.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteJudgmentsForgivenByLateTick( int judgments ) noexcept
{
  m_judgmentsForgivenByLateTick.fetch_add( static_cast<quint64>( std::max( 0, judgments ) ), c_relaxed );
}

void NetworkStats::noteConnectionProblemsInterfaces( qint64 interfaces ) noexcept
{
  m_connectionProblemsInterfaces.store( interfaces, c_relaxed );
}

void NetworkStats::notePeerCheckConfirmed() noexcept
{
  m_peerChecksConfirmed.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteFileTransferStallAsked() noexcept
{
  m_fileTransferStallsAsked.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteFileTransferStallGivenUp() noexcept
{
  m_fileTransferStallsGivenUp.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteFileChunkFromAnotherPeer() noexcept
{
  m_fileChunksFromAnotherPeer.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteFileChunkOutOfBounds() noexcept
{
  m_fileChunksOutOfBounds.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePeerChecksSent( int messages ) noexcept
{
  m_peerChecksSent.fetch_add( static_cast<quint64>( std::max( 0, messages ) ), c_relaxed );
}

void NetworkStats::notePeerCheckReceived() noexcept
{
  m_peerChecksReceived.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePeerCheckActedOn() noexcept
{
  m_peerChecksActedOn.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLinkProven() noexcept
{
  m_linksProven.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLinkKeyMismatch() noexcept
{
  m_linksKeyMismatch.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteRelayEnvelopeHeld() noexcept
{
  m_relayEnvelopesHeld.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteRelayEnvelopeReleased() noexcept
{
  m_relayEnvelopesReleased.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteRelayEnvelopeExpired() noexcept
{
  m_relayEnvelopesExpired.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteRelayEnvelopeReplayedByCounter() noexcept
{
  m_relayEnvelopesReplayedByCounter.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteRelayEnvelopeSentPlainOwnCard() noexcept
{
  m_relayEnvelopesSentPlainOwnCard.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteRelayEnvelopePlainRefused() noexcept
{
  m_relayEnvelopesPlainRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteUnknownTypeReceived() noexcept
{
  m_unknownTypesReceived.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginDataReceived() noexcept
{
  m_pluginDataReceived.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginDataDropped() noexcept
{
  m_pluginDataDropped.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginDataDuplicate() noexcept
{
  m_pluginDataDuplicates.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginDeliveryFailed() noexcept
{
  m_pluginDeliveriesFailed.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginDataHeld() noexcept
{
  m_pluginDataHeld.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginBridgeLaunch() noexcept
{
  m_pluginBridgeLaunches.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginBridgeLaunchFailed() noexcept
{
  m_pluginBridgeLaunchesFailed.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginBridgeConnection() noexcept
{
  m_pluginBridgeConnections.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginBridgeAuthFailed() noexcept
{
  m_pluginBridgeAuthFailed.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginBridgeCommandRefused() noexcept
{
  m_pluginBridgeCommandsRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginBridgeOversize() noexcept
{
  m_pluginBridgeOversize.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginBridgeBacklogDropped() noexcept
{
  m_pluginBridgeBacklogDropped.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteMiniAppPagesServed() noexcept
{
  m_miniAppPagesServed.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteMiniAppRequestsRefused() noexcept
{
  m_miniAppRequestsRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteMiniAppUpgradesRefused() noexcept
{
  m_miniAppUpgradesRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteMiniAppResumes() noexcept
{
  m_miniAppResumes.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginInviteSent() noexcept
{
  m_pluginInvitesSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginInviteReceived() noexcept
{
  m_pluginInvitesReceived.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginInviteDropped() noexcept
{
  m_pluginInvitesDropped.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePluginInviteSuppressed() noexcept
{
  m_pluginInvitesSuppressed.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLiveChannelSent() noexcept
{
  m_liveChannelSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLiveChannelFallbackSent() noexcept
{
  m_liveChannelFallbackSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLiveChannelNotSent() noexcept
{
  m_liveChannelNotSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLiveChannelReceived() noexcept
{
  m_liveChannelReceived.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLiveChannelFallbackReceived() noexcept
{
  m_liveChannelFallbackReceived.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLiveChannelOutOfOrder() noexcept
{
  m_liveChannelOutOfOrder.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLiveChannelReplayed() noexcept
{
  m_liveChannelReplayed.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLiveChannelDroppedLate() noexcept
{
  m_liveChannelDroppedLate.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLiveChannelAuthFailed() noexcept
{
  m_liveChannelAuthFailed.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLiveChannelUnframed() noexcept
{
  m_liveChannelUnframed.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteSigningKeyPinned() noexcept
{
  m_signingKeysPinned.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteSigningKeyRejected() noexcept
{
  m_signingKeysRejected.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteIdentityCardIntroduced() noexcept
{
  m_identityCardsIntroduced.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteIdentityCardDiscarded() noexcept
{
  m_identityCardsDiscarded.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteIdentityCardRejected() noexcept
{
  m_identityCardsRejected.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePinKeptAgainstGossip() noexcept
{
  m_pinsKeptAgainstGossip.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLinkRefusedOverTotal() noexcept
{
  m_linksRefusedOverTotal.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLinkRefusedOverOtherKeyCeiling() noexcept
{
  m_linksRefusedOverOtherKeyCeiling.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteNewIdentityRefused() noexcept
{
  m_newIdentitiesRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteSendWithheldFromAnotherKey() noexcept
{
  m_sendsWithheldFromAnotherKey.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLegacyDialWithheld() noexcept
{
  m_legacyDialsWithheld.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLegacyBeepRepeated() noexcept
{
  m_legacyBeepsRepeated.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLegacyBeepUnicastSent() noexcept
{
  m_legacyBeepUnicastsSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLegacyInboundRefusedForPassword() noexcept
{
  m_legacyInboundRefusedForPassword.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteIdentityCardRequestSent() noexcept
{
  m_identityCardRequestsSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteIdentityCardSent() noexcept
{
  m_identityCardsSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteIdentityCardReceived() noexcept
{
  m_identityCardsReceived.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteIdentityCardUnasked() noexcept
{
  m_identityCardsUnasked.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteRelayedPeerListMessageDropped() noexcept
{
  m_relayedPeerListMessagesDropped.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGossipHintKeyDisagreement() noexcept
{
  m_gossipHintKeyDisagreements.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGossipHintEvicted() noexcept
{
  m_gossipHintsEvicted.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePeerListAnswerCut() noexcept
{
  m_peerListAnswersCut.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteSendQueueOverflow() noexcept
{
  m_sendQueueOverflows.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteCardRowRefused() noexcept
{
  m_cardRowsRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteUnmetCardRowSwept() noexcept
{
  m_unmetCardRowsSwept.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteIdentityRequestThroughRelay() noexcept
{
  m_identityRequestsThroughRelay.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGroupSnapshotSigned() noexcept
{
  m_groupSnapshotsSigned.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGroupSnapshotRefused() noexcept
{
  m_groupSnapshotsRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGroupDigestSent() noexcept
{
  m_groupDigestsSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGroupRequestSent() noexcept
{
  m_groupRequestsSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGroupSnapshotAnswered() noexcept
{
  m_groupSnapshotsAnswered.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGroupInvitationAccepted() noexcept
{
  m_groupInvitationsAccepted.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGroupInvitationDeclined() noexcept
{
  m_groupInvitationsDeclined.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGroupAcceptanceRefused() noexcept
{
  m_groupAcceptancesRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGroupInvitationDropped() noexcept
{
  m_groupInvitationsDropped.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGroupAdoptionRefused() noexcept
{
  m_groupAdoptionsRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteAnnounceSent() noexcept
{
  m_announcesSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteByeSent() noexcept
{
  m_byesSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteBootstrapAnswerSent() noexcept
{
  m_bootstrapAnswersSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteUnicastWriteLost() noexcept
{
  m_unicastWritesLost.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteAnnounceHeard() noexcept
{
  m_announcesHeard.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteAnnounceStale() noexcept
{
  m_announcesStale.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteUnicastAnnounceSent( SmartUnicastAnnounce::Kind kind ) noexcept
{
  const auto index = static_cast<size_t>( kind );
  if( index < m_unicastAnnouncesSent.size() )
    m_unicastAnnouncesSent[ index ].fetch_add( 1, c_relaxed );
}

void NetworkStats::noteUnicastAnnounceAnswered() noexcept
{
  m_unicastAnnouncesAnswered.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteUnreachedAnswerSent() noexcept
{
  m_unreachedAnswersSent.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteAnnounceWithheldNotPrivate() noexcept
{
  m_announcesWithheldNotPrivate.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteKnownAddressDialSkipped() noexcept
{
  m_knownAddressDialsSkipped.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteNotListedDatagramDropped() noexcept
{
  m_notListedDatagramsDropped.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteNotListedLinkRefused() noexcept
{
  m_notListedLinksRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDiscoveryDialOffLinkDropped() noexcept
{
  m_discoveryDialsOffLinkDropped.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteNewcomerDialRefused() noexcept
{
  m_newcomerDialsRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteHelloRefused() noexcept
{
  m_hellosRefused.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteHelloRefusalWarning() noexcept
{
  m_helloRefusalWarnings.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteHelloRefusalHeld() noexcept
{
  m_helloRefusalsHeld.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteAnnounceRejected() noexcept
{
  m_announcesRejected.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteByeHeard() noexcept
{
  m_byesHeard.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDiscoveryDatagramDropped() noexcept
{
  m_discoveryDatagramsDropped.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDiscoveryDatagramOfOtherPassword() noexcept
{
  m_discoveryDatagramsOtherPassword.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteAnnounceOutOfSight() noexcept
{
  m_announcesOutOfSight.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteDialWithheldOutOfSight() noexcept
{
  m_dialsWithheldOutOfSight.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePeerClosedOutOfSight() noexcept
{
  m_peersClosedOutOfSight.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePeerClosedSightNotDeclared() noexcept
{
  m_peersClosedSightNotDeclared.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteCirclesHoldOverflow() noexcept
{
  m_circlesHoldOverflows.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLinkClosedByPeerOutOfSight() noexcept
{
  m_linksClosedByPeerOutOfSight.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGroupCopiesWithdrawnOutOfSight( int copies ) noexcept
{
  m_groupCopiesWithdrawnOutOfSight.fetch_add( static_cast<quint64>( std::max( 0, copies ) ), c_relaxed );
}

void NetworkStats::noteRelayEnvelopeRefusedOutOfSight() noexcept
{
  m_relayEnvelopesRefusedOutOfSight.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLegacyPeerRefusedOutOfSight() noexcept
{
  m_legacyPeersRefusedOutOfSight.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLegacyHandshakeEndedOutOfSight() noexcept
{
  m_legacyHandshakesEndedOutOfSight.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteLeaseExpired() noexcept
{
  m_leasesExpired.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteConnectRequestSkipped() noexcept
{
  m_connectRequestsSkipped.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteAnnouncedVersionRequest() noexcept
{
  m_announcedVersionRequests.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteGossipEventWithheld() noexcept
{
  m_gossipEventsWithheld.fetch_add( 1, c_relaxed );
}

void NetworkStats::notePeerListRequestForUnreached() noexcept
{
  m_peerListRequestsForUnreached.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteProbeOnSilence() noexcept
{
  m_probesOnSilence.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteAnnounceSchedule( qint64 period_msecs, qint64 heard_peers ) noexcept
{
  m_announcePeriodMsecs.store( period_msecs, c_relaxed );
  m_announceHeardPeers.store( heard_peers, c_relaxed );
}

void NetworkStats::notePeerCheckIgnored( PeerCheckProtocol::IgnoreReason reason ) noexcept
{
  const auto index = static_cast<std::size_t>( reason );
  if( index < m_peerChecksIgnored.size() )
    m_peerChecksIgnored[ index ].fetch_add( 1, c_relaxed );
}

void NetworkStats::noteKeepaliveSchedule( qint64 native_connections, qint64 interval_msecs, qint64 callee_idle_msecs, qint64 idle_dead_msecs ) noexcept
{
  m_keepaliveNativeConnections.store( native_connections, c_relaxed );
  m_keepaliveIntervalMsecs.store( interval_msecs, c_relaxed );
  m_keepaliveCalleeIdleMsecs.store( callee_idle_msecs, c_relaxed );
  m_keepaliveIdleDeadMsecs.store( idle_dead_msecs, c_relaxed );
}

void NetworkStats::noteKeepaliveAdoption( qint64 adopted_links, qint64 largest_adopted_msecs ) noexcept
{
  m_keepaliveAdoptedIntervalLinks.store( adopted_links, c_relaxed );
  m_keepaliveLargestAdoptedIntervalMsecs.store( largest_adopted_msecs, c_relaxed );
}

void NetworkStats::noteKeepaliveHeardPaceLinks( qint64 heard_pace_links ) noexcept
{
  m_keepaliveHeardPaceLinks.store( heard_pace_links, c_relaxed );
}

void NetworkStats::noteDialerState( qint64 in_flight, qint64 queue_depth ) noexcept
{
  m_dialerInFlight.store( in_flight, c_relaxed );
  m_dialQueueDepth.store( queue_depth, c_relaxed );
}

void NetworkStats::notePrefixState( qint64 good, qint64 filtered ) noexcept
{
  m_prefixesGood.store( good, c_relaxed );
  m_prefixesFiltered.store( filtered, c_relaxed );
}

void NetworkStats::noteDialQueueDepth( qint64 depth ) noexcept
{
  qint64 deepest_so_far = m_dialQueuePeakDepth.load( c_relaxed );
  while( depth > deepest_so_far && !m_dialQueuePeakDepth.compare_exchange_weak( deepest_so_far, depth, c_relaxed, c_relaxed ) )
  {
    // compare_exchange_weak refreshed deepest_so_far; loop until this
    // sample wins or a deeper one is already in.
  }
}

void NetworkStats::noteInboundAccepted() noexcept
{
  m_inboundAccepted.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteHandshakeCompleted() noexcept
{
  m_handshakesCompleted.fetch_add( 1, c_relaxed );
  m_connectionsEstablished.fetch_add( 1, c_relaxed );
}

void NetworkStats::noteEstablishedConnectionClosed() noexcept
{
  m_connectionsEstablished.fetch_sub( 1, c_relaxed );
}

void NetworkStats::recordWorstLateness( std::atomic<qint64>& target, std::atomic<qint64>& when_target, qint64 lateness_msecs ) noexcept
{
  if( lateness_msecs <= 0 )
    return;

  qint64 worst_so_far = target.load( c_relaxed );
  while( lateness_msecs > worst_so_far )
  {
    if( target.compare_exchange_weak( worst_so_far, lateness_msecs, c_relaxed, c_relaxed ) )
    {
      when_target.store( QDateTime::currentMSecsSinceEpoch(), c_relaxed );
      return;
    }
    // compare_exchange_weak refreshed worst_so_far with what was actually
    // there; loop until either this sample wins or a larger one is in.
  }
}

void NetworkStats::setTickIntervalMsecs( int interval_msecs ) noexcept
{
  if( interval_msecs < 1 )
    return;

  m_tickIntervalMsecs.store( interval_msecs, c_relaxed );
}

void NetworkStats::noteCoreTickGap( qint64 gap_msecs ) noexcept
{
  recordWorstLateness( m_worstCoreTickLatenessMsecs, m_worstCoreTickAtMsecsSinceEpoch, gap_msecs - m_tickIntervalMsecs.load( c_relaxed ) );
}

void NetworkStats::noteNetworkTickGap( qint64 gap_msecs ) noexcept
{
  recordWorstLateness( m_worstNetworkTickLatenessMsecs, m_worstNetworkTickAtMsecsSinceEpoch, gap_msecs - m_tickIntervalMsecs.load( c_relaxed ) );
}

void NetworkStats::noteGuiStallOngoing( qint64 overdue_msecs ) noexcept
{
  m_guiStallOngoingMsecs.store( overdue_msecs, c_relaxed );
}

void NetworkStats::noteGuiStallEnded( qint64 duration_msecs ) noexcept
{
  m_guiStalls.fetch_add( 1, c_relaxed );
  recordWorstLateness( m_worstGuiStallMsecs, m_worstGuiStallAtMsecsSinceEpoch, duration_msecs );
  m_guiStallOngoingMsecs.store( 0, c_relaxed );
}

NetworkStatsSnapshot NetworkStats::snapshot() const
{
  NetworkStatsSnapshot taken;

  for( std::size_t slot = 0; slot < c_messageTypeCount; ++slot )
  {
    taken.traffic[ slot ].messagesIn = m_messagesIn[ slot ].load( c_relaxed );
    taken.traffic[ slot ].bytesIn = m_bytesIn[ slot ].load( c_relaxed );
    taken.traffic[ slot ].messagesOut = m_messagesOut[ slot ].load( c_relaxed );
    taken.traffic[ slot ].bytesOut = m_bytesOut[ slot ].load( c_relaxed );
  }

  for( std::size_t slot = 0; slot < c_sendClassCount; ++slot )
  {
    taken.sendQueuedFrames[ slot ] = m_sendQueuedFrames[ slot ].load( c_relaxed );
    taken.sendQueuedBytes[ slot ] = m_sendQueuedBytes[ slot ].load( c_relaxed );
    taken.sendQueuePeakLinkBytes[ slot ] = m_sendQueuePeakLinkBytes[ slot ].load( c_relaxed );
    taken.sendQueueFramesWritten[ slot ] = m_sendQueueFramesWritten[ slot ].load( c_relaxed );
    taken.sendQueueBytesWritten[ slot ] = m_sendQueueBytesWritten[ slot ].load( c_relaxed );
  }
  taken.sendQueueFramesDropped = m_sendQueueFramesDropped.load( c_relaxed );

  taken.undecodableFramesIn = m_undecodableFramesIn.load( c_relaxed );
  taken.undecodableBytesIn = m_undecodableBytesIn.load( c_relaxed );
  taken.framesBelowOldestVersionIn = m_framesBelowOldestVersionIn.load( c_relaxed );

  taken.handshakesCompleted = m_handshakesCompleted.load( c_relaxed );
  taken.dialsAttempted = m_dialsAttempted.load( c_relaxed );
  taken.dialsFailed = m_dialsFailed.load( c_relaxed );
  taken.inboundAccepted = m_inboundAccepted.load( c_relaxed );

  for( std::size_t slot = 0; slot < m_dialsByReason.size(); ++slot )
    taken.dialsByReason[ slot ] = m_dialsByReason[ slot ].load( c_relaxed );
  for( std::size_t slot = 0; slot < m_dialsByOutcome.size(); ++slot )
    taken.dialsByOutcome[ slot ] = m_dialsByOutcome[ slot ].load( c_relaxed );
  taken.dialsDeferred = m_dialsDeferred.load( c_relaxed );
  taken.dialRequestsDroppedAlreadyConnected = m_dialRequestsDroppedAlreadyConnected.load( c_relaxed );
  taken.dialRetriesScheduled = m_dialRetriesScheduled.load( c_relaxed );
  taken.dialRetriesDroppedAtRecheck = m_dialRetriesDroppedAtRecheck.load( c_relaxed );
  taken.dialRetriesDialed = m_dialRetriesDialed.load( c_relaxed );
  taken.dialRechecksPostponed = m_dialRechecksPostponed.load( c_relaxed );
  taken.defaultChatSendsRefused = m_defaultChatSendsRefused.load( c_relaxed );
  taken.defaultChatCopiesFailed = m_defaultChatCopiesFailed.load( c_relaxed );
  taken.defaultChatPaceDropped = m_defaultChatPaceDropped.load( c_relaxed );
  taken.strangerChatAckedDropped = m_strangerChatAckedDropped.load( c_relaxed );
  taken.strangerChatBestEffortDropped = m_strangerChatBestEffortDropped.load( c_relaxed );
  taken.chatMessagesUuidTaken = m_chatMessagesUuidTaken.load( c_relaxed );
  taken.witnessPingsSent = m_witnessPingsSent.load( c_relaxed );
  taken.silenceVerdictsByEvidence = m_silenceVerdictsByEvidence.load( c_relaxed );
  taken.silenceVerdictsPeer = m_silenceVerdictsPeer.load( c_relaxed );
  taken.silenceVerdictsMe = m_silenceVerdictsMe.load( c_relaxed );
  taken.connectionProblemsCleared = m_connectionProblemsCleared.load( c_relaxed );
  taken.judgmentsForgivenByLateTick = m_judgmentsForgivenByLateTick.load( c_relaxed );
  taken.connectionProblemsInterfaces = m_connectionProblemsInterfaces.load( c_relaxed );
  taken.peerChecksConfirmed = m_peerChecksConfirmed.load( c_relaxed );
  taken.peerChecksSent = m_peerChecksSent.load( c_relaxed );
  taken.fileTransferStallsAsked = m_fileTransferStallsAsked.load( c_relaxed );
  taken.fileTransferStallsGivenUp = m_fileTransferStallsGivenUp.load( c_relaxed );
  taken.fileChunksFromAnotherPeer = m_fileChunksFromAnotherPeer.load( c_relaxed );
  taken.fileChunksOutOfBounds = m_fileChunksOutOfBounds.load( c_relaxed );
  taken.peerChecksReceived = m_peerChecksReceived.load( c_relaxed );
  taken.peerChecksActedOn = m_peerChecksActedOn.load( c_relaxed );
  taken.linksProven = m_linksProven.load( c_relaxed );
  taken.linksKeyMismatch = m_linksKeyMismatch.load( c_relaxed );
  taken.unknownTypesReceived = m_unknownTypesReceived.load( c_relaxed );
  taken.relayEnvelopesHeld = m_relayEnvelopesHeld.load( c_relaxed );
  taken.relayEnvelopesReleased = m_relayEnvelopesReleased.load( c_relaxed );
  taken.relayEnvelopesExpired = m_relayEnvelopesExpired.load( c_relaxed );
  taken.relayEnvelopesReplayedByCounter = m_relayEnvelopesReplayedByCounter.load( c_relaxed );
  taken.relayEnvelopesSentPlainOwnCard = m_relayEnvelopesSentPlainOwnCard.load( c_relaxed );
  taken.relayEnvelopesPlainRefused = m_relayEnvelopesPlainRefused.load( c_relaxed );
  taken.pluginDataReceived = m_pluginDataReceived.load( c_relaxed );
  taken.pluginDataDropped = m_pluginDataDropped.load( c_relaxed );
  taken.pluginDataDuplicates = m_pluginDataDuplicates.load( c_relaxed );
  taken.pluginDeliveriesFailed = m_pluginDeliveriesFailed.load( c_relaxed );
  taken.pluginDataHeld = m_pluginDataHeld.load( c_relaxed );
  taken.pluginInvitesSent = m_pluginInvitesSent.load( c_relaxed );
  taken.pluginInvitesReceived = m_pluginInvitesReceived.load( c_relaxed );
  taken.pluginInvitesDropped = m_pluginInvitesDropped.load( c_relaxed );
  taken.pluginInvitesSuppressed = m_pluginInvitesSuppressed.load( c_relaxed );
  taken.pluginBridgeLaunches = m_pluginBridgeLaunches.load( c_relaxed );
  taken.pluginBridgeLaunchesFailed = m_pluginBridgeLaunchesFailed.load( c_relaxed );
  taken.pluginBridgeConnections = m_pluginBridgeConnections.load( c_relaxed );
  taken.pluginBridgeAuthFailed = m_pluginBridgeAuthFailed.load( c_relaxed );
  taken.pluginBridgeCommandsRefused = m_pluginBridgeCommandsRefused.load( c_relaxed );
  taken.pluginBridgeOversize = m_pluginBridgeOversize.load( c_relaxed );
  taken.pluginBridgeBacklogDropped = m_pluginBridgeBacklogDropped.load( c_relaxed );
  taken.miniAppPagesServed = m_miniAppPagesServed.load( c_relaxed );
  taken.miniAppRequestsRefused = m_miniAppRequestsRefused.load( c_relaxed );
  taken.miniAppUpgradesRefused = m_miniAppUpgradesRefused.load( c_relaxed );
  taken.miniAppResumes = m_miniAppResumes.load( c_relaxed );
  taken.liveChannelSent = m_liveChannelSent.load( c_relaxed );
  taken.liveChannelFallbackSent = m_liveChannelFallbackSent.load( c_relaxed );
  taken.liveChannelNotSent = m_liveChannelNotSent.load( c_relaxed );
  taken.liveChannelReceived = m_liveChannelReceived.load( c_relaxed );
  taken.liveChannelFallbackReceived = m_liveChannelFallbackReceived.load( c_relaxed );
  taken.liveChannelOutOfOrder = m_liveChannelOutOfOrder.load( c_relaxed );
  taken.liveChannelReplayed = m_liveChannelReplayed.load( c_relaxed );
  taken.liveChannelDroppedLate = m_liveChannelDroppedLate.load( c_relaxed );
  taken.liveChannelAuthFailed = m_liveChannelAuthFailed.load( c_relaxed );
  taken.liveChannelUnframed = m_liveChannelUnframed.load( c_relaxed );
  taken.signingKeysPinned = m_signingKeysPinned.load( c_relaxed );
  taken.signingKeysRejected = m_signingKeysRejected.load( c_relaxed );
  taken.identityCardsIntroduced = m_identityCardsIntroduced.load( c_relaxed );
  taken.identityCardsDiscarded = m_identityCardsDiscarded.load( c_relaxed );
  taken.identityCardsRejected = m_identityCardsRejected.load( c_relaxed );
  taken.pinsKeptAgainstGossip = m_pinsKeptAgainstGossip.load( c_relaxed );
  taken.linksRefusedOverTotal = m_linksRefusedOverTotal.load( c_relaxed );
  taken.linksRefusedOverOtherKeyCeiling = m_linksRefusedOverOtherKeyCeiling.load( c_relaxed );
  taken.newIdentitiesRefused = m_newIdentitiesRefused.load( c_relaxed );
  taken.sendsWithheldFromAnotherKey = m_sendsWithheldFromAnotherKey.load( c_relaxed );
  taken.legacyDialsWithheld = m_legacyDialsWithheld.load( c_relaxed );
  taken.legacyBeepsRepeated = m_legacyBeepsRepeated.load( c_relaxed );
  taken.legacyBeepUnicastsSent = m_legacyBeepUnicastsSent.load( c_relaxed );
  taken.legacyInboundRefusedForPassword = m_legacyInboundRefusedForPassword.load( c_relaxed );
  taken.identityCardRequestsSent = m_identityCardRequestsSent.load( c_relaxed );
  taken.identityCardsSent = m_identityCardsSent.load( c_relaxed );
  taken.identityCardsReceived = m_identityCardsReceived.load( c_relaxed );
  taken.identityCardsUnasked = m_identityCardsUnasked.load( c_relaxed );
  taken.unmetCardRowsSwept = m_unmetCardRowsSwept.load( c_relaxed );
  taken.cardRowsRefused = m_cardRowsRefused.load( c_relaxed );
  taken.gossipHintsEvicted = m_gossipHintsEvicted.load( c_relaxed );
  taken.peerListAnswersCut = m_peerListAnswersCut.load( c_relaxed );
  taken.sendQueueOverflows = m_sendQueueOverflows.load( c_relaxed );
  taken.gossipHintKeyDisagreements = m_gossipHintKeyDisagreements.load( c_relaxed );
  taken.relayedPeerListMessagesDropped = m_relayedPeerListMessagesDropped.load( c_relaxed );
  taken.identityRequestsThroughRelay = m_identityRequestsThroughRelay.load( c_relaxed );
  taken.groupSnapshotsSigned = m_groupSnapshotsSigned.load( c_relaxed );
  taken.groupSnapshotsRefused = m_groupSnapshotsRefused.load( c_relaxed );
  taken.groupDigestsSent = m_groupDigestsSent.load( c_relaxed );
  taken.groupRequestsSent = m_groupRequestsSent.load( c_relaxed );
  taken.groupSnapshotsAnswered = m_groupSnapshotsAnswered.load( c_relaxed );
  taken.groupInvitationsAccepted = m_groupInvitationsAccepted.load( c_relaxed );
  taken.groupInvitationsDeclined = m_groupInvitationsDeclined.load( c_relaxed );
  taken.groupAcceptancesRefused = m_groupAcceptancesRefused.load( c_relaxed );
  taken.groupAdoptionsRefused = m_groupAdoptionsRefused.load( c_relaxed );
  taken.groupInvitationsDropped = m_groupInvitationsDropped.load( c_relaxed );
  taken.announcesSent = m_announcesSent.load( c_relaxed );
  taken.byesSent = m_byesSent.load( c_relaxed );
  taken.bootstrapAnswersSent = m_bootstrapAnswersSent.load( c_relaxed );
  taken.unicastWritesLost = m_unicastWritesLost.load( c_relaxed );
  taken.announcesHeard = m_announcesHeard.load( c_relaxed );
  taken.announcesStale = m_announcesStale.load( c_relaxed );
  taken.announcesRejected = m_announcesRejected.load( c_relaxed );
  taken.unicastAnnouncesSentToSavedAddresses = m_unicastAnnouncesSent[ static_cast<size_t>( SmartUnicastAnnounce::Kind::SavedAddresses ) ].load( c_relaxed );
  taken.unicastAnnouncesSentToSubnetLines = m_unicastAnnouncesSent[ static_cast<size_t>( SmartUnicastAnnounce::Kind::SubnetLine ) ].load( c_relaxed );
  taken.unicastAnnouncesSentToOwnSubnet = m_unicastAnnouncesSent[ static_cast<size_t>( SmartUnicastAnnounce::Kind::OwnSubnet ) ].load( c_relaxed );
  taken.unicastAnnouncesAnswered = m_unicastAnnouncesAnswered.load( c_relaxed );
  taken.unreachedAnswersSent = m_unreachedAnswersSent.load( c_relaxed );
  taken.announcesWithheldNotPrivate = m_announcesWithheldNotPrivate.load( c_relaxed );
  taken.knownAddressDialsSkipped = m_knownAddressDialsSkipped.load( c_relaxed );
  taken.notListedDatagramsDropped = m_notListedDatagramsDropped.load( c_relaxed );
  taken.notListedLinksRefused = m_notListedLinksRefused.load( c_relaxed );
  taken.hellosRefused = m_hellosRefused.load( c_relaxed );
  taken.discoveryDialsOffLinkDropped = m_discoveryDialsOffLinkDropped.load( c_relaxed );
  taken.newcomerDialsRefused = m_newcomerDialsRefused.load( c_relaxed );
  taken.helloRefusalWarnings = m_helloRefusalWarnings.load( c_relaxed );
  taken.helloRefusalsHeld = m_helloRefusalsHeld.load( c_relaxed );
  taken.byesHeard = m_byesHeard.load( c_relaxed );
  taken.discoveryDatagramsDropped = m_discoveryDatagramsDropped.load( c_relaxed );
  taken.discoveryDatagramsOtherPassword = m_discoveryDatagramsOtherPassword.load( c_relaxed );
  taken.announcesOutOfSight = m_announcesOutOfSight.load( c_relaxed );
  taken.dialsWithheldOutOfSight = m_dialsWithheldOutOfSight.load( c_relaxed );
  taken.peersClosedOutOfSight = m_peersClosedOutOfSight.load( c_relaxed );
  taken.peersClosedSightNotDeclared = m_peersClosedSightNotDeclared.load( c_relaxed );
  taken.circlesHoldOverflows = m_circlesHoldOverflows.load( c_relaxed );
  taken.linksClosedByPeerOutOfSight = m_linksClosedByPeerOutOfSight.load( c_relaxed );
  taken.groupCopiesWithdrawnOutOfSight = m_groupCopiesWithdrawnOutOfSight.load( c_relaxed );
  taken.relayEnvelopesRefusedOutOfSight = m_relayEnvelopesRefusedOutOfSight.load( c_relaxed );
  taken.legacyPeersRefusedOutOfSight = m_legacyPeersRefusedOutOfSight.load( c_relaxed );
  taken.legacyHandshakesEndedOutOfSight = m_legacyHandshakesEndedOutOfSight.load( c_relaxed );
  taken.leasesExpired = m_leasesExpired.load( c_relaxed );
  taken.probesOnSilence = m_probesOnSilence.load( c_relaxed );
  taken.connectRequestsSkipped = m_connectRequestsSkipped.load( c_relaxed );
  taken.announcedVersionRequests = m_announcedVersionRequests.load( c_relaxed );
  taken.gossipEventsWithheld = m_gossipEventsWithheld.load( c_relaxed );
  taken.peerListRequestsForUnreached = m_peerListRequestsForUnreached.load( c_relaxed );
  taken.announcePeriodMsecs = m_announcePeriodMsecs.load( c_relaxed );
  taken.announceHeardPeers = m_announceHeardPeers.load( c_relaxed );
  for( std::size_t i = 0; i < m_peerChecksIgnored.size(); ++i )
    taken.peerChecksIgnored.insert( PeerCheckProtocol::ignoreReasonName( static_cast<PeerCheckProtocol::IgnoreReason>( i ) ), m_peerChecksIgnored[ i ].load( c_relaxed ) );
  taken.dialQueuePeakDepth = m_dialQueuePeakDepth.load( c_relaxed );
  taken.dialerInFlight = m_dialerInFlight.load( c_relaxed );
  taken.dialQueueDepth = m_dialQueueDepth.load( c_relaxed );
  taken.prefixesGood = m_prefixesGood.load( c_relaxed );
  taken.keepaliveNativeConnections = m_keepaliveNativeConnections.load( c_relaxed );
  taken.keepaliveIntervalMsecs = m_keepaliveIntervalMsecs.load( c_relaxed );
  taken.keepaliveCalleeIdleMsecs = m_keepaliveCalleeIdleMsecs.load( c_relaxed );
  taken.keepaliveIdleDeadMsecs = m_keepaliveIdleDeadMsecs.load( c_relaxed );
  taken.keepaliveAdoptedIntervalLinks = m_keepaliveAdoptedIntervalLinks.load( c_relaxed );
  taken.keepaliveLargestAdoptedIntervalMsecs = m_keepaliveLargestAdoptedIntervalMsecs.load( c_relaxed );
  taken.keepaliveHeardPaceLinks = m_keepaliveHeardPaceLinks.load( c_relaxed );
  taken.prefixesFiltered = m_prefixesFiltered.load( c_relaxed );

  taken.connectionsEstablished = m_connectionsEstablished.load( c_relaxed );
  taken.dialsInProgress = m_dialsInProgress.load( c_relaxed );

  taken.worstCoreTickLatenessMsecs = m_worstCoreTickLatenessMsecs.load( c_relaxed );
  taken.worstNetworkTickLatenessMsecs = m_worstNetworkTickLatenessMsecs.load( c_relaxed );
  taken.worstCoreTickAtMsecsSinceEpoch = m_worstCoreTickAtMsecsSinceEpoch.load( c_relaxed );
  taken.worstNetworkTickAtMsecsSinceEpoch = m_worstNetworkTickAtMsecsSinceEpoch.load( c_relaxed );

  taken.guiStalls = m_guiStalls.load( c_relaxed );
  taken.worstGuiStallMsecs = m_worstGuiStallMsecs.load( c_relaxed );
  taken.worstGuiStallAtMsecsSinceEpoch = m_worstGuiStallAtMsecsSinceEpoch.load( c_relaxed );
  taken.guiStallOngoingMsecs = m_guiStallOngoingMsecs.load( c_relaxed );

  taken.uptimeMsecs = m_since.isValid() ? m_since.elapsed() : 0;
  return taken;
}

void NetworkStats::reset()
{
  for( std::size_t slot = 0; slot < c_messageTypeCount; ++slot )
  {
    m_messagesIn[ slot ].store( 0, c_relaxed );
    m_bytesIn[ slot ].store( 0, c_relaxed );
    m_messagesOut[ slot ].store( 0, c_relaxed );
    m_bytesOut[ slot ].store( 0, c_relaxed );
  }

  // The queued gauges stay: they say what waits now, not what happened.
  for( std::size_t slot = 0; slot < c_sendClassCount; ++slot )
  {
    m_sendQueuePeakLinkBytes[ slot ].store( 0, c_relaxed );
    m_sendQueueFramesWritten[ slot ].store( 0, c_relaxed );
    m_sendQueueBytesWritten[ slot ].store( 0, c_relaxed );
  }
  m_sendQueueFramesDropped.store( 0, c_relaxed );

  m_undecodableFramesIn.store( 0, c_relaxed );
  m_undecodableBytesIn.store( 0, c_relaxed );
  m_framesBelowOldestVersionIn.store( 0, c_relaxed );

  m_handshakesCompleted.store( 0, c_relaxed );
  m_dialsAttempted.store( 0, c_relaxed );
  m_dialsFailed.store( 0, c_relaxed );
  m_inboundAccepted.store( 0, c_relaxed );

  for( std::atomic<quint64>& counter : m_dialsByReason )
    counter.store( 0, c_relaxed );
  for( std::atomic<quint64>& counter : m_dialsByOutcome )
    counter.store( 0, c_relaxed );
  m_dialsDeferred.store( 0, c_relaxed );
  m_dialRequestsDroppedAlreadyConnected.store( 0, c_relaxed );
  m_dialRetriesScheduled.store( 0, c_relaxed );
  m_dialRetriesDroppedAtRecheck.store( 0, c_relaxed );
  m_dialRetriesDialed.store( 0, c_relaxed );
  m_dialRechecksPostponed.store( 0, c_relaxed );
  m_defaultChatSendsRefused.store( 0, c_relaxed );
  m_defaultChatCopiesFailed.store( 0, c_relaxed );
  m_defaultChatPaceDropped.store( 0, c_relaxed );
  m_strangerChatAckedDropped.store( 0, c_relaxed );
  m_strangerChatBestEffortDropped.store( 0, c_relaxed );
  m_chatMessagesUuidTaken.store( 0, c_relaxed );
  m_witnessPingsSent.store( 0, c_relaxed );
  m_silenceVerdictsByEvidence.store( 0, c_relaxed );
  m_silenceVerdictsPeer.store( 0, c_relaxed );
  m_silenceVerdictsMe.store( 0, c_relaxed );
  m_connectionProblemsCleared.store( 0, c_relaxed );
  m_judgmentsForgivenByLateTick.store( 0, c_relaxed );
  m_peerChecksConfirmed.store( 0, c_relaxed );
  m_peerChecksSent.store( 0, c_relaxed );
  m_fileTransferStallsAsked.store( 0, c_relaxed );
  m_fileTransferStallsGivenUp.store( 0, c_relaxed );
  m_fileChunksFromAnotherPeer.store( 0, c_relaxed );
  m_fileChunksOutOfBounds.store( 0, c_relaxed );
  m_peerChecksReceived.store( 0, c_relaxed );
  m_peerChecksActedOn.store( 0, c_relaxed );
  m_linksProven.store( 0, c_relaxed );
  m_linksKeyMismatch.store( 0, c_relaxed );
  m_unknownTypesReceived.store( 0, c_relaxed );
  m_relayEnvelopesHeld.store( 0, c_relaxed );
  m_relayEnvelopesReleased.store( 0, c_relaxed );
  m_relayEnvelopesExpired.store( 0, c_relaxed );
  m_relayEnvelopesReplayedByCounter.store( 0, c_relaxed );
  m_relayEnvelopesSentPlainOwnCard.store( 0, c_relaxed );
  m_relayEnvelopesPlainRefused.store( 0, c_relaxed );
  m_pluginDataReceived.store( 0, c_relaxed );
  m_pluginDataDropped.store( 0, c_relaxed );
  m_pluginDataDuplicates.store( 0, c_relaxed );
  m_pluginDeliveriesFailed.store( 0, c_relaxed );
  m_pluginDataHeld.store( 0, c_relaxed );
  m_pluginInvitesSent.store( 0, c_relaxed );
  m_pluginInvitesReceived.store( 0, c_relaxed );
  m_pluginInvitesDropped.store( 0, c_relaxed );
  m_pluginInvitesSuppressed.store( 0, c_relaxed );
  m_pluginBridgeLaunches.store( 0, c_relaxed );
  m_pluginBridgeLaunchesFailed.store( 0, c_relaxed );
  m_pluginBridgeConnections.store( 0, c_relaxed );
  m_pluginBridgeAuthFailed.store( 0, c_relaxed );
  m_pluginBridgeCommandsRefused.store( 0, c_relaxed );
  m_pluginBridgeOversize.store( 0, c_relaxed );
  m_pluginBridgeBacklogDropped.store( 0, c_relaxed );
  m_miniAppPagesServed.store( 0, c_relaxed );
  m_miniAppRequestsRefused.store( 0, c_relaxed );
  m_miniAppUpgradesRefused.store( 0, c_relaxed );
  m_miniAppResumes.store( 0, c_relaxed );
  m_liveChannelSent.store( 0, c_relaxed );
  m_liveChannelFallbackSent.store( 0, c_relaxed );
  m_liveChannelNotSent.store( 0, c_relaxed );
  m_liveChannelReceived.store( 0, c_relaxed );
  m_liveChannelFallbackReceived.store( 0, c_relaxed );
  m_liveChannelOutOfOrder.store( 0, c_relaxed );
  m_liveChannelReplayed.store( 0, c_relaxed );
  m_liveChannelDroppedLate.store( 0, c_relaxed );
  m_liveChannelAuthFailed.store( 0, c_relaxed );
  m_liveChannelUnframed.store( 0, c_relaxed );
  m_signingKeysPinned.store( 0, c_relaxed );
  m_signingKeysRejected.store( 0, c_relaxed );
  m_identityCardsIntroduced.store( 0, c_relaxed );
  m_identityCardsDiscarded.store( 0, c_relaxed );
  m_identityCardsRejected.store( 0, c_relaxed );
  m_pinsKeptAgainstGossip.store( 0, c_relaxed );
  m_linksRefusedOverTotal.store( 0, c_relaxed );
  m_linksRefusedOverOtherKeyCeiling.store( 0, c_relaxed );
  m_newIdentitiesRefused.store( 0, c_relaxed );
  m_sendsWithheldFromAnotherKey.store( 0, c_relaxed );
  m_legacyDialsWithheld.store( 0, c_relaxed );
  m_legacyBeepsRepeated.store( 0, c_relaxed );
  m_legacyBeepUnicastsSent.store( 0, c_relaxed );
  m_legacyInboundRefusedForPassword.store( 0, c_relaxed );
  m_identityCardRequestsSent.store( 0, c_relaxed );
  m_identityCardsSent.store( 0, c_relaxed );
  m_identityCardsReceived.store( 0, c_relaxed );
  m_identityCardsUnasked.store( 0, c_relaxed );
  m_unmetCardRowsSwept.store( 0, c_relaxed );
  m_cardRowsRefused.store( 0, c_relaxed );
  m_gossipHintsEvicted.store( 0, c_relaxed );
  m_peerListAnswersCut.store( 0, c_relaxed );
  m_sendQueueOverflows.store( 0, c_relaxed );
  m_gossipHintKeyDisagreements.store( 0, c_relaxed );
  m_relayedPeerListMessagesDropped.store( 0, c_relaxed );
  m_identityRequestsThroughRelay.store( 0, c_relaxed );
  m_groupSnapshotsSigned.store( 0, c_relaxed );
  m_groupSnapshotsRefused.store( 0, c_relaxed );
  m_groupDigestsSent.store( 0, c_relaxed );
  m_groupRequestsSent.store( 0, c_relaxed );
  m_groupSnapshotsAnswered.store( 0, c_relaxed );
  m_groupInvitationsAccepted.store( 0, c_relaxed );
  m_groupInvitationsDeclined.store( 0, c_relaxed );
  m_groupAcceptancesRefused.store( 0, c_relaxed );
  m_groupAdoptionsRefused.store( 0, c_relaxed );
  m_groupInvitationsDropped.store( 0, c_relaxed );
  m_announcesSent.store( 0, c_relaxed );
  m_byesSent.store( 0, c_relaxed );
  m_bootstrapAnswersSent.store( 0, c_relaxed );
  m_unicastWritesLost.store( 0, c_relaxed );
  m_announcesHeard.store( 0, c_relaxed );
  m_announcesStale.store( 0, c_relaxed );
  m_announcesRejected.store( 0, c_relaxed );
  for( std::atomic<quint64>& sent : m_unicastAnnouncesSent )
    sent.store( 0, c_relaxed );
  m_unicastAnnouncesAnswered.store( 0, c_relaxed );
  m_unreachedAnswersSent.store( 0, c_relaxed );
  m_announcesWithheldNotPrivate.store( 0, c_relaxed );
  m_knownAddressDialsSkipped.store( 0, c_relaxed );
  m_notListedDatagramsDropped.store( 0, c_relaxed );
  m_notListedLinksRefused.store( 0, c_relaxed );
  m_hellosRefused.store( 0, c_relaxed );
  m_discoveryDialsOffLinkDropped.store( 0, c_relaxed );
  m_newcomerDialsRefused.store( 0, c_relaxed );
  m_helloRefusalWarnings.store( 0, c_relaxed );
  m_helloRefusalsHeld.store( 0, c_relaxed );
  m_byesHeard.store( 0, c_relaxed );
  m_discoveryDatagramsDropped.store( 0, c_relaxed );
  m_discoveryDatagramsOtherPassword.store( 0, c_relaxed );
  m_announcesOutOfSight.store( 0, c_relaxed );
  m_dialsWithheldOutOfSight.store( 0, c_relaxed );
  m_peersClosedOutOfSight.store( 0, c_relaxed );
  m_peersClosedSightNotDeclared.store( 0, c_relaxed );
  m_circlesHoldOverflows.store( 0, c_relaxed );
  m_linksClosedByPeerOutOfSight.store( 0, c_relaxed );
  m_groupCopiesWithdrawnOutOfSight.store( 0, c_relaxed );
  m_relayEnvelopesRefusedOutOfSight.store( 0, c_relaxed );
  m_legacyPeersRefusedOutOfSight.store( 0, c_relaxed );
  m_legacyHandshakesEndedOutOfSight.store( 0, c_relaxed );
  m_leasesExpired.store( 0, c_relaxed );
  m_probesOnSilence.store( 0, c_relaxed );
  m_connectRequestsSkipped.store( 0, c_relaxed );
  m_announcedVersionRequests.store( 0, c_relaxed );
  m_gossipEventsWithheld.store( 0, c_relaxed );
  m_peerListRequestsForUnreached.store( 0, c_relaxed );
  for( std::atomic<quint64>& ignored : m_peerChecksIgnored )
    ignored.store( 0, c_relaxed );
  m_dialQueuePeakDepth.store( 0, c_relaxed );

  // **The two gauges survive a reset**: they describe what is open right
  // now, not what happened since a chosen moment. Zeroing them would claim
  // no connection exists while 200 are live, and nothing would ever put
  // the count back -- their increments already happened.
  m_worstCoreTickLatenessMsecs.store( 0, c_relaxed );
  m_worstNetworkTickLatenessMsecs.store( 0, c_relaxed );
  m_worstCoreTickAtMsecsSinceEpoch.store( 0, c_relaxed );
  m_worstNetworkTickAtMsecsSinceEpoch.store( 0, c_relaxed );
  // The stall under way is a gauge too, and survives like the two above.
  m_guiStalls.store( 0, c_relaxed );
  m_worstGuiStallMsecs.store( 0, c_relaxed );
  m_worstGuiStallAtMsecsSinceEpoch.store( 0, c_relaxed );

  m_since.start();
}
