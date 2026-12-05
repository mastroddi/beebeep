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

#ifndef MM_CONNECTION_H
#define MM_CONNECTION_H

#include "ConnectionSocket.h"
#include "LinkMessageGate.h"
#include "DialEndFacts.h"

#include <QElapsedTimer>
#include <QList>
#include <QString>
#include <QUuid>

/**
 * @class Connection
 * @brief A ConnectionSocket bound to the identity of the peer at its other end.
 *
 * ConnectionSocket knows nothing about who its peer is: it only knows how to
 * move Message-shaped bytes back and forth once its handshake has completed.
 * Connection adds exactly one thing on top: a userId. Nothing about a Message
 * itself ever carries sender identity (see Message's own class comment) --
 * once a peer has been identified, every message coming from this connection
 * is known to come from that peer, by construction.
 *
 * A Connection does not identify its peer by itself: userId starts as
 * ID_INVALID and stays that way until some higher-level exchange (outside
 * this class' concern) learns who the peer is and calls setReadyForUse().
 * Until then, isReadyForUse() is false even though the handshake may already
 * be complete.
 *
 * Identifying the peer typically requires crossing to another thread (e.g.
 * resolving a peer's identity against a user repository owned by a different
 * thread than this connection's), so isReadyForUse() can lag noticeably
 * behind isHandshakeCompleted() -- long enough for the peer, once its own
 * handshake and identification are done, to already be sending real
 * application messages. Those arrive here fully decrypted (the crypto
 * handshake and the identity handshake are independent), so they cannot
 * simply be forwarded with no known userId, nor dropped. Connection buffers
 * them and flushes the backlog, in order, the moment setReadyForUse() is
 * finally called. To bound how much a peer -- or an unexpectedly slow
 * identification on this side -- can make this class hold in memory while
 * waiting, both a maximum backlog size and a maximum wait time are enforced;
 * either one being exceeded closes the connection with an explanation
 * instead of buffering or waiting indefinitely.
 *
 * Connection sends its own Message::Type::Identity announcement -- its
 * local_private_uuid and a tag proving it holds the static key its Hello
 * announced (LinkIdentityProof) -- the moment the handshake completes, and
 * expects the same from the peer. Once a proof verifies,
 * identityAnnounced() is emitted with the peer's QUuid and static key; a
 * second one is ignored, and a missing, malformed or wrong proof is a Bye
 * -- a handshake failure, not a decode failure: no peer is established
 * yet, so the keep-the-connection rule for post-handshake frames does not
 * apply. Connection deliberately stops there: turning
 * that QUuid into a userId means looking it up (and possibly creating one)
 * in a user repository that, in practice, lives on another thread, which is
 * outside what a single connection can or should do by itself. Whoever owns
 * that repository is expected to answer with setReadyForUse().
 */
class Connection : public ConnectionSocket
{
  Q_OBJECT

public:
  /**
   * @brief Constructs the connection, ready to either connect out or accept an inbound connection.
   * @param security_manager Shared crypto engine, forwarded to ConnectionSocket.
   * @param static_key This installation's static key, forwarded to ConnectionSocket. Not owned; must outlive this instance.
   * @param local_private_uuid This host's own persistent identity, announced to the peer right after the handshake completes.
   * @param config Per-connection policy, forwarded to ConnectionSocket.
   * @param local_listen_port This host's own TCP listening port, forwarded to ConnectionSocket -- see its own constructor doc comment.
   * @param parent Optional QObject parent.
   */
  explicit Connection( SecurityManager& security_manager,
                        const LinkStaticKeyInterface& static_key,
                        const QUuid& local_private_uuid,
                        const Config& config = Config(),
                        quint16 local_listen_port = 0,
                        QObject* parent = Q_NULLPTR );

  /**
   * @brief Serializes and sends a Message to the peer.
   * @param message Message to send; only valid once the handshake has completed.
   * @param send_class_hint The sender's in-process class wish, never on the wire (ConnectionSocket::sendData()).
   * @return True if the message was sent successfully, false otherwise.
   */
  bool sendMessage( const Message& message, std::optional<SmartSendClass::Class> send_class_hint = std::nullopt );

  /**
   * @brief Records the peer's identity once a higher-level exchange has established it, and flushes any messages buffered while waiting for it.
   * @param user_id Numeric id of the peer using this connection.
   */
  void setReadyForUse( VNumber user_id );

  /**
   * @brief Records whether NetworkManager created this outbound connection as a direct result of its own broadcast/multicast discovery hit, as opposed to a manual "+"/gossip-driven connectToAddress() call.
   *
   * Set once, right after NetworkManager::attemptConnectionTo() creates the
   * connection and before it actually dials out -- never meaningful for an
   * inbound (accepted) connection, which stays at its default of false: an
   * inbound connection was, by construction, never the result of *this*
   * installation's own onPeerFound() (which is why that is exactly the
   * right default, not an oversight). Threaded through to
   * Core::onPeerConnected() as via_discovery, which with
   * dialedForUnicastAnnounce() decides whether the peer's address is worth
   * persisting for a future restart (Core::persistKnownAddress()).
   * @param via_discovery True if NetworkManager::onPeerFound() (broadcast or multicast) triggered this connection.
   */
  inline void setViaDiscovery( bool via_discovery ) noexcept;

  /**
   * @brief Reports whatever setViaDiscovery() last recorded -- see its own doc comment. False (the default) for every inbound connection.
   */
  [[nodiscard]] inline bool viaDiscovery() const noexcept;

  /**
   * @brief Records that this outbound connection was dialed for messages queued toward the peer (DialReason::QueuedMessages).
   *
   * Set once by NetworkManager::startDial(), like setViaDiscovery(); false
   * for every inbound connection. Threaded through to
   * Core::onPeerConnected(), where SmartOutbox lets that peer's queue leave
   * at once instead of on the tick.
   */
  inline void setDialedForQueuedMessages( bool dialed_for_queued_messages ) noexcept;

  /** @brief Reports whatever setDialedForQueuedMessages() last recorded; false by default. */
  [[nodiscard]] inline bool dialedForQueuedMessages() const noexcept;

  /**
   * @brief Records that this discovery dial answers an Announce addressed to one of our own addresses, not a broadcast or multicast one.
   *
   * Set once by NetworkManager::startDial(), like setViaDiscovery(); false
   * for every other dial and every inbound connection. Threaded through to
   * Core, which saves the peer's address when this is true although the
   * dial came from discovery: an Announce sent to us alone is the way a
   * network that filters broadcast lets the peer be found, and nothing
   * would find it there again.
   */
  inline void setDialedForUnicastAnnounce( bool dialed_for_unicast_announce ) noexcept;

  /** @brief Reports whatever setDialedForUnicastAnnounce() last recorded; false by default. */
  [[nodiscard]] inline bool dialedForUnicastAnnounce() const noexcept;

  /**
   * @brief Records the host name this outbound connection's address was looked up from (NetworkManager::connectToHost()).
   *
   * Set once by NetworkManager::startDial(), like setViaDiscovery(); empty
   * for a dial to an address and for every inbound connection. Threaded
   * through to Core::onPeerConnected(), which saves the name with the
   * address so the next start looks the name up again.
   */
  inline void setDialedHostName( const QString& host_name );

  /** @brief Reports whatever setDialedHostName() last recorded; empty by default. */
  [[nodiscard]] inline const QString& dialedHostName() const noexcept;

  /**
   * @brief Records that the person asked for this outbound connection (DialReason::Manual).
   *
   * Set by NetworkManager::startDial(), and later by
   * NetworkManager::attemptConnectionTo() when the person asks for an
   * address already being dialed for another reason; false for every
   * inbound connection. Threaded through to Core::onPeerConnected(), which
   * saves the address as KnownAddress::Origin::ByHand.
   */
  inline void setDialedByHand( bool dialed_by_hand ) noexcept;

  /** @brief Reports whatever setDialedByHand() last recorded; false by default. */
  [[nodiscard]] inline bool dialedByHand() const noexcept;

  /**
   * @brief Marks an outbound connection as a connection test's own dial (NetworkManager::startConnectionTestDial()), for its whole life.
   *
   * **On the connection, not only in the manager's table**: its end can be
   * handled more than once while its socket closes, and the dialer's own
   * old-HELLO retry must leave it alone every time.
   */
  inline void setForConnectionTest( bool for_connection_test ) noexcept;

  /** @brief Reports whatever setForConnectionTest() last recorded; false by default. */
  [[nodiscard]] inline bool isForConnectionTest() const noexcept;

  /**
   * @brief True once the TCP connection itself was established, whatever happened to the handshake after; always true for an inbound connection.
   *
   * With isHandshakeCompleted() and hasReceivedBye() this tells an
   * outbound dial that reached a listener but never got a handshake back
   * -- an old BeeBEEP 5.x client sits silent on a native HELLO -- apart
   * from one that was refused (a Bye) or never answered TCP at all.
   */
  [[nodiscard]] inline bool reachedPeer() const noexcept;

  /** @brief True once the peer sent a Bye, before or after the handshake (ConnectionSocket::byeReceived()). */
  [[nodiscard]] inline bool hasReceivedBye() const noexcept;

  /** @brief The code of the peer's Bye; Unspecified before one arrived (hasReceivedBye()). */
  [[nodiscard]] inline LinkByeReason byeReason() const noexcept;

  /**
   * @brief Everything this connection recorded about how an outbound dial went, for classifyDialEnd().
   *
   * **Facts only**: what ends a failed dial, and when, is NetworkManager's
   * (onConnectionError(), the connect timeout); what the facts mean is
   * classifyDialEnd()'s.
   */
  [[nodiscard]] DialEndFacts dialEndFacts() const;

  /**
   * @brief Returns the identified peer's numeric id, or ID_INVALID if not yet known.
   */
  [[nodiscard]] inline VNumber userId() const noexcept;

  /**
   * @brief Returns the peer's persistent QUuid, as announced via identityAnnounced(), or a null QUuid if not yet received.
   */
  [[nodiscard]] inline const QUuid& peerUuid() const noexcept;

  /**
   * @brief Reports whether the handshake has completed and the peer has been identified.
   * @return True once both isHandshakeCompleted() and userId() != ID_INVALID hold.
   */
  [[nodiscard]] inline bool isReadyForUse() const noexcept;

  /**
   * @brief Advances ConnectionSocket's own keepalive bookkeeping, then aborts the connection if it has sat handshake-complete but not ready for use for too long.
   *
   * Not a virtual override -- ConnectionSocket::onTickEvent() isn't virtual --
   * so this only takes effect when called through a Connection (not a plain
   * ConnectionSocket) pointer or reference, which is always the case for how
   * this class is meant to be used.
   */
  void onTickEvent();

signals:
  /**
   * @brief Emitted for every application Message received from the now-identified peer.
   * @param user_id Numeric id of the peer this connection belongs to.
   * @param message Decoded Message.
   */
  void newMessage( VNumber user_id, const Message& message );

  /**
   * @brief Emitted for a well-formed post-handshake frame whose Message::Type value this build doesn't recognize, now with the identified peer's own userId() attached -- see ConnectionSocket::unsupportedMessageTypeReceived()'s own comment for why the connection stays open for this instead of aborting.
   * @param user_id Numeric id of the peer this connection belongs to.
   * @param raw_type_value The unrecognized type value actually read from the wire.
   */
  void newUnsupportedMessageType( VNumber user_id, qint32 raw_type_value );

  /**
   * @brief Emitted once, when the peer's Message::Type::Identity announcement has been received and its proof verified (LinkIdentityProof).
   *
   * Does not by itself make isReadyForUse() true: whoever is listening is
   * expected to resolve peer_uuid to a userId (creating one if this is a
   * never-seen-before peer) and call setReadyForUse() with the result.
   *
   * @param peer_uuid The peer's own persistent identity, as its proof showed it.
   * @param peer_static_key The static key the peer proved it holds (peerStaticKey()): the key this uuid is bound to on this link.
   */
  void identityAnnounced( const QUuid& peer_uuid, const QByteArray& peer_static_key );

  /**
   * @brief The peer proposes retiring this link, naming it by link_id -- emitted instead of newMessage(), and like it only once the link is ready for use.
   */
  void linkRetireReceived( quint64 link_id );

  /**
   * @brief The peer stopped choosing this link after this side's own LinkRetire -- emitted instead of newMessage(), once ready for use.
   */
  void linkRetireAckReceived( quint64 link_id );

private slots:
  void onMessageReceived( const Message& message );
  void onUnsupportedMessageTypeReceived( qint32 raw_type_value );
  void onHandshakeCompleted();

private:
  /** @brief Routes one message received on a ready link: LinkRetire/LinkRetireAck to their own signals, everything else to newMessage(). */
  void deliverMessage( const Message& message );

  QUuid m_localPrivateUuid;
  QUuid m_peerUuid;
  VNumber m_userId{ ID_INVALID };
  bool m_identityAnnounced{ false };
  bool m_viaDiscovery{ false };
  QString m_dialedHostName;
  bool m_dialedForQueuedMessages{ false };
  bool m_dialedForUnicastAnnounce{ false };
  bool m_dialedByHand{ false };
  bool m_reachedPeer{ false };
  bool m_byeReceived{ false };
  bool m_forConnectionTest{ false };
  LinkByeReason m_byeReason{ LinkByeReason::Unspecified };
  QList<Message> m_pendingMessages;
  qint64 m_pendingBytes{ 0 }; /**< The bytes of m_pendingMessages, bounded by the config's pendingBytesBeforeIdentityMax. */
  QElapsedTimer m_handshakeCompletedTimer;
  LinkMessageGate m_messageGate; ///< What this link lets through once only (a second PreferencesExchange is dropped).
};

// Inline Functions
inline VNumber Connection::userId() const noexcept { return m_userId; }
inline const QUuid& Connection::peerUuid() const noexcept { return m_peerUuid; }
inline bool Connection::isReadyForUse() const noexcept { return isHandshakeCompleted() && m_userId != ID_INVALID; }
inline void Connection::setViaDiscovery( bool via_discovery ) noexcept { m_viaDiscovery = via_discovery; }
inline bool Connection::viaDiscovery() const noexcept { return m_viaDiscovery; }
inline void Connection::setDialedHostName( const QString& host_name ) { m_dialedHostName = host_name; }
inline const QString& Connection::dialedHostName() const noexcept { return m_dialedHostName; }
inline void Connection::setDialedForQueuedMessages( bool dialed_for_queued_messages ) noexcept { m_dialedForQueuedMessages = dialed_for_queued_messages; }
inline bool Connection::dialedForQueuedMessages() const noexcept { return m_dialedForQueuedMessages; }
inline void Connection::setDialedForUnicastAnnounce( bool dialed_for_unicast_announce ) noexcept { m_dialedForUnicastAnnounce = dialed_for_unicast_announce; }
inline bool Connection::dialedForUnicastAnnounce() const noexcept { return m_dialedForUnicastAnnounce; }
inline void Connection::setDialedByHand( bool dialed_by_hand ) noexcept { m_dialedByHand = dialed_by_hand; }
inline bool Connection::dialedByHand() const noexcept { return m_dialedByHand; }
inline bool Connection::reachedPeer() const noexcept { return m_reachedPeer || isServerSocket(); }
inline bool Connection::hasReceivedBye() const noexcept { return m_byeReceived; }
inline void Connection::setForConnectionTest( bool for_connection_test ) noexcept { m_forConnectionTest = for_connection_test; }
inline bool Connection::isForConnectionTest() const noexcept { return m_forConnectionTest; }
inline LinkByeReason Connection::byeReason() const noexcept { return m_byeReason; }

#endif // MM_CONNECTION_H
