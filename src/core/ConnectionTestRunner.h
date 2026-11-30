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

#ifndef MM_CONNECTIONTESTRUNNER_H
#define MM_CONNECTIONTESTRUNNER_H

#include "ConnectionTestConfig.h"
#include "ConnectionTestFacts.h"
#include "ConnectionTestReplyPayload.h"
#include "ConnectionTestRequestPayload.h"
#include "ConnectionTestStep.h"
#include "CoreTypes.h"
#include "HostEndpoint.h"
#include "Message.h"
#include "RelayRateLimiter.h"

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QUuid>
#include <memory>

/**
 * @class ConnectionTestRunner
 * @brief Both halves of the connection test on Core's thread: the requester's one running test, and the answers this node owes to other people's tests.
 *
 * **The requester**: start() opens a test and asks for its dial
 * (dialRequested()); Core hands every fact the network thread reports to
 * the note...() functions, and the runner keeps them in
 * ConnectionTestFacts, sends the request once a BeeBEEP 6 is reached
 * (messageSendRequested()), waits for the reply, and closes the test's
 * link when it is over (linkEndRequested()). Every change is said with
 * stepsChanged(); the end, once, with finished(). What the facts mean is
 * SmartConnectionTestDiagnosis' alone.
 *
 * **The answerer**: answer() takes a request and what Core knows of it
 * (whether the address dialed is ours, the requester as the link shows
 * it), spends one dial back from the requester's budget and asks for it
 * (wayBackRequested()), and replies when noteWayBack() says how it went --
 * or at once, RateLimited or NotTried, when there is nothing to dial.
 *
 * **One test at a time**: the screen has one result list and the console
 * reads it; a second start() while one runs is refused.
 *
 * **Its own class, not Core's**: Core is already the place every message
 * passes; the test's state, timers and budget are a small machine of
 * their own, tested here without a network.
 */
class ConnectionTestRunner : public QObject
{
  Q_OBJECT

public:
  /**
   * @brief What answer() needs to know about one request besides the request itself -- Core's facts about the link and itself.
   *
   * **Deliberately bare camelCase fields**: a plain holder.
   */
  struct AnswerFacts
  {
    VNumber requesterId{ ID_INVALID };        /**< Who asked; the reply goes back to it. */
    QUuid requesterUuid;                       /**< Its private uuid: the dial-back budget is per requester. */
    bool isDialedHostOwn{ false };             /**< The host the request names is one of this machine's addresses. */
    quint16 listenPort{ 0 };                   /**< This node's listening port. */
    NetworkAddress observedAddress;            /**< The requester's host on the link and the listen port its Hello declared; invalid when no link shows it. */
    QString appVersion;                        /**< This node's application version. */
  };

  /**
   * @brief Constructs a runner with ConnectionTestConfig's defaults and no test.
   * @param parent Optional QObject parent.
   */
  explicit ConnectionTestRunner( QObject* parent = nullptr );

  /** @brief Takes new numbers: the next test and the next answer use them (the dial-back budget starts afresh). */
  void setConfig( const ConnectionTestConfig& connection_test_config );
  [[nodiscard]] inline const ConnectionTestConfig& config() const noexcept;

  /**
   * @brief Starts a test of endpoint.
   * @param endpoint The host and port as the person wrote them; a port of 0 means default_port.
   * @param default_port The listening port BeeBEEP uses when none is written.
   * @param our_side Our own listening port and firewall verdict, the facts of the last step (ConnectionTestFacts::localListenPort, firewallVerdict).
   * @return The new test's id; a null uuid when a test is already running.
   */
  [[nodiscard]] QUuid start( const HostEndpoint& endpoint, quint16 default_port, const ConnectionTestFacts& our_side );

  /** @brief True while a test has steps still pending. */
  [[nodiscard]] inline bool isRunning() const noexcept;
  /** @brief The running test's id, or the last one's once it finished; null before the first test. */
  [[nodiscard]] inline const QUuid& testId() const noexcept;
  /** @brief The host the current (or last) test was asked for, as written. */
  [[nodiscard]] inline const QString& host() const noexcept;
  /** @brief The port the current (or last) test dials. */
  [[nodiscard]] inline quint16 port() const noexcept;
  /** @brief The current (or last) test's steps, as SmartConnectionTestDiagnosis reads its facts now; empty before the first test. */
  [[nodiscard]] inline const QList<ConnectionTestStep>& steps() const noexcept;
  /** @brief The current (or last) test's cause; empty while it runs. */
  [[nodiscard]] inline const QString& cause() const noexcept;

  /**
   * @brief True while the running test dials network_address, or holds the link it dialed there.
   *
   * What Core asks before saving the address of a link that came up: a
   * test's link is never saved -- the test leaves nothing behind, and
   * **Add this user** saves it by hand, as any manual dial does.
   */
  [[nodiscard]] bool isTestDialOf( const NetworkAddress& network_address ) const noexcept;

  /**
   * @brief The test's host was looked up.
   * @param test_id Ignored unless it is the running test, as in every note...() below.
   * @param addresses What it resolved to.
   * @param chosen The address dialed; invalid when nothing is.
   * @param is_this_device chosen, or every address when nothing is chosen, is this machine.
   * @param is_on_own_network chosen lies inside the subnet of a network this device is on.
   * @param own_network_name That network's name, for the step's sentence.
   */
  void noteLookedUp( const QUuid& test_id, const QList<QHostAddress>& addresses, const NetworkAddress& chosen, bool is_this_device,
                     bool is_on_own_network, const QString& own_network_name );
  /** @brief The test's address was not dialed: blocked, or not on the administrator's list. */
  void noteDialRefused( const QUuid& test_id, bool is_blocked );
  /** @brief The test found a ready link to its address: the request rides on it. */
  void noteAlreadyConnected( const QUuid& test_id, VNumber user_id, quint64 link_id, const QString& peer_app_version );
  /** @brief The test's dial reached a BeeBEEP 6, resolved as user_id over link_id: the request leaves now. */
  void noteDialed( const QUuid& test_id, VNumber user_id, quint64 link_id, qint64 connect_msecs, const QString& peer_app_version );
  /** @brief The test's dial ended without a handshake (facts as its socket recorded them). */
  void noteDialEnded( const QUuid& test_id, const DialEndFacts& facts, qint64 connect_msecs );
  /** @brief The test's dial reached a listener that sent no Hello (facts as its socket recorded them), and the bridge tries an old HELLO there now. */
  void noteLegacyRetrying( const QUuid& test_id, const DialEndFacts& facts, qint64 connect_msecs );
  /** @brief The test's dial reached a listener that sent no Hello (facts as its socket recorded them), and the old HELLO is withheld there: a network password is set. The dial ends here; search_reaches_legacy says whether a person's search would make a 5.x there dial in. */
  void noteLegacyWithheld( const QUuid& test_id, const DialEndFacts& facts, qint64 connect_msecs, bool search_reaches_legacy );
  /** @brief A BeeBEEP 5 answered at the test's address. */
  void noteLegacyAnswered( const QUuid& test_id );
  /** @brief The test's link closed before the test let it go: with the peer's Bye, when one came. */
  void noteLinkEnded( const QUuid& test_id, bool received_bye, LinkByeReason bye_reason );
  /** @brief A reply arrived from user_id: taken only when it names the running test and comes from the peer the request went to. */
  void noteReply( VNumber user_id, const ConnectionTestReplyPayload& reply );
  /** @brief user_id cannot read the request (its UnknownTypeNotice): an older BeeBEEP 6. */
  void noteRequestRefused( VNumber user_id );

  /**
   * @brief Answers another node's request: the dial back asked for, or the reply at once.
   * @param request The request, as decoded.
   * @param facts What Core knows of the link and of itself.
   */
  void answer( const ConnectionTestRequestPayload& request, const AnswerFacts& facts );
  /** @brief The dial back for the request named test_id ended: the reply leaves. */
  void noteWayBack( const QUuid& test_id, ConnectionTestWayBack way_back, qint32 msecs );

  /** @brief Gives every requester its dial backs for one tick; meant for Core::onTickEvent(). */
  void onTick();

signals:
  /** @brief Dial endpoint for the test test_id (NetworkManager::startConnectionTestDial()). */
  void dialRequested( const QUuid& test_id, const HostEndpoint& endpoint );
  /** @brief Close the link the test test_id dialed (NetworkManager::endConnectionTestLink()). */
  void linkEndRequested( const QUuid& test_id );
  /** @brief Dial network_address back for the test test_id, within timeout_msecs (NetworkManager::probeWayBack()). */
  void wayBackRequested( const QUuid& test_id, const NetworkAddress& network_address, int timeout_msecs );
  /** @brief Send message to user_id: a request or a reply, both for one recipient with somebody waiting. */
  void messageSendRequested( VNumber user_id, const Message& message );
  /** @brief The running test learned something: steps() has changed. */
  void stepsChanged( const QUuid& test_id );
  /** @brief The test is over: steps() and cause() are final. Emitted once per test. */
  void finished( const QUuid& test_id );

private:
  /** @brief Reads the facts again, says what changed, and ends the test when nothing is pending. */
  void refresh();
  /** @brief The deadline: whatever is not known now is final. */
  void onDeadline();
  /** @brief The request leaves for user_id (a BeeBEEP 6 was reached), the reply's wait starts. */
  void sendRequest( VNumber user_id, quint64 link_id );
  [[nodiscard]] bool isCurrent( const QUuid& test_id ) const noexcept;

  ConnectionTestConfig m_config;

  // The requester's test.
  QUuid m_testId;
  ConnectionTestFacts m_facts;
  QList<ConnectionTestStep> m_steps;
  QString m_cause;
  bool m_isRunning{ false };
  bool m_hasLink{ false };          /**< The test dialed a link of its own, closed when the test is over. */
  VNumber m_answererId{ ID_INVALID }; /**< Where the request went; a reply from anyone else is ignored. */
  QTimer m_deadlineTimer;
  QTimer m_replyTimer;

  // The answers this node owes.
  struct PendingAnswer
  {
    VNumber requesterId{ ID_INVALID };
    ConnectionTestReplyPayload reply;
  };
  QHash<QUuid, PendingAnswer> m_pendingAnswers;
  std::unique_ptr<RelayRateLimiter> mp_wayBackLimiter;
};

// Inline Functions
inline const ConnectionTestConfig& ConnectionTestRunner::config() const noexcept { return m_config; }
inline bool ConnectionTestRunner::isRunning() const noexcept { return m_isRunning; }
inline const QUuid& ConnectionTestRunner::testId() const noexcept { return m_testId; }
inline const QString& ConnectionTestRunner::host() const noexcept { return m_facts.host; }
inline quint16 ConnectionTestRunner::port() const noexcept { return m_facts.port; }
inline const QList<ConnectionTestStep>& ConnectionTestRunner::steps() const noexcept { return m_steps; }
inline const QString& ConnectionTestRunner::cause() const noexcept { return m_cause; }

#endif // MM_CONNECTIONTESTRUNNER_H
