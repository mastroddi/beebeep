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


#ifndef MM_SMARTOUTBOX_H
#define MM_SMARTOUTBOX_H

#include "CoreTypes.h"
#include "Message.h"
#include "OutboxConfig.h"
#include "OutboxMessageManager.h"

#include <QUuid>

#include <functional>

/**
 * @class SmartOutbox
 * @brief Decides what happens to an outgoing message -- now or on the tick -- and in which order the tick serves its recipients.
 *
 * **A class that chooses, rather than the same choice written out at
 * every call site**. Picked at each call site, the choice between
 * sending at once and queueing would be spread over twenty places and
 * written down only as a paragraph of documentation: it could not be
 * read in one place, tested in one place, or changed in one place. A
 * call site states *what kind of message this is* and nothing else.
 *
 * **The rule**: a message for **one** recipient that is reachable right
 * now leaves at once; a fan-out and a backlog ride the tick, under the
 * cap, in the order their recipients started waiting.
 *
 * **Reachable through a relay counts as reachable, under a budget**: a
 * fresh message to a peer we reach only through a hop leaves at once
 * too, and the dial that would upgrade the pair to a direct link is
 * still asked for. Riding the tick like a backlog, behind every fan-out
 * queued before it, a chat message would wait seconds in a large mesh
 * for a hop that carries it in milliseconds. At most
 * `maxRelayedFreshSendsPerTick` messages per tick, counting every
 * message of each queue that leaves: a message to a group is one fresh
 * post per member, and a hundred members behind one hop would reach
 * that hop as one burst, past its per-origin rate limit
 * (RelayRateLimiter: 40 at once, 20 a tick). A recipient past the
 * budget is put first in line for the next tick, not behind the
 * fan-outs. **Deliberately one budget for every hop, not one per hop**:
 * this class does not know the hops, and a single budget below any one
 * hop's refill is the conservative bound -- a per-hop budget waits for
 * a split LAN that measures the need.
 *
 * **Why the cap counts recipients served and not recipients tried**: the
 * order is first-come-first-served, and a recipient that cannot be
 * drained -- offline, no relay hop -- keeps its place. Counting attempts
 * would let a handful of offline peers at the head of the queue block
 * everyone behind them, tick after tick, for as long as they stay away.
 *
 * **Why a fan-out never leaves at once**, even to a reachable recipient:
 * it is the same message to everybody, nobody is waiting on any single
 * copy, and N synchronous writes inside one call is exactly the burst
 * the cap exists to spread out.
 *
 * **What it costs to get this wrong**, for whoever changes it next: with
 * everything on the tick, a private message waits for the next tick and
 * the last recipient of a message to a hundred people waits twenty ticks.
 * With everything for one recipient on the tick but the queue ordered
 * first-come-first-served, the newest peer of a large mesh is last in
 * line at every sender at once, and a relay learns of it many seconds
 * late.
 *
 * **A state is queued once, the newest**: `UserPreferences` say what a
 * peer is now, not something that happened, so a newer copy takes the
 * place of the one still queued for that recipient, and one sent outside
 * the outbox (sentOutside()) takes it away -- and so does a
 * `PreferencesExchange`, which states the current ones by their digest.
 * Queued behind a newer one
 * sent on a link, a stale copy would be the last word the receiver
 * heard: preferences queued for a peer that our change of circles put
 * out of sight reached it after its link came back, and it closed us
 * again on circles we no longer had. **In the old copy's place, not at
 * the back**: whatever was queued after it was queued after preferences,
 * and a receiver reading the version they carry before the requests
 * behind them still does.
 *
 * **A chat message is queued once per recipient, the newest copy, in the
 * first one's place** (keyed by its message uuid): an ack retry posts it
 * again while the first copy may still wait -- a peer away, through a
 * relay with no key to seal to -- and every copy left at the return, each
 * one more line on a BeeBEEP 5.x, whose bridge gives each a fresh id.
 * Here and in requeueFront(), so no path can queue a second one.
 *
 * **Deliberately owns an OutboxMessageManager rather than being one**:
 * that class is a tested container of per-recipient queues, this is the
 * policy on top of it. No Core, no sockets, no signals -- the whole rule
 * table is testable without either.
 */
class SmartOutbox
{
public:
  /**
   * @enum Kind
   * @brief What a call site knows about its own message; never how the message travels.
   *
   * **No explicit values and no sentinel**: local to this process, never
   * serialized, never compared across a version boundary -- the
   * architecture rule that asks for those is about what goes on the wire.
   */
  enum class Kind
  {
    Fresh,   /**< For one recipient, with somebody waiting: a chat message, a receipt, a reaction, a typing indicator, a digest, a list request, the answer to a peer's own request. */
    FanOut,  /**< The same message to everybody: join and withdrawal events, profile/avatar/preferences pushes, the relay-turned-on lists. */
    Backlog  /**< Catch-up for one recipient: ack retries, re-queued messages, read acks, and anything waiting for a peer that is not reachable. */
  };

  /**
   * @enum Reach
   * @brief How the caller could reach the recipient right now -- a fact, never a decision.
   *
   * **No explicit values and no sentinel**: local to this process, like Kind.
   */
  enum class Reach
  {
    Direct,       /**< An open link to the recipient itself. */
    ThroughRelay, /**< No link to it, but a relay hop the drain would use right now. */
    None          /**< Neither: whatever is queued waits until it is reachable. */
  };

  /**
   * @enum Verdict
   * @brief What the caller must now do -- the only thing this class asks of Core.
   */
  enum class Verdict
  {
    Queued,        /**< Nothing to do: the tick will serve this recipient in its turn. */
    QueuedAndDial, /**< Queued for a recipient not reachable now, and it is new demand: ask for a dial toward it */
    SendNow,       /**< Drain this recipient's whole queue immediately, in order. */
    SendNowAndDial /**< Drain it immediately through its relay hop, in order, and ask for the dial that would make the recipient direct. */
  };

  explicit SmartOutbox( const OutboxConfig& config = OutboxConfig() );

  void setConfig( const OutboxConfig& config );
  [[nodiscard]] const OutboxConfig& config() const noexcept;

  /**
   * @brief Queues message for recipient_id and says whether it should leave now.
   * @param recipient_id Who it is for.
   * @param message The message, appended after anything already queued for that recipient -- or, a state, in the place of the copy of it still queued (see the class comment).
   * @param kind What the call site knows about it -- see Kind.
   * @param reach How a write to that peer would reach it right now -- see Reach.
   * @param send_class_hint The sender's in-process class wish, kept with the message while it waits (OutboxEntry); never a reason to send sooner or later.
   * @return SendNow only for a Fresh message to a Direct recipient;
   *   SendNowAndDial for a Fresh one reached ThroughRelay while this tick's
   *   budget covers the recipient's whole queue -- over it, the recipient
   *   goes to the front of the tick's order; QueuedAndDial for any other
   *   Fresh or FanOut message to a recipient that is not Direct -- **never for Backlog**: an ack retry, a read ack or a re-queued message is
   *   catch-up, not demand, and counting it re-armed an on-demand dial to a
   *   peer gone for a day every 30 s.
   */
  [[nodiscard]] Verdict post( VNumber recipient_id, const Message& message, Kind kind, Reach reach, std::optional<SmartSendClass::Class> send_class_hint = std::nullopt );

  /**
   * @brief Serves this tick's recipients, in order and under the cap, through the caller's own delivery function.
   *
   * **The loop lives here, not in Core**, because the order, the cap and
   * what counts against it are one decision -- see the class comment.
   * @param deliver_to Returns true when it actually delivered that recipient's queue; false leaves the recipient where it is, costing nothing against the cap.
   * @return How many recipients were really served.
   */
  int drainForTick( const std::function<bool( VNumber )>& deliver_to );

  /**
   * @brief A new tick begins: the relayed-fresh budget of post() is whole again.
   *
   * **Its own call, first thing in the tick, and not part of
   * drainForTick()**: whatever the tick posts before its drain belongs to
   * the new window, so no hop ever sees two budgets inside one of its own
   * refills.
   */
  void startTick() noexcept;

  /** @brief The recipients with something queued, longest-waiting first -- the order drainForTick() follows. */
  [[nodiscard]] QList<VNumber> recipientsToServe() const;

  /**
   * @brief recipient_id became reachable directly: says whether its queue leaves now or rides the tick.
   *
   * **Now only when the link is the dial we asked for its queue** : the
   * dial was our initiative, somebody is waiting on those messages, and
   * one recipient's queue is no burst. A peer coming back by itself -- an
   * inbound connection, or one of our dials for another reason, as after a
   * switch reboot -- still waits for the tick: a hundred peers at once is
   * the burst the cap exists for. **Deliberately a fact of the connection,
   * not a mark kept here**: a mark "a dial was asked" outlived dials that
   * were dropped or failed, and any later outbound connection spent it.
   * @param recipient_id Who became reachable.
   * @param by_a_dial_for_its_queue True when the connection is our own DialReason::QueuedMessages dial (Connection::dialedForQueuedMessages()).
   * @return SendNow when it is and something is still queued.
   */
  [[nodiscard]] Verdict recipientReached( VNumber recipient_id, bool by_a_dial_for_its_queue ) const;

  /**
   * @brief message went to recipient_id outside the outbox: a queued copy it supersedes is no longer owed.
   *
   * **Every send outside it calls this, not only the ones that carry a
   * state**: the rule of which messages are a state stays here, in one
   * place, and costs one comparison of the type for the others.
   */
  void sentOutside( VNumber recipient_id, const Message& message );

  /** @brief Removes and returns everything queued for one recipient, oldest first, each message with its hint. */
  [[nodiscard]] QList<OutboxEntry> takeEntriesFor( VNumber recipient_id );

  /**
   * @brief Puts entries back at the front of a recipient's queue, and that recipient back at the front of the order.
   *
   * A chat message comes back once: a copy of it posted while it was out is removed, and the list's own repeats are
   * dropped -- the outbox never holds two copies of one message for one recipient.
   */
  void requeueFront( VNumber recipient_id, const QList<OutboxEntry>& entries );

  /** @brief Removes the messages queued for one recipient that predicate accepts (a copy that is no longer owed); returns how many. */
  int removeIf( VNumber recipient_id, const std::function<bool( const Message& )>& predicate );

  /** @brief How many messages are queued for one recipient. */
  [[nodiscard]] int countFor( VNumber recipient_id ) const;

  /** @brief True when no recipient has anything queued. */
  [[nodiscard]] bool isEmpty() const noexcept;

private:
  /** @brief True for a message that says what the sender is now, which a newer copy supersedes: only UserPreferences. */
  [[nodiscard]] static bool isState( const Message& message ) noexcept;

  /** @brief A ChatMessage's own uuid, the key of its one queued copy per recipient; null for any other message. */
  [[nodiscard]] static QUuid chatMessageUuidOf( const Message& message );

  OutboxConfig m_config;

  /** Messages sent at once through a relay since startTick() -- every message of each queue drained -- against OutboxConfig::maxRelayedFreshSendsPerTick. */
  int m_relayedFreshSendsThisTick{ 0 };

  /** The per-recipient queues and their arrival order; this class is the policy on top -- see the class comment. */
  OutboxMessageManager m_queues;
};

inline void SmartOutbox::setConfig( const OutboxConfig& config ) { m_config = config; }
inline const OutboxConfig& SmartOutbox::config() const noexcept { return m_config; }
inline QList<VNumber> SmartOutbox::recipientsToServe() const { return m_queues.usersWithPendingMessages(); }
inline QList<OutboxEntry> SmartOutbox::takeEntriesFor( VNumber recipient_id ) { return m_queues.takeEntriesFor( recipient_id ); }
inline int SmartOutbox::removeIf( VNumber recipient_id, const std::function<bool( const Message& )>& predicate ) { return m_queues.removeIf( recipient_id, predicate ); }
inline int SmartOutbox::countFor( VNumber recipient_id ) const { return m_queues.countFor( recipient_id ); }
inline bool SmartOutbox::isEmpty() const noexcept { return m_queues.isEmpty(); }

#endif // MM_SMARTOUTBOX_H
