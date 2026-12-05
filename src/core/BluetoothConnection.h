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

#ifndef MM_BLUETOOTHCONNECTION_H
#define MM_BLUETOOTHCONNECTION_H

#include "BluetoothConnectionSocket.h"
#include "LinkMessageGate.h"
#include "CoreTypes.h"

#include <QElapsedTimer>
#include <QList>
#include <QUuid>

/**
 * @class BluetoothConnection
 * @brief A BluetoothConnectionSocket bound to the identity of the peer at its other end -- the Bluetooth sibling of Connection.
 *
 * Mirrors Connection exactly, field for field and behavior for behavior
 * (see that class's own comment for the full identity-handshake rationale:
 * the Message::Type::Identity announcement, why identification can lag
 * behind the crypto handshake, and why messages arriving in that gap are
 * buffered rather than dropped or forwarded with no known userId). Unlike
 * BluetoothConnectionSocket's own relationship to ConnectionSocket, this
 * class *can* inherit its Bluetooth counterpart directly --
 * BluetoothConnectionSocket is a plain QObject, not a QTcpSocket, so
 * nothing prevents the same public-inheritance shape Connection uses.
 */
class BluetoothConnection : public BluetoothConnectionSocket
{
  Q_OBJECT

public:
  /**
   * @brief Constructs the connection, bound to an already-established GATT link for its entire lifetime.
   * @param security_manager Shared crypto engine, forwarded to BluetoothConnectionSocket.
   * @param static_key This installation's static key, forwarded to BluetoothConnectionSocket. Not owned; must outlive this instance.
   * @param link Where outgoing chunks are actually written, forwarded to BluetoothConnectionSocket.
   * @param local_private_uuid This host's own persistent identity, announced to the peer right after the handshake completes.
   * @param config Per-connection policy, forwarded to BluetoothConnectionSocket.
   * @param parent Optional QObject parent.
   */
  explicit BluetoothConnection( SecurityManager& security_manager,
                                 const LinkStaticKeyInterface& static_key,
                                 BluetoothLinkInterface& link,
                                 const QUuid& local_private_uuid,
                                 const Config& config = Config(),
                                 QObject* parent = Q_NULLPTR );

  /**
   * @brief Serializes and sends a Message to the peer.
   * @param message Message to send; only valid once the handshake has completed.
   * @return True if the message was sent successfully, false otherwise.
   */
  bool sendMessage( const Message& message );

  /**
   * @brief Records the peer's identity once a higher-level exchange has established it; the messages buffered while waiting stay held.
   * @param user_id Numeric id of the peer using this connection.
   *
   * **Deliberately not delivering what was held**: whoever reads a held
   * message may answer it at once, through the link it was told of -- so
   * the link is announced first, then deliverHeldMessages(). Until then a
   * message arriving joins the held ones, in order.
   */
  void setReadyForUse( VNumber user_id );

  /** @brief Emits newMessage() for every message held before setReadyForUse(), in arrival order; a no-op before it or with none held. */
  void deliverHeldMessages();

  /**
   * @brief Holds back this side's Identity until discloseIdentity(): set on an accepted link, before its handshake completes.
   *
   * **Deliberately for the acceptor of a link no search opened**: a device
   * always on the air is dialed by anyone in range, and its identity is
   * for those allowed to recognise it -- what the dialer proves decides,
   * so the dialer speaks first.
   */
  void setIdentityWithheld( bool is_withheld ) noexcept;
  [[nodiscard]] inline bool isIdentityWithheld() const noexcept;

  /** @brief Sends the Identity held back by setIdentityWithheld(), now or as soon as the handshake completes; a no-op when none is. */
  void discloseIdentity();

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
   * @brief Advances BluetoothConnectionSocket's own keepalive bookkeeping, then aborts the connection if it has sat handshake-complete but not ready for use for too long.
   *
   * Not a virtual override -- BluetoothConnectionSocket::onTickEvent()
   * isn't virtual -- so this only takes effect when called through a
   * BluetoothConnection (not a plain BluetoothConnectionSocket) pointer or
   * reference, which is always the case for how this class is meant to be
   * used.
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
   * @brief Emitted for a well-formed post-handshake frame whose Message::Type value this build doesn't recognize, now with the identified peer's own userId() attached -- mirrors Connection::newUnsupportedMessageType() exactly, same reasoning.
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

private slots:
  void onMessageReceived( const Message& message );
  void onUnsupportedMessageTypeReceived( qint32 raw_type_value );
  void onHandshakeCompleted();

private:
  /** @brief Announces this side's uuid with its proof. */
  void sendIdentity();
  /** @brief Hands message to Core unless this link has had its share of it (m_messageGate). */
  void deliver( const Message& message );

  QUuid m_localPrivateUuid;
  QUuid m_peerUuid;
  VNumber m_userId{ ID_INVALID };
  bool m_identityAnnounced{ false };
  bool m_isIdentityWithheld{ false };
  QList<Message> m_pendingMessages;
  qint64 m_pendingBytes{ 0 }; /**< The bytes of m_pendingMessages, bounded by the config's pendingBytesBeforeIdentityMax. */
  QElapsedTimer m_handshakeCompletedTimer;
  LinkMessageGate m_messageGate; ///< What this link lets through once only (a second PreferencesExchange is dropped).
};

// Inline Functions
inline VNumber BluetoothConnection::userId() const noexcept { return m_userId; }
inline const QUuid& BluetoothConnection::peerUuid() const noexcept { return m_peerUuid; }
inline bool BluetoothConnection::isReadyForUse() const noexcept { return isHandshakeCompleted() && m_userId != ID_INVALID; }
inline bool BluetoothConnection::isIdentityWithheld() const noexcept { return m_isIdentityWithheld; }

#endif // MM_BLUETOOTHCONNECTION_H
