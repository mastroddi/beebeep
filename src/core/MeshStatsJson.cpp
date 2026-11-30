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


#include "MeshStatsJson.h"
#include "MeshStats.h"

QJsonObject MeshStatsJson::of( const MeshStats& stats )
{
  const CompactMeshRouter::Stats router = stats.router();
  const MeshStats::Links links = stats.links();
  return QJsonObject{
    { "framesOut", static_cast<qint64>( stats.framesOut() ) },
    { "bytesOut", static_cast<qint64>( stats.bytesOut() ) },
    { "writesOut", static_cast<qint64>( stats.writesOut() ) },
    { "framesRefused", static_cast<qint64>( stats.framesRefused() ) },
    { "framesIn", static_cast<qint64>( stats.framesIn() ) },
    { "bytesIn", static_cast<qint64>( stats.bytesIn() ) },
    { "writesIn", static_cast<qint64>( stats.writesIn() ) },
    { "subscriptions", static_cast<qint64>( stats.subscriptions() ) },
    { "malformed", static_cast<qint64>( router.malformed ) },
    { "droppedAsSeen", static_cast<qint64>( router.droppedAsSeen ) },
    { "deliveredLocally", static_cast<qint64>( router.deliveredLocally ) },
    { "notRelayedAtHopZero", static_cast<qint64>( router.notRelayedAtHopZero ) },
    { "notRelayedWhileOff", static_cast<qint64>( router.notRelayedWhileOff ) },
    { "notRelayedOverShare", static_cast<qint64>( router.notRelayedOverShare ) },
    { "droppedOverRate", static_cast<qint64>( router.droppedOverRate ) },
    { "droppedOverRatePublic", static_cast<qint64>( router.droppedOverRatePublic ) },
    { "droppedOverRateHistory", static_cast<qint64>( router.droppedOverRateHistory ) },
    { "droppedOverRateSealed", static_cast<qint64>( router.droppedOverRateSealed ) },
    { "droppedStale", static_cast<qint64>( router.droppedStale ) },
    { "droppedOverSenderRate", static_cast<qint64>( router.droppedOverSenderRate ) },
    { "droppedForged", static_cast<qint64>( router.droppedForged ) },
    { "venueBucketsEvicted", static_cast<qint64>( router.venueBucketsEvicted ) },
    { "notRelayedVenuesOff", static_cast<qint64>( router.notRelayedVenuesOff ) },
    { "notRelayedOverPublicShare", static_cast<qint64>( router.notRelayedOverPublicShare ) },
    { "linkLocal", static_cast<qint64>( router.linkLocal ) },
    { "relayed", static_cast<qint64>( router.relayed ) },
    { "relaysCancelled", static_cast<qint64>( router.relaysCancelled ) },
    { "stored", static_cast<qint64>( router.stored ) },
    { "pushedToNewLinks", static_cast<qint64>( router.pushedToNewLinks ) },
    { "notStoredEphemeral", static_cast<qint64>( router.notStoredEphemeral ) },
    { "urgentFirst", static_cast<qint64>( router.urgentFirst ) },
    // The square's history: the public BEEPs kept, the Haves said and read, what was served and to whom.
    { "square", QJsonObject{ { "kept", static_cast<qint64>( router.squareKept ) }, { "haveSent", static_cast<qint64>( router.squareHaveSent ) }, { "haveReceived", static_cast<qint64>( router.squareHaveReceived ) }, { "haveIgnored", static_cast<qint64>( router.squareHaveIgnored ) }, { "haveWhileOff", static_cast<qint64>( router.squareHaveWhileOff ) }, { "served", static_cast<qint64>( router.squareServed ) }, { "skipped", static_cast<qint64>( router.squareServedSkipped ) }, { "servedToUs", static_cast<qint64>( router.squareServedToUs ) }, { "notAnswered", static_cast<qint64>( router.squareHaveNotAnswered ) }, { "overCap", static_cast<qint64>( router.squareServedOverCap ) }, { "dropped", static_cast<qint64>( router.droppedSquareFrames ) } } },
    { "links", QJsonObject{ { "mesh", links.mesh }, { "meshOnly", links.meshOnly }, { "message", links.message }, { "read", links.read } } },
    { "texts", QJsonObject{ { "sent", static_cast<qint64>( stats.textsSent() ) }, { "givenUp", static_cast<qint64>( stats.textsGivenUp() ) },
                            { "delivered", static_cast<qint64>( stats.textsDelivered() ) }, { "received", static_cast<qint64>( stats.textsReceived() ) } } },
    { "beeps", QJsonObject{ { "sent", static_cast<qint64>( stats.beepsSent() ) }, { "heldBack", static_cast<qint64>( stats.beepsHeldBack() ) },
                            { "received", static_cast<qint64>( stats.beepsReceived() ) } } },
    { "claims", QJsonObject{ { "presencesSent", static_cast<qint64>( stats.linkPresencesSent() ) }, { "presencesReceived", static_cast<qint64>( stats.linkPresencesReceived() ) },
                             { "started", static_cast<qint64>( stats.claimsStarted() ) }, { "failed", static_cast<qint64>( stats.claimsFailed() ) },
                             { "heldBack", static_cast<qint64>( stats.claimsHeldBack() ) } } },
    { "scanRestarts", static_cast<qint64>( stats.scanRestarts() ) },
    { "messageChunks", QJsonObject{ { "out", static_cast<qint64>( stats.messageChunksOut() ) }, { "in", static_cast<qint64>( stats.messageChunksIn() ) },
                                    { "writesLost", static_cast<qint64>( stats.writesLost() ) } } }
  };
}
