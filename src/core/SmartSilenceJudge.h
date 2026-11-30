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


#ifndef MM_SMARTSILENCEJUDGE_H
#define MM_SMARTSILENCEJUDGE_H

#include "KeepaliveConfig.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include <functional>

/**
 * @class SmartSilenceJudge
 * @brief Decides whether a peer that stopped answering is the peer (or the path to it), or us, by asking witnesses.
 *
 * The probe on send (KeepaliveClock) says *a* peer is silent 2 s after
 * a message it owes an answer to, and 2 s after the Ping that followed;
 * it cannot say whose fault that is. A dead Wi-Fi of ours looks exactly
 * like a frozen peer from inside one link, and reporting every peer as
 * not responding because our own cable is out is the wrong answer to
 * everybody at once. **The evidence rule**: a TCP byte read from
 * *another* peer, over the *same local interface*, after the message to
 * X was written, proves our side of that interface works -- the verdict
 * is "X, or the path to X", with no Ping to anybody. Only with no such
 * evidence are witnesses asked.
 *
 * **Decides, never acts** (SmartDialer's shape): NetworkManager, which
 * owns every socket, states the facts -- a probe Ping went out on a
 * link, that link's silence was confirmed, and the read ages of every
 * link on the interface -- and carries out what comes back: which links
 * to ping as witnesses, and the verdict. **On the network thread**: the
 * reads and the Pongs are there, and a Pong never reaches Core.
 *
 * **Ages, never stamps of different clocks**: every socket's
 * KeepaliveClock has its own timer, so "read after the write" is "read
 * age smaller than write age", both taken by the caller at the same
 * instant; the judge's own clock (injected, monotonic) only measures its
 * own rounds.
 *
 * **One judgment per probed link**, in rounds:
 * 1. probeStarted() (the probe's Ping, 2 s after the write): evidence ->
 *    Peer at once; otherwise up to witnessCount witnesses on the same
 *    interface, **diverse** (one inside X's prefix and one outside when
 *    both exist, never two of one prefix while another is on offer) and
 *    **random** among the eligible (handshaked, not silent themselves,
 *    read within witnessRecentReadMsecs, **never another link to X
 *    itself** -- a frozen peer's second link is as silent as its first,
 *    and would make X look like "me"), so the same two peers are not
 *    everybody's witnesses. No eligible witness at all -> Peer at once,
 *    as with no witnesses: "me" needs somebody to have been asked.
 * 2. Once X's silence is confirmed (silenceConfirmed(), the socket's "not
 *    responding") **and** witnessTimeoutMsecs have passed since the
 *    witness Pings: anything read on the interface since -> Peer;
 *    otherwise a second round of up to witnessSecondRoundSize more, since
 *    "me" is the verdict that silences everybody and needs the most
 *    evidence; nobody left to ask -> Me.
 * 3. witnessTimeoutMsecs after the second round: anything read -> Peer,
 *    total silence -> Me.
 *
 * **A read is a read**: the evidence for a judgment is *any* byte read
 * on its interface after its first round started -- a witness's Pong
 * counts for every open judgment on that interface, not only for the
 * one that asked.
 *
 * **"Me" is a state of the interface**, not of a peer: entered by a Me
 * verdict (every other open judgment on that interface goes with it),
 * left at the first byte read from anyone on it (onTick()), when the
 * interface goes away (forgetInterface()) or when the network is
 * reset. It never blocks the operating system's own word:
 * NetworkMonitor saying the network is down still resets everything,
 * as with no witnesses.
 *
 * **A late tick forgives** (Lifeguard's point): our own stall -- a
 * laptop resumed from suspend, a busy event loop -- makes every peer
 * look silent at once, and the Pong may be sitting unread.
 * forgiveLateTick() drops every open judgment, and the caller restarts
 * every probe.
 *
 * **Sure enough to tell others** (speak only when sure): a Peer verdict
 * **backed by a read** -- evidence at the probe's start, or a byte read
 * on the interface during the judgment, never the "nobody to ask"
 * Peer -- on a judgment **started by our own probe on send**
 * (ProbeOrigin::OwnWrite) waits for X's report (reportGiven()); the
 * caller then sends X one more Ping, and hintConfirmMsecs of further
 * silence settles it as confirmed (TickOutcome::confirmed): the caller
 * may say "please check X". A read from X, "me" on the interface, a
 * late tick, the interface going away or the link closing drop it
 * without a word. **No cascade, by construction**: a probe run because
 * somebody else asked (ProbeOrigin::Request,
 * ConnectionSocket::probeNow()) never enters this phase, so a hint's
 * receiver never hints in turn.
 *
 * **Bounded**: at most one judgment and one confirmation per link, dropped
 * when the link closes or answers, when the verdict is given, and on a
 * late tick; the "me" set is keyed by interface (a handful).
 */
class SmartSilenceJudge
{
public:
  using MonotonicClock = std::function<qint64()>;
  using RandomBelow = std::function<quint32( quint32 )>;

  /**
   * @enum Verdict
   * @brief Where a judgment stands.
   */
  enum class Verdict
  {
    Pending, /**< Not decided yet: hold X's report. */
    Peer,    /**< X, or the path to X: report X as not responding, as with no witnesses. */
    Me       /**< Our own side of the interface: report nobody, raise "connection problems". */
  };

  /**
   * @enum ProbeOrigin
   * @brief Why the link's probe ran: only our own write may lead to telling anybody else.
   */
  enum class ProbeOrigin
  {
    OwnWrite, /**< The probe on send: a message of ours the peer owes an answer to. */
    Request   /**< A received "please check X" (ConnectionSocket::probeNow()): judged like any probe, never confirmed for a hint of ours. */
  };

  /**
   * @struct LinkFacts
   * @brief One link on an interface, as the caller sees it at the instant it asks.
   */
  struct LinkFacts
  {
    quint64 linkId{ 0 };
    quint64 peerId{ 0 };           /**< Who is at the other end: a link to the probed peer itself is never its witness. */
    QString prefix;                /**< PrefixReachabilityMemory::prefixOf() of the peer's address: what "diverse" is measured by. */
    qint64 msecsSinceLastRead{ 0 };
    bool isSilent{ false };        /**< Not responding itself (reported or held): never a witness. A link with a question merely in flight still is one. */
  };

  /**
   * @struct Step
   * @brief What probeStarted() / silenceConfirmed() decided.
   */
  struct Step
  {
    Verdict verdict{ Verdict::Pending };
    bool isByEvidence{ false };   /**< Peer from a read already there, with no Ping to anybody. */
    QList<quint64> pingLinks;     /**< Witnesses to ping now -- never gated by the Ping retry. */
  };

  /**
   * @struct Settled
   * @brief A judgment onTick() (or a Me verdict) closed.
   */
  struct Settled
  {
    quint64 linkId{ 0 };
    Verdict verdict{ Verdict::Peer };
  };

  /**
   * @struct TickOutcome
   * @brief Everything onTick() decided.
   */
  struct TickOutcome
  {
    QList<Settled> settled;
    QList<quint64> pingLinks;       /**< Second-round witnesses to ping now. */
    QStringList interfacesEntered;  /**< Interfaces that just went into "me". */
    QStringList interfacesCleared;  /**< Interfaces that just left "me": a byte was read on them. */
    QList<quint64> confirmed;       /**< Links whose second Ping met hintConfirmMsecs of silence -- sure enough to tell the group. */
  };

  /** @brief The links on one interface, as the caller sees them now. */
  using LinksOn = std::function<QList<LinkFacts>( const QString& interface_name )>;

  SmartSilenceJudge( const KeepaliveConfig& config, MonotonicClock monotonic_msecs, RandomBelow random_below );

  SmartSilenceJudge( const SmartSilenceJudge& ) = delete;
  SmartSilenceJudge& operator=( const SmartSilenceJudge& ) = delete;
  SmartSilenceJudge( SmartSilenceJudge&& ) = delete;
  SmartSilenceJudge& operator=( SmartSilenceJudge&& ) = delete;

  /** @brief The witness numbers in force (KeepaliveConfig's witness* fields); a judgment already open keeps going under the new ones. */
  void setConfig( const KeepaliveConfig& config );

  /**
   * @brief The probe on send just pinged link_id: opens its judgment.
   * @param link_id The link pinged.
   * @param peer_id The peer at its other end.
   * @param interface_name The local interface the link runs on; its witnesses share it.
   * @param prefix The link's network prefix on that interface.
   * @param msecs_since_write How long ago the message the peer owes an answer to was written; negative when unknown (a restarted probe), which is never evidence.
   * @param interface_links Every link on the same interface, link_id's own included.
   * @param origin Our own write, or somebody's request: only the first may ever be confirmed.
   * @return Peer by evidence, Peer with no witness to ask, or Pending with the witnesses to ping.
   */
  [[nodiscard]] Step probeStarted( quint64 link_id, quint64 peer_id, const QString& interface_name, const QString& prefix, qint64 msecs_since_write,
                                   const QList<LinkFacts>& interface_links, ProbeOrigin origin );

  /**
   * @brief link_id was just reported not responding: if its verdict was read-backed on our own write, the confirming phase starts now.
   * @return True when the caller should send the peer one more Ping (the second Ping of a hint).
   */
  [[nodiscard]] bool reportGiven( quint64 link_id );

  /** @brief True while link_id is waiting for its report or for its second Ping's silence. */
  [[nodiscard]] bool isConfirming( quint64 link_id ) const noexcept;

  /**
   * @brief link_id's own silence is confirmed (the socket's "not responding").
   * @return Pending when there is no judgment for link_id -- the caller then decides as with no witnesses (hasOpenJudgment() tells the two apart).
   */
  [[nodiscard]] Step silenceConfirmed( quint64 link_id, const QList<LinkFacts>& interface_links );

  /** @brief Advances every open round, and clears "me" on any interface where a byte was read. */
  [[nodiscard]] TickOutcome onTick( const LinksOn& links_on );

  /** @brief link_id answered or closed: its judgment and its confirmation, if any, are dropped with no verdict. @return True if a judgment was open. */
  bool forget( quint64 link_id );

  /** @brief Our own tick came late: every open judgment is dropped. @return How many. */
  int forgiveLateTick();

  /** @brief The interface went away: its judgments and its "me" state go with it. @return True if it was in "me". */
  bool forgetInterface( const QString& interface_name );

  /** @brief The network was reset: nothing is kept. @return The interfaces that were in "me". */
  [[nodiscard]] QStringList reset();

  [[nodiscard]] bool hasOpenJudgment( quint64 link_id ) const noexcept;
  [[nodiscard]] bool hasOpenJudgmentOn( const QString& interface_name ) const noexcept;
  [[nodiscard]] bool isMe( const QString& interface_name ) const noexcept;
  [[nodiscard]] QStringList meInterfaces() const;
  [[nodiscard]] int openJudgmentCount() const noexcept;

  /** @brief The links with an open judgment, for the caller to drop those that answered (forget()). */
  [[nodiscard]] QList<quint64> openJudgmentLinks() const;

private:
  /**
   * @struct Judgment
   * @brief One probed link's open question.
   */
  struct Judgment
  {
    QString interfaceName;
    quint64 peerId{ 0 };
    QString prefix;
    qint64 firstRoundAtMsecs{ 0 };   /**< On the judge's clock: when the first witnesses were asked. */
    qint64 evidenceSinceMsecs{ 0 };  /**< On the judge's clock: the write (or the Ping, when unknown) -- a read younger than now minus this is evidence. */
    qint64 secondRoundAtMsecs{ -1 }; /**< -1 while still in the first round. */
    bool isSilenceConfirmed{ false };
    ProbeOrigin origin{ ProbeOrigin::OwnWrite };
    int witnessesAsked{ 0 };
    QSet<quint64> asked;
  };

  [[nodiscard]] QList<quint64> chooseWitnesses( const Judgment& judgment, quint64 link_id, const QList<LinkFacts>& interface_links, int how_many );
  [[nodiscard]] Step evaluate( quint64 link_id, Judgment& judgment, const QList<LinkFacts>& interface_links );

  /** @brief interface_name is "me" from now: every open judgment and confirmation on it is dropped, its reports held by the caller. */
  void enterMe( const QString& interface_name );

  /** @brief A read-backed Peer verdict on our own write: link_id waits for its report. */
  void noteReadBackedPeer( quint64 link_id, const QString& interface_name );

  /**
   * @struct Confirmation
   * @brief A link reported "X" on read-backed evidence, on its way to "sure".
   */
  struct Confirmation
  {
    QString interfaceName;
    qint64 secondPingAtMsecs{ -1 }; /**< On the judge's clock; -1 while the report is still to be given. */
  };

  KeepaliveConfig m_config;
  MonotonicClock m_monotonicMsecs;
  RandomBelow m_randomBelow;
  QHash<quint64, Judgment> m_judgments;
  QHash<QString, qint64> m_meSinceMsecs; /**< Interface in "me" -> when it entered, on the judge's clock. */
  QHash<quint64, Confirmation> m_confirmations; /**< By link: at most one per link, bounded as the judgments are. */
};

#endif // MM_SMARTSILENCEJUDGE_H
