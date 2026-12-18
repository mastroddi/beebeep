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

#ifndef MM_LEGACYCONNECTION_H
#define MM_LEGACYCONNECTION_H

#include "CoreTypes.h"
#include "LegacyConnectionSocket.h"
#include "LegacyProtocolTranslator.h"
#include "Message.h"

#include <QElapsedTimer>
#include <QList>
#include <QUuid>

#include <memory>

class LegacyFileTransferServer;

/**
 * @class LegacyConnection
 * @brief One connection to an old BeeBEEP 5.x peer, as NetworkManager's legacy side sees it: native Message in and out, plus the identity handshake with Core.
 *
 * The legacy counterpart of Connection: LegacyConnectionSocket underneath,
 * one LegacyProtocolTranslator on top. Once the old HELLO is accepted, the
 * peer's QUuid is derived (peerUuidFromHello()) and identityAnnounced() asks
 * for its VNumber, exactly as Connection does after a native Identity
 * message; until setReadyForUse() answers, native messages meant for Core are
 * buffered.
 *
 * **Deliberately a thin mirror of Connection, not a subclass of it**:
 * Connection is a ConnectionSocket, whose framing, handshake and crypto
 * are the native ones; sharing a base class would put legacy branches in
 * every one of those.
 */
class LegacyConnection : public LegacyConnectionSocket
{
  Q_OBJECT
public:
  /**
   * @param config The local HELLO, password and timing; see LegacyConnectionSocketConfig.
   * @param default_group_uuid BEEP's group uuid (the native default chat), handed to the translator.
   * @param directory The directory every legacy connection shares, handed to the translator; must outlive it.
   * @param file_transfer_server The file transfer engine, for the offers and the transfer commands; null drops every attachment.
   * @param parent The QObject owner; the connection is deleted with it.
   */
  LegacyConnection( const Config& config, const QUuid& default_group_uuid, LegacyDirectory& directory, LegacyFileTransferServer* file_transfer_server = nullptr, QObject* parent = nullptr );

  /**
   * @brief Derives the peer's QUuid from its HELLO.
   *
   * LegacyDirectory::userUuid() on the HELLO's account, domain and user
   * hash: the same function a group member record goes through, so a user
   * met directly and a user listed by another old peer get the same uuid.
   * @return A null QUuid when the HELLO carries neither an account nor a hash.
   */
  [[nodiscard]] static QUuid peerUuidFromHello( const LegacyHello& hello );

  using LegacyConnectionSocket::sendMessage;

  /**
   * @brief Translates message for the peer and sends it; anything the old generation has no counterpart for is answered or dropped by the translator.
   *
   * A FileTransferRequest and a Pause/Resume/Cancel FileTransferControl never
   * reach the translator: they are commands for the file transfer engine,
   * which runs the old file port on Core's behalf. A Reject goes to the peer
   * as the old `Refused` offer, then the engine forgets the offer.
   */
  bool sendMessage( const Message& message );

  /** @brief Assigns the peer's VNumber and flushes whatever was buffered for Core meanwhile. */
  void setReadyForUse( VNumber user_id );

  [[nodiscard]] inline VNumber userId() const noexcept { return m_userId; }
  [[nodiscard]] inline const QUuid& peerUuid() const noexcept { return m_peerUuid; }
  [[nodiscard]] inline bool isReadyForUse() const noexcept { return isHandshakeCompleted() && m_userId != ID_INVALID; }

  /** @brief What the peer last declared of its circles, as Core saved it, for a dial to a saved address: judges an abort right after our HELLO. */
  inline void setPeerCirclesLastDeclared( const CircleList& circles ) { m_peerCirclesLastDeclared = circles; }
  [[nodiscard]] inline const CircleList& peerCirclesLastDeclared() const noexcept { return m_peerCirclesLastDeclared; }

  /** @return True once the TCP connection itself was established, whatever happened to the handshake after. */
  [[nodiscard]] inline bool reachedPeer() const noexcept { return m_reachedPeer || isServerSocket(); }

  /** @brief LegacyConnectionSocket's tick, plus the identity wait timeout. */
  void onTickEvent();

signals:
  /** @brief A native message on behalf of the peer, once ready for use. */
  void newMessage( VNumber user_id, const Message& message );

  /** @brief The HELLO was accepted and the peer's uuid derived; answer with setReadyForUse(). */
  void identityAnnounced( const QUuid& peer_uuid );

private slots:
  void onPeerHelloAccepted( const LegacyHello& peer_hello );
  void onLegacyMessageReceived( const LegacyMessage& message );
  /** @brief Delivers what the PONG just counted proves read: see m_awaitingPong. */
  void onPongReceived();

private:
  void deliver( const LegacyProtocolTranslator::Output& output );

  QUuid m_defaultGroupUuid;
  LegacyDirectory& m_directory;
  LegacyFileTransferServer* mp_fileTransferServer;
  std::unique_ptr<LegacyProtocolTranslator> mp_translator;
  QUuid m_peerUuid;
  VNumber m_userId{ ID_INVALID };
  bool m_reachedPeer{ false };
  CircleList m_peerCirclesLastDeclared;
  QList<Message> m_pendingMessages;
  /**
   * The old ids of our chat lines written to a peer without BEE-RECV, by
   * the number of the PING written right after them: the PONG that brings
   * pongsReceived() to that number proves the peer read them. **Deliberately
   * nothing else marks them Delivered**: the link going first leaves them
   * Sent, never sent again.
   */
  QList<std::pair<quint64, QList<quint64>>> m_awaitingPong;
  QElapsedTimer m_handshakeCompletedTimer;
};

#endif // MM_LEGACYCONNECTION_H
