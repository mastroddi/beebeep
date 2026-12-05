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


#ifndef MM_PLUGINSESSIONRUNTIME_H
#define MM_PLUGINSESSIONRUNTIME_H

#include "DeliveryClass.h"
#include "Message.h"
#include "PluginDataPayload.h"
#include "PluginParticipantPath.h"
#include "PluginSession.h"
#include "PluginSessionStateWatch.h"
#include "SendPriority.h"
#include "UdpLiveChannel.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QUuid>

#include <memory>

class PluginHostSessionEndpoint;
class PluginSessionInterface;

/**
 * @brief What PluginHost keeps for one running session beside its record: the plugin's session object, its endpoint, and the delivery bookkeeping.
 *
 * The record (PluginSession) is what is persisted and shown; this is
 * the host's own, never leaving Core's thread. **Bounded by the
 * session**: at most one entry per unacked Durable or Bounded send per
 * recipient, and a Bounded expires at its deadline, so the pending list
 * is as long as what the plugin sent and nobody acked yet.
 */
struct PluginSessionRuntime
{
  /** How far below the highest delivered sequence a late arrival is still delivered rather than dropped as a duplicate: a relayed path reorders by a few, never by a thousand; what is remembered per sender is bounded by it. */
  static constexpr quint32 c_duplicateWindow = 1024;

  /** @brief One send awaiting its Ack: a Durable (until acked, however long), a Bounded (until acked or its deadline), or the session's Start (sequence 0, Durable, no outbox row: acked by an Ack with ackedSequence 0; its message is built anew at every post, so that the LiveChannel key it may carry lives in the channel alone). */
  struct PendingSend
  {
    quint32 sequence{ 0 };
    QUuid recipientId;
    DeliveryClass deliveryClass{ DeliveryClass::Durable };
    qint64 deadlineAtMsecs{ 0 }; /**< Bounded only: on the host's monotonic clock. */
    qint64 lastTryAtMsecs{ 0 };  /**< When it last left, on the host's monotonic clock; meaningful when everPosted. */
    bool everPosted{ false };    /**< False while the recipient was unknown at every try so far. */
    SendPriority priority{ SendPriority::Chat }; /**< The plugin's own, handed to every try; a datum reloaded after a restart goes as Chat. */
    Message message;
  };

  /** @brief One datum kept while the session holds its data (PluginHostInterface::setDataHeld()): not handed over, not acked. */
  struct HeldData
  {
    VNumber userId{ ID_INVALID };
    QUuid senderId;
    PluginDataPayload data;
    qint64 heldAtMsecs{ 0 }; /**< On the host's monotonic clock: a held Bounded datum past its deadline is dropped at the release. */
  };

  /** @brief The host's one offer to continue the session, to a guest back without it (PluginInvitation::continuesSession): kept until its answer or its expiry. */
  struct ResumeOffer
  {
    qint64 expiresAtMsecs{ 0 }; /**< On the host's monotonic clock: [Plugins] miniAppResumeSecs after the offer. */
    QUuid messageUuid;          /**< The invitation's chat message, withdrawn at the expiry when still undelivered. */
  };

  PluginSession* record{ nullptr };                    /**< The session's one record, owned by PluginHost::m_records and outliving this runtime. */
  bool isLiveMode{ false };                             /**< The mode's pace is LiveTurnBased or RealTime and it seats more than one: what the one-live-session-per-plugin rule counts. */
  qint64 startedAtEpochMsecs{ 0 };                      /**< The wall clock when this runtime started, and */
  qint64 startedAtMonotonicMsecs{ 0 };                  /**< the host's monotonic clock then: the record's endedAtMsecs is the first plus what the second measured, so a clock corrected meanwhile never changes a length. */
  /** The session's way to the host. **Declared before session, so gone after it**: a session's destructor may still call it (a thread left running, reported at the quit). */
  std::unique_ptr<PluginHostSessionEndpoint> endpoint;
  std::unique_ptr<PluginSessionInterface> session;
  std::unique_ptr<PluginSessionStateWatch> stateWatch;  /**< The mirror of session's state object; null when it has none. Declared after session: gone before it. */
  QHash<QUuid, quint32> highestDeliveredFrom;          /**< Per sender, the highest sequence handed to the plugin. */
  QHash<QUuid, QSet<quint32>> recentlyDeliveredFrom;   /**< Per sender, the sequences handed over inside c_duplicateWindow of the highest: a lower one not in here arrived late, not twice. */
  QHash<QUuid, PluginParticipantPath> lastPathTold;     /**< Per participant, what onParticipantPathChanged() last said. */
  QHash<QUuid, QSet<quint32>> acksOwed;                 /**< Per sender, the Durable sequences received (or received again) and not yet acked: PluginHost::flushAcks() sends them; gone with the runtime. */
  QList<PendingSend> pending;
  QHash<QUuid, ResumeOffer> resumeOffers;               /**< Per guest offered to continue, the host's side only; bounded by the participants. */
  bool dataHeld{ false };                               /**< The session asked the host to hold its incoming data (the bridge's endpoint until its app connected). */
  QList<HeldData> heldData;                             /**< What arrived while held, in arrival order, one per sender and sequence; bounded by [Plugins] bridgeBacklogMax. */

  /** @brief Closes a LiveChannel at once and deletes it on the next event-loop turn: a frame's callback may end the session from inside the channel's own socket slot. */
  struct LiveChannelCloser
  {
    void operator()( UdpLiveChannel* channel ) const
    {
      channel->close();
      channel->deleteLater();
    }
  };

  std::unique_ptr<UdpLiveChannel, LiveChannelCloser> liveChannel; /**< For a mode with needsLiveChannel, opened at the start; null otherwise, or when no port could be bound. */
  bool liveChannelReadyTold{ false };                             /**< onLiveChannelReady() was called: liveChannel() hands the channel out from then on. */
};

#endif // MM_PLUGINSESSIONRUNTIME_H
