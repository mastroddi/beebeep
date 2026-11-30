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

#include "MeshStats.h"

#include <algorithm>

namespace
{

constexpr auto c_relaxed = std::memory_order_relaxed;

} // anonymous namespace

void MeshStats::countFrameSent( qint64 frame_bytes, qint64 writes ) noexcept
{
  m_framesOut.fetch_add( 1, c_relaxed );
  m_bytesOut.fetch_add( static_cast<quint64>( std::max<qint64>( frame_bytes, 0 ) ), c_relaxed );
  m_writesOut.fetch_add( static_cast<quint64>( std::max<qint64>( writes, 0 ) ), c_relaxed );
}

void MeshStats::countFrameRefused() noexcept
{
  m_framesRefused.fetch_add( 1, c_relaxed );
}

void MeshStats::countWriteReceived() noexcept
{
  m_writesIn.fetch_add( 1, c_relaxed );
}

void MeshStats::countFrameReceived( qint64 frame_bytes ) noexcept
{
  m_framesIn.fetch_add( 1, c_relaxed );
  m_bytesIn.fetch_add( static_cast<quint64>( std::max<qint64>( frame_bytes, 0 ) ), c_relaxed );
}

void MeshStats::countSubscription() noexcept
{
  m_subscriptions.fetch_add( 1, c_relaxed );
}

quint64 MeshStats::framesOut() const noexcept
{
  return m_framesOut.load( c_relaxed );
}

quint64 MeshStats::bytesOut() const noexcept
{
  return m_bytesOut.load( c_relaxed );
}

quint64 MeshStats::writesOut() const noexcept
{
  return m_writesOut.load( c_relaxed );
}

quint64 MeshStats::framesRefused() const noexcept
{
  return m_framesRefused.load( c_relaxed );
}

quint64 MeshStats::framesIn() const noexcept
{
  return m_framesIn.load( c_relaxed );
}

quint64 MeshStats::bytesIn() const noexcept
{
  return m_bytesIn.load( c_relaxed );
}

quint64 MeshStats::writesIn() const noexcept
{
  return m_writesIn.load( c_relaxed );
}

quint64 MeshStats::subscriptions() const noexcept
{
  return m_subscriptions.load( c_relaxed );
}

void MeshStats::countRouter( const CompactMeshRouter::Stats& before, const CompactMeshRouter::Stats& after ) noexcept
{
  m_malformed.fetch_add( after.malformed - before.malformed, c_relaxed );
  m_droppedAsSeen.fetch_add( after.droppedAsSeen - before.droppedAsSeen, c_relaxed );
  m_deliveredLocally.fetch_add( after.deliveredLocally - before.deliveredLocally, c_relaxed );
  m_notRelayedAtHopZero.fetch_add( after.notRelayedAtHopZero - before.notRelayedAtHopZero, c_relaxed );
  m_notRelayedWhileOff.fetch_add( after.notRelayedWhileOff - before.notRelayedWhileOff, c_relaxed );
  m_notRelayedOverShare.fetch_add( after.notRelayedOverShare - before.notRelayedOverShare, c_relaxed );
  m_droppedOverRate.fetch_add( after.droppedOverRate - before.droppedOverRate, c_relaxed );
  m_droppedOverRatePublic.fetch_add( after.droppedOverRatePublic - before.droppedOverRatePublic, c_relaxed );
  m_droppedOverRateHistory.fetch_add( after.droppedOverRateHistory - before.droppedOverRateHistory, c_relaxed );
  m_droppedOverRateSealed.fetch_add( after.droppedOverRateSealed - before.droppedOverRateSealed, c_relaxed );
  m_droppedStale.fetch_add( after.droppedStale - before.droppedStale, c_relaxed );
  m_droppedOverSenderRate.fetch_add( after.droppedOverSenderRate - before.droppedOverSenderRate, c_relaxed );
  m_droppedForged.fetch_add( after.droppedForged - before.droppedForged, c_relaxed );
  m_venueBucketsEvicted.fetch_add( after.venueBucketsEvicted - before.venueBucketsEvicted, c_relaxed );
  m_notRelayedVenuesOff.fetch_add( after.notRelayedVenuesOff - before.notRelayedVenuesOff, c_relaxed );
  m_notRelayedOverPublicShare.fetch_add( after.notRelayedOverPublicShare - before.notRelayedOverPublicShare, c_relaxed );
  m_linkLocal.fetch_add( after.linkLocal - before.linkLocal, c_relaxed );
  m_relayed.fetch_add( after.relayed - before.relayed, c_relaxed );
  m_relaysCancelled.fetch_add( after.relaysCancelled - before.relaysCancelled, c_relaxed );
  m_stored.fetch_add( after.stored - before.stored, c_relaxed );
  m_pushedToNewLinks.fetch_add( after.pushedToNewLinks - before.pushedToNewLinks, c_relaxed );
  m_notStoredEphemeral.fetch_add( after.notStoredEphemeral - before.notStoredEphemeral, c_relaxed );
  m_urgentFirst.fetch_add( after.urgentFirst - before.urgentFirst, c_relaxed );
  m_squareKept.fetch_add( after.squareKept - before.squareKept, c_relaxed );
  m_squareHaveSent.fetch_add( after.squareHaveSent - before.squareHaveSent, c_relaxed );
  m_squareHaveReceived.fetch_add( after.squareHaveReceived - before.squareHaveReceived, c_relaxed );
  m_squareHaveIgnored.fetch_add( after.squareHaveIgnored - before.squareHaveIgnored, c_relaxed );
  m_squareHaveWhileOff.fetch_add( after.squareHaveWhileOff - before.squareHaveWhileOff, c_relaxed );
  m_squareServed.fetch_add( after.squareServed - before.squareServed, c_relaxed );
  m_squareServedSkipped.fetch_add( after.squareServedSkipped - before.squareServedSkipped, c_relaxed );
  m_squareServedToUs.fetch_add( after.squareServedToUs - before.squareServedToUs, c_relaxed );
  m_squareHaveNotAnswered.fetch_add( after.squareHaveNotAnswered - before.squareHaveNotAnswered, c_relaxed );
  m_squareServedOverCap.fetch_add( after.squareServedOverCap - before.squareServedOverCap, c_relaxed );
  m_droppedSquareFrames.fetch_add( after.droppedSquareFrames - before.droppedSquareFrames, c_relaxed );
}

void MeshStats::setLinks( const Links& links ) noexcept
{
  m_meshLinks.store( links.mesh, c_relaxed );
  m_meshOnlyLinks.store( links.meshOnly, c_relaxed );
  m_messageLinks.store( links.message, c_relaxed );
  m_readLinks.store( links.read, c_relaxed );
}

CompactMeshRouter::Stats MeshStats::router() const noexcept
{
  CompactMeshRouter::Stats stats;
  stats.framesIn = m_framesIn.load( c_relaxed );
  stats.malformed = m_malformed.load( c_relaxed );
  stats.droppedAsSeen = m_droppedAsSeen.load( c_relaxed );
  stats.deliveredLocally = m_deliveredLocally.load( c_relaxed );
  stats.notRelayedAtHopZero = m_notRelayedAtHopZero.load( c_relaxed );
  stats.notRelayedWhileOff = m_notRelayedWhileOff.load( c_relaxed );
  stats.notRelayedOverShare = m_notRelayedOverShare.load( c_relaxed );
  stats.droppedOverRate = m_droppedOverRate.load( c_relaxed );
  stats.droppedOverRatePublic = m_droppedOverRatePublic.load( c_relaxed );
  stats.droppedOverRateHistory = m_droppedOverRateHistory.load( c_relaxed );
  stats.droppedOverRateSealed = m_droppedOverRateSealed.load( c_relaxed );
  stats.droppedStale = m_droppedStale.load( c_relaxed );
  stats.droppedOverSenderRate = m_droppedOverSenderRate.load( c_relaxed );
  stats.droppedForged = m_droppedForged.load( c_relaxed );
  stats.venueBucketsEvicted = m_venueBucketsEvicted.load( c_relaxed );
  stats.notRelayedVenuesOff = m_notRelayedVenuesOff.load( c_relaxed );
  stats.notRelayedOverPublicShare = m_notRelayedOverPublicShare.load( c_relaxed );
  stats.linkLocal = m_linkLocal.load( c_relaxed );
  stats.relayed = m_relayed.load( c_relaxed );
  stats.relaysCancelled = m_relaysCancelled.load( c_relaxed );
  stats.stored = m_stored.load( c_relaxed );
  stats.pushedToNewLinks = m_pushedToNewLinks.load( c_relaxed );
  stats.notStoredEphemeral = m_notStoredEphemeral.load( c_relaxed );
  stats.urgentFirst = m_urgentFirst.load( c_relaxed );
  stats.squareKept = m_squareKept.load( c_relaxed );
  stats.squareHaveSent = m_squareHaveSent.load( c_relaxed );
  stats.squareHaveReceived = m_squareHaveReceived.load( c_relaxed );
  stats.squareHaveIgnored = m_squareHaveIgnored.load( c_relaxed );
  stats.squareHaveWhileOff = m_squareHaveWhileOff.load( c_relaxed );
  stats.squareServed = m_squareServed.load( c_relaxed );
  stats.squareServedSkipped = m_squareServedSkipped.load( c_relaxed );
  stats.squareServedToUs = m_squareServedToUs.load( c_relaxed );
  stats.squareHaveNotAnswered = m_squareHaveNotAnswered.load( c_relaxed );
  stats.squareServedOverCap = m_squareServedOverCap.load( c_relaxed );
  stats.droppedSquareFrames = m_droppedSquareFrames.load( c_relaxed );
  return stats;
}

MeshStats::Links MeshStats::links() const noexcept
{
  Links links;
  links.mesh = m_meshLinks.load( c_relaxed );
  links.meshOnly = m_meshOnlyLinks.load( c_relaxed );
  links.message = m_messageLinks.load( c_relaxed );
  links.read = m_readLinks.load( c_relaxed );
  return links;
}

void MeshStats::countTextSent() noexcept
{
  m_textsSent.fetch_add( 1, c_relaxed );
}

void MeshStats::countTextGivenUp() noexcept
{
  m_textsGivenUp.fetch_add( 1, c_relaxed );
}

void MeshStats::countTextDelivered() noexcept
{
  m_textsDelivered.fetch_add( 1, c_relaxed );
}

void MeshStats::countTextReceived() noexcept
{
  m_textsReceived.fetch_add( 1, c_relaxed );
}

quint64 MeshStats::textsSent() const noexcept
{
  return m_textsSent.load( c_relaxed );
}

quint64 MeshStats::textsGivenUp() const noexcept
{
  return m_textsGivenUp.load( c_relaxed );
}

quint64 MeshStats::textsDelivered() const noexcept
{
  return m_textsDelivered.load( c_relaxed );
}

quint64 MeshStats::textsReceived() const noexcept
{
  return m_textsReceived.load( c_relaxed );
}

void MeshStats::countBeepSent() noexcept
{
  m_beepsSent.fetch_add( 1, c_relaxed );
}

void MeshStats::countBeepHeldBack() noexcept
{
  m_beepsHeldBack.fetch_add( 1, c_relaxed );
}

void MeshStats::countBeepReceived() noexcept
{
  m_beepsReceived.fetch_add( 1, c_relaxed );
}

quint64 MeshStats::beepsSent() const noexcept
{
  return m_beepsSent.load( c_relaxed );
}

quint64 MeshStats::beepsHeldBack() const noexcept
{
  return m_beepsHeldBack.load( c_relaxed );
}

quint64 MeshStats::beepsReceived() const noexcept
{
  return m_beepsReceived.load( c_relaxed );
}

void MeshStats::countLinkPresenceSent() noexcept
{
  m_linkPresencesSent.fetch_add( 1, c_relaxed );
}

void MeshStats::countLinkPresenceReceived() noexcept
{
  m_linkPresencesReceived.fetch_add( 1, c_relaxed );
}

void MeshStats::countClaimStarted() noexcept
{
  m_claimsStarted.fetch_add( 1, c_relaxed );
}

void MeshStats::countClaimFailed() noexcept
{
  m_claimsFailed.fetch_add( 1, c_relaxed );
}

void MeshStats::countClaimHeldBack() noexcept
{
  m_claimsHeldBack.fetch_add( 1, c_relaxed );
}

void MeshStats::countScanRestart() noexcept
{
  m_scanRestarts.fetch_add( 1, c_relaxed );
}

quint64 MeshStats::linkPresencesSent() const noexcept
{
  return m_linkPresencesSent.load( c_relaxed );
}

quint64 MeshStats::linkPresencesReceived() const noexcept
{
  return m_linkPresencesReceived.load( c_relaxed );
}

quint64 MeshStats::claimsStarted() const noexcept
{
  return m_claimsStarted.load( c_relaxed );
}

quint64 MeshStats::claimsFailed() const noexcept
{
  return m_claimsFailed.load( c_relaxed );
}

quint64 MeshStats::claimsHeldBack() const noexcept
{
  return m_claimsHeldBack.load( c_relaxed );
}

quint64 MeshStats::scanRestarts() const noexcept
{
  return m_scanRestarts.load( c_relaxed );
}

void MeshStats::countWriteLost() noexcept
{
  m_writesLost.fetch_add( 1, c_relaxed );
}

void MeshStats::countMessageChunks( quint64 written, quint64 received ) noexcept
{
  m_messageChunksOut.fetch_add( written, c_relaxed );
  m_messageChunksIn.fetch_add( received, c_relaxed );
}

quint64 MeshStats::writesLost() const noexcept
{
  return m_writesLost.load( c_relaxed );
}

quint64 MeshStats::messageChunksOut() const noexcept
{
  return m_messageChunksOut.load( c_relaxed );
}

quint64 MeshStats::messageChunksIn() const noexcept
{
  return m_messageChunksIn.load( c_relaxed );
}

void MeshStats::reset() noexcept
{
  for( std::atomic<quint64>* counter : { &m_framesOut, &m_bytesOut, &m_writesOut, &m_framesRefused, &m_framesIn, &m_bytesIn, &m_writesIn, &m_subscriptions,
                                          &m_malformed, &m_droppedAsSeen, &m_deliveredLocally, &m_notRelayedAtHopZero, &m_notRelayedWhileOff, &m_notRelayedOverShare, &m_droppedOverRate, &m_droppedOverRatePublic, &m_droppedOverRateHistory, &m_droppedOverRateSealed, &m_droppedStale, &m_droppedOverSenderRate, &m_droppedForged, &m_venueBucketsEvicted, &m_notRelayedVenuesOff, &m_notRelayedOverPublicShare, &m_linkLocal,
                                          &m_relayed, &m_relaysCancelled, &m_stored, &m_pushedToNewLinks, &m_notStoredEphemeral, &m_urgentFirst, &m_squareKept, &m_squareHaveSent, &m_squareHaveReceived, &m_squareHaveIgnored, &m_squareHaveWhileOff, &m_squareServed, &m_squareServedSkipped, &m_squareServedToUs, &m_squareHaveNotAnswered, &m_squareServedOverCap, &m_droppedSquareFrames, &m_textsSent, &m_textsGivenUp, &m_textsDelivered,
                                          &m_textsReceived, &m_beepsSent, &m_beepsHeldBack, &m_beepsReceived,
                                          &m_linkPresencesSent, &m_linkPresencesReceived, &m_claimsStarted, &m_claimsFailed, &m_claimsHeldBack, &m_scanRestarts,
                                          &m_writesLost, &m_messageChunksOut, &m_messageChunksIn } )
    counter->store( 0, c_relaxed );
}
