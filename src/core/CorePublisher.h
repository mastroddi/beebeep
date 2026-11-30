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

#ifndef MM_COREPUBLISHER_H
#define MM_COREPUBLISHER_H

#include "CorePublication.h"
#include "DiagnosticsConfig.h"
#include "VNumberSet.h"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QRandomGenerator>
#include <QElapsedTimer>
#include <QTimer>

#include <array>
#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include <optional>

class Core;
class CoreServices;
class ChatArchiveService;
class ServiceHost;

/**
 * @class CorePublisher
 * @brief Collects a turn of Core -- the signals the interface listens to, the answers it asked for -- and hands it over at the turn's end as one CorePublication: the new state first, then the replays.
 *
 * Lives on Core's thread. A relay (relay(), made by CoreClient for each
 * signal it re-emits) runs, directly, inside Core's own emission: it marks
 * the signal's domain dirty and appends a replay that holds the arguments
 * by value. When Core's thread is about to wait for events
 * (QAbstractEventDispatcher::aboutToBlock), or after
 * DiagnosticsConfig::uiPublishMaxDelayMsecs while it stays busy, the dirty
 * domains are rebuilt from Core into a new CoreState and the whole turn is
 * posted to the client in one queued call. A slot run by a replayed signal
 * therefore always reads a state that already holds what the signal
 * announced: the order is the construction's, not the slots' care.
 *
 * **Deliberately whole domains, not deltas**: a domain is rebuilt by
 * copying Core's own containers, implicitly shared, so the interface sees
 * what Core has, never a mirror that one wrong delta could make drift.
 *
 * **Deliberately no lock anywhere**: everything here runs on Core's
 * thread, except isIdle() and publishedSequence(), atomics a test reads.
 *
 * **The hold**: a post the client has not acknowledged
 * (acknowledge()) for DiagnosticsConfig::uiSilenceMsecs says the
 * interface is not taking them -- stalled, or still draining. Core then
 * posts nothing more: each turn still rebuilds the state, the replays
 * of the Pictured kind are dropped and the Kept ones, the answers among
 * them, are kept in order; at the next acknowledgement one publication,
 * a picture, carries the newest state and what was kept. At most one
 * post waits on the client, plus the picture.
 *
 * **The jitter mode** (setJitter(), Debug builds only) publishes after a
 * random delay instead of at the turn's end and splits a turn in two at a
 * random place, so that an assumption on the timing shows while everything
 * still runs on one thread.
 */
class CorePublisher : public QObject
{
  Q_OBJECT
public:
  /** @brief The domains of CoreState, each rebuilt alone. */
  enum class Domain
  {
    Users,
    App,      /**< Rebuilt at every publication: see CoreStateApp. */
    Settings,
    Chats,
    Plugins,
    Network,
    NumDomains
  };

  /** @brief What the client runs for each publication, on its own thread. */
  using Receiver = std::function<void( const CorePublication& )>;

  /** @brief What a held turn does with a relayed signal's replay. */
  enum class Replay
  {
    Kept,     /**< Replayed after the picture's state, in order: the default, so a signal no listener catches up on is never lost. */
    Pictured  /**< Dropped: its listener catches up from the picture's state. */
  };

  /**
   * @brief Builds the publisher on Core's thread, idle until attach().
   * @param core Must outlive this object.
   * @param parent Optional QObject parent.
   */
  explicit CorePublisher( Core& core, QObject* parent = nullptr );

  /**
   * @brief Starts publishing to receive, run with context's thread as its own: the full state at once (returned), then one publication per turn.
   *
   * **On Core's thread**: while Core and the interface share one, the
   * client calls it directly and starts from the returned state.
   * @param context The client; a publication posted after its end is dropped.
   * @param receive Run for each publication, on context's thread.
   * @return The state as it is now, every domain built.
   */
  [[nodiscard]] std::shared_ptr<const CoreState> attach( QObject* context, Receiver receive );

  /** @brief Stops publishing: what was collected is dropped. On Core's thread, before the client ends. */
  void detach();

  /**
   * @brief Re-emits sender's signal on the client after the state it changed: the domain marked dirty, the arguments kept by value for replay.
   *
   * Connected directly, so it runs inside the emission, on Core's thread.
   * `connect()` itself is safe from any thread, so the client calls this
   * from its own.
   * @param domain What the signal changes.
   * @param sender Core, or one of the objects it owns.
   * @param signal The signal to relay.
   * @param replay Run on the client's thread with the same arguments; it emits the client's own signal.
   * @return The connection, which the client disconnects at its end.
   */
  template<typename Sender, typename... Args, typename ReplayFunction>
  QMetaObject::Connection relay( Domain domain, Sender* sender, void ( Sender::*signal )( Args... ), ReplayFunction replay )
  {
    return relay( Replay::Kept, domain, sender, signal, std::move( replay ) );
  }

  /** @brief relay(), its replay of the given kind in a held turn. */
  template<typename Sender, typename... Args, typename ReplayFunction>
  QMetaObject::Connection relay( Replay kind, Domain domain, Sender* sender, void ( Sender::*signal )( Args... ), ReplayFunction replay )
  {
    return connect( sender, signal, this, [ this, kind, domain, replay ]( Args... args )
    {
      noteDirty( domain );
      append( [ replay, args... ]() { replay( args... ); }, kind );
    }, Qt::DirectConnection );
  }

  /**
   * @brief relay(), with Core's verdict on the signal taken inside the emission and replayed after the arguments.
   *
   * For a fact the client must read as it stood when Core emitted, not as
   * the turn's end left it: judge runs on Core's thread, at once.
   * @param domain What the signal changes.
   * @param sender Core, or one of the objects it owns.
   * @param signal The signal to relay.
   * @param judge Run inside the emission with the signal's arguments; its result is kept by value.
   * @param replay Run on the client's thread with the same arguments, then the verdict.
   * @return The connection, which the client disconnects at its end.
   */
  template<typename Sender, typename... Args, typename Judge, typename ReplayFunction>
  QMetaObject::Connection relayJudged( Domain domain, Sender* sender, void ( Sender::*signal )( Args... ), Judge judge, ReplayFunction replay )
  {
    return relayJudged( Replay::Kept, domain, sender, signal, std::move( judge ), std::move( replay ) );
  }

  /** @brief relayJudged(), its replay of the given kind in a held turn. */
  template<typename Sender, typename... Args, typename Judge, typename ReplayFunction>
  QMetaObject::Connection relayJudged( Replay kind, Domain domain, Sender* sender, void ( Sender::*signal )( Args... ), Judge judge, ReplayFunction replay )
  {
    return connect( sender, signal, this, [ this, kind, domain, judge, replay ]( Args... args )
    {
      noteDirty( domain );
      auto verdict = judge( args... );
      append( [ replay, args..., verdict ]() { replay( args..., verdict ); }, kind );
    }, Qt::DirectConnection );
  }

  /**
   * @brief Appends an answer to the turn under way: run on the client after this turn's state, as an ask's continuation.
   *
   * On Core's thread. An answer alone, with no domain dirty, still makes a
   * publication, with the state unchanged.
   */
  void appendAnswer( std::function<void()> answer );

  /**
   * @brief The client has applied every publication up to sequence: it takes posts again. From any thread.
   *
   * Lock-free: one atomic store, and while a picture is owed, one post of
   * it to this object's thread.
   */
  void acknowledge( quint64 sequence ) noexcept;

  /** @brief True while turns are held for a silent client (see the class's comment). On Core's thread. */
  [[nodiscard]] bool isHolding() const noexcept { return m_holding; }

  /** @brief Marks domain to be rebuilt whole at this turn's end, though no relayed signal said so (an ask whose change Core does not signal). */
  void markDirty( Domain domain );

  /** @brief Takes new numbers: the maximum delay of a busy turn. Connected to Core::diagnosticsConfigChanged(). */
  void setConfig( const DiagnosticsConfig& diagnostics_config );

  /** @brief Nothing collected and waiting for the turn's end; safe from any thread. */
  [[nodiscard]] inline bool isIdle() const noexcept;

  /** @brief The sequence of the last publication posted; safe from any thread. */
  [[nodiscard]] inline quint64 publishedSequence() const noexcept;

  /**
   * @brief Turns the jitter mode on (a seed) or off (nullopt).
   * @return False, and nothing changes, in a Release build: the mode exists in Debug builds alone.
   */
  bool setJitter( std::optional<quint32> seed );

  /**
   * @brief Turns the verify mode on or off: each rebuild of a part of a domain is checked against a whole one, a warning naming every difference.
   * @return False, and nothing changes, in a Release build: the mode exists in Debug builds alone.
   */
  bool setVerify( bool on );

  /**
   * @brief The services that own Core and this publisher, for what lives beside Core and not in it (the console); set once by them, before any client attaches.
   *
   * **Deliberately here, on Core's side**: a request the interface posts
   * reaches the services through this pointer inside the closure that runs
   * on Core's thread, and no object of the interface ever holds it.
   */
  void setServices( CoreServices* p_services ) noexcept;

  /** @brief The services set by setServices(); null where a test builds Core alone. Dereferenced on Core's thread only. */
  [[nodiscard]] inline CoreServices* services() const noexcept;

  /**
   * @brief The ServiceHost beside Core (the 5.x import), as setServices(); null to say it is gone.
   *
   * **Deliberately its own pointer, not reached through services()**: a
   * test builds ServiceHost around Core with no CoreServices, and the
   * services set it once they built it and clear it as they stop it.
   */
  void setServiceHost( ServiceHost* p_service_host ) noexcept;

  /** @brief The ServiceHost set by setServiceHost(); null where Core runs without one. Dereferenced on Core's thread only. */
  [[nodiscard]] inline ServiceHost* serviceHost() const noexcept;

  /**
   * @brief The chat archives (ServiceHost's own service, or a test's), as setServiceHost(); set before any client attaches, null to say it is gone.
   *
   * Its list is published in App; a request reaches it inside the closure
   * that runs on Core's thread.
   */
  void setChatArchiveService( ChatArchiveService* p_chat_archive_service ) noexcept;

  /** @brief The service set by setChatArchiveService(); null where Core runs without one. Dereferenced on Core's thread only. */
  [[nodiscard]] inline ChatArchiveService* chatArchiveService() const noexcept;

private:
  /** @brief Marks domain dirty for this turn's end: rebuilt as its own signals of the turn allow, whole if none of them said what changed. */
  void noteDirty( Domain domain );

  /** @brief Forgets what the turn marked: on attach, detach, and once published. */
  void clearDirty();

  /** @brief Adds one replay to the turn under way, and arms the turn's end. */
  void append( std::function<void()> replay, Replay kind = Replay::Kept );

  /** @brief Arms the maximum-delay timer when something is collected and it is not running. */
  void armTurnEnd();

  /** @brief Core's thread is about to wait: the turn is over. */
  void onAboutToBlock();

  /** @brief Rebuilds the dirty domains and posts the turn, split in two in the jitter mode. */
  void publish();

  /** @brief Posts one publication to the client. */
  void post( CorePublication publication );

  /** @brief True when the oldest post the client has not acknowledged waited past uiSilenceMsecs: the turn is held. */
  [[nodiscard]] bool clientIsSilent();

  /** @brief The turn's replays, held: the Kept ones kept in order, the Pictured ones dropped. */
  void hold( QList<std::function<void()>> replays, QList<Replay> kinds );

  /** @brief At the client's return: one publication of the newest state with what the hold kept. */
  void publishPicture();

  /** @brief Rebuilds domain into state, from Core: whole, or as the turn's signals allow. One line per domain. */
  void rebuild( CoreState& state, Domain domain, bool whole ) const;

  // One set per domain, each in CorePublisher<Domain>.cpp.
  /** @brief Connects, directly, to the Core signals that say which users the turn changed. */
  void trackUsers();
  /** @brief user_id's facts are judged again at this turn's end. */
  void noteUserChanged( VNumber user_id );
  /** @brief A users signal of the turn changed no user's facts. */
  void noteUsersTold();
  void rebuildUsers( CoreState& state, bool whole ) const;
  void rebuildApp( CoreState& state ) const;
  void rebuildSettings( CoreState& state ) const;
  /** @brief Connects, directly, to the Core signals that change a chat's container. */
  void trackChats();
  void rebuildChats( CoreState& state ) const;
  /** @brief The verify mode, for a turn that did not mark the chats: warns of any container Core changed with no signal. */
  void verifyChats( const CoreState& state ) const;
  /** @brief Connects, directly, to the plugin host's signals that change a record or the registry. */
  void trackPlugins();
  /** @brief The turn's end: the session states that notified are read once, and the plugins domain marked dirty when a mirrored value changed. */
  void readPluginStates();
  void rebuildPlugins( CoreState& state ) const;
  /** @brief The verify mode, for a turn that did not mark the plugins: warns of a record or manifest changed with no signal. */
  void verifyPlugins( const CoreState& state ) const;
  /** @brief Connects, directly, to the signals that change a network, the firewall's verdict, the search distance or the connection test. */
  void trackNetwork();
  void rebuildNetwork( CoreState& state ) const;
  /** @brief The verify mode, for a turn that did not mark the networks: warns of anything changed with no signal. */
  void verifyNetwork( const CoreState& state ) const;

  Core& m_core;
  CoreServices* mp_services{ nullptr };
  ServiceHost* mp_serviceHost{ nullptr };
  ChatArchiveService* mp_chatArchiveService{ nullptr };
  DiagnosticsConfig m_config;
  QTimer m_maxDelayTimer;
  QPointer<QObject> mp_receiverContext;
  Receiver m_receive;
  std::shared_ptr<const CoreState> mp_state;
  std::array<bool, static_cast<std::size_t>( Domain::NumDomains )> m_dirty{};
  std::array<bool, static_cast<std::size_t>( Domain::NumDomains )> m_whole{}; /**< Rebuilt whole, not as its signals allow. */
  VNumberSet m_changedUserIds; /**< The users the turn's signals named. */
  bool m_usersTold{ false };   /**< A users signal of the turn said what it changed: no other rebuilds the domain in part. */
  bool m_pluginStatesUnread{ false }; /**< A session's state object notified this turn: read once at the turn's end, the domain dirty only when a value changed. */
  bool m_verify{ false };      /**< The verify mode; Debug builds alone. */
  QList<std::function<void()>> m_replays;
  QList<Replay> m_replayKinds;      /**< One per m_replays entry. */
  QElapsedTimer m_clock;            /**< When posts left, for the hold's threshold. */
  std::deque<std::pair<quint64, qint64>> m_inFlight; /**< The posts not yet acknowledged: sequence, m_clock's msecs at the post. */
  bool m_holding{ false };
  QList<std::function<void()>> m_held; /**< What the held turns kept, in order, for the picture. */
  std::atomic<quint64> m_acknowledged{ 0 };
  std::atomic<bool> m_pictureOwed{ false };
  quint64 m_sequence{ 0 };
  std::atomic<bool> m_idle{ true };
  std::atomic<quint64> m_publishedSequence{ 0 };
  std::optional<QRandomGenerator> m_jitter; /**< Set in the jitter mode alone. */
  QTimer m_jitterTimer;                     /**< The jitter mode's random turn end, instead of aboutToBlock. */
};

inline bool CorePublisher::isIdle() const noexcept { return m_idle.load( std::memory_order_acquire ); }
inline quint64 CorePublisher::publishedSequence() const noexcept { return m_publishedSequence.load( std::memory_order_acquire ); }

inline CoreServices* CorePublisher::services() const noexcept { return mp_services; }
inline ServiceHost* CorePublisher::serviceHost() const noexcept { return mp_serviceHost; }
inline ChatArchiveService* CorePublisher::chatArchiveService() const noexcept { return mp_chatArchiveService; }

#endif // MM_COREPUBLISHER_H
