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

#ifndef MM_LEGACYCONNECTIONSOCKET_H
#define MM_LEGACYCONNECTIONSOCKET_H

#include "LegacyCipher.h"
#include "LegacyConnectionSocketConfig.h"
#include "LegacyHello.h"
#include "LegacyKeyExchange.h"
#include "LegacyMessage.h"
#include "NetworkAddress.h"

#include <QDateTime>
#include <QTcpSocket>

#include <memory>

/**
 * @class LegacyConnectionSocket
 * @brief One TCP connection to an old BeeBEEP 5.x peer: the old framing, the HELLO pair, the ECDH session key and keepalive.
 *
 * The legacy counterpart of ConnectionSocket, ported from the old
 * `ConnectionSocket` (`readBlock`, `serializeData`, `sendQuestionHello`,
 * `sendAnswerHello`, `checkHelloMessage`, `createCipherKey`) and the
 * ping/pong half of the old `Connection`. The same class plays both roles:
 * connectToNetworkAddress() dials and sends the question HELLO on connect,
 * initSocket() adopts an accepted descriptor and answers the peer's HELLO.
 *
 * Handshake: both HELLOs travel with a 16-bit outer length and are
 * encrypted with LegacyCipher's all-zero handshake key. The peer's HELLO
 * is refused -- abortRequest(), nothing sent back, since the old protocol
 * has no refusal message -- when it is not a well-formed HELLO, announces
 * a protocol below 90 or of 100 and up (another bridge, which must be
 * reached natively), disables encryption, carries a network password
 * hash that does not match, carries workgroups our circles do not accept
 * (isRefusedOutOfSight()), or a public key that yields no shared key. On
 * success the session cipher is installed from the ECDH shared key, every
 * later frame on both sides uses a 32-bit outer length, and
 * handshakeCompleted() carries the peer's HELLO.
 *
 * **Deliberately not permissive about framing**: a frame whose two length
 * prefixes disagree, or whose payload exceeds maxFrameBytes, aborts the
 * connection. Unlike a bad payload, a bad length leaves no way to find the
 * next frame boundary. Everything past the framing follows the project
 * rule instead: an undecodable or unknown message after the handshake is
 * logged and dropped, and the connection stays open.
 *
 * Keepalive follows ConnectionSocket's single-clock design: BEE-PING and
 * BEE-PONG are handled here and never surfaced, a ping never counts as
 * activity, and pongTimeoutMsecs of real silence ends the connection.
 *
 * **No compression, ever**: the bridge never sets the HELLO's Compressed
 * flag, and the old side only compresses when both flags are set.
 *
 * **Raw-frame mode** (enterRawFrameMode(), for the old file transfer): the
 * same handshake and cipher, but after it every frame is a bare byte
 * string -- a file chunk or a confirmation -- never a message. Frames arrive
 * as rawFrameReceived() and leave through sendRawFrame(); no ping is ever
 * sent and no pong timeout applies, because the old client's file socket
 * never pings and its `checkUploading()` would fail the transfer on one. The
 * owner runs its own idle check instead, as the old `FileTransferPeer` does.
 */
class LegacyConnectionSocket : public QTcpSocket
{
  Q_OBJECT
public:
  using Config = LegacyConnectionSocketConfig;

  /** @brief What sniffInboundHandshake() concluded from the first bytes of an inbound connection. */
  enum class SniffResult
  {
    NeedMoreBytes,
    Legacy,
    NotLegacy
  };

  /** Bytes sniffInboundHandshake() needs to decide: both length prefixes plus one cipher block. */
  static constexpr int c_sniffBytes = 2 + 4 + LegacyCipher::c_blockSize;

  /**
   * @brief Tells an old peer's question HELLO apart from anything else from its first bytes.
   *
   * Legacy when the first two bytes are a 16-bit length equal to the next
   * 32-bit length plus 4, and the first payload block decrypts, with the
   * handshake key, to "BEE-CIAO" followed by U+2029. A native frame
   * shorter than 65536 bytes never passes the first test: its 32-bit
   * length starts with two zero bytes, and a 16-bit length of 0 can never
   * equal anything plus 4.
   * @param first_bytes Bytes peeked, not read, from the socket.
   * @return NeedMoreBytes until c_sniffBytes are available, unless the length test already failed.
   */
  [[nodiscard]] static SniffResult sniffInboundHandshake( const QByteArray& first_bytes );

  explicit LegacyConnectionSocket( const Config& config, QObject* parent = nullptr );

  /** @brief Dials network_address and sends the question HELLO once connected. */
  void connectToNetworkAddress( const NetworkAddress& network_address );

  /**
   * @brief Before connectToNetworkAddress(): the peer is known to be a pre-native BeeBEEP 6, so our HELLO, spoken
   * first, announces the 5.x protocol it admits (LegacyCodec::c_preNativeAnswerProtocolVersion).
   *
   * **Deliberately told, never guessed**: a dial has no HELLO of the peer's to judge by, so the one who knows (the
   * chat connection that met it) says so.
   */
  inline void setPeerKnownPreNative() noexcept { m_isPeerPreNative = true; }

  /** @brief Adopts an already-accepted inbound connection and waits for the peer's HELLO. */
  void initSocket( qintptr socket_descriptor );

  /**
   * @brief Encodes, encrypts and frames message for the peer.
   * @return False before the handshake completes, after an abort, for a message LegacyCodec cannot encode, or on a write error.
   */
  bool sendMessage( const LegacyMessage& message );

  /**
   * @brief Switches this connection to raw frames for good (see the class comment); only after the handshake.
   * @return False, and nothing changes, before the handshake completes or after an abort.
   */
  bool enterRawFrameMode();

  [[nodiscard]] inline bool isRawFrameMode() const noexcept { return m_isRawFrameMode; }

  /**
   * @brief Encrypts and frames payload as it is, with no encoding.
   *
   * A payload that is not a multiple of LegacyCipher::c_blockSize goes out
   * with its tail in clear, exactly as the old side sends the last chunk
   * of a file (the cipher passes a partial block through).
   * @return False outside raw-frame mode, for an empty payload, or on a write error.
   */
  bool sendRawFrame( const QByteArray& payload );

  /** @brief Drains and processes buffered incoming data, then flushes pending writes. */
  void flushAll();

  /** @brief Gracefully closes the connection, discarding key material. */
  void closeConnection();

  /** @brief Immediately aborts the connection, discarding key material. */
  void abortConnection();

  [[nodiscard]] inline bool isServerSocket() const noexcept { return m_isServerSocket; }
  [[nodiscard]] inline bool isHandshakeCompleted() const noexcept { return m_isHandshakeCompleted; }

  /**
   * @return The peer's address. For an inbound connection the port becomes the peer's listener port once its HELLO is accepted.
   */
  [[nodiscard]] inline const NetworkAddress& networkAddress() const noexcept { return m_networkAddress; }

  /** @return The peer's HELLO once the handshake completed, a default LegacyHello before. */
  [[nodiscard]] inline const LegacyHello& peerHello() const noexcept { return m_peerHello; }

  /** @return True once the peer's HELLO was refused because our circles do not accept its workgroups -- out of sight, not a failure. */
  [[nodiscard]] inline bool isRefusedOutOfSight() const noexcept { return m_isRefusedOutOfSight; }

  /** @return True once the peer's HELLO, a 5.x's in every other respect, was refused because it carries another network password's hash. */
  [[nodiscard]] inline bool isRefusedForPassword() const noexcept { return m_isRefusedForPassword; }

  /** @return True once the peer's HELLO showed a pre-native BeeBEEP 6 (LegacyCodec::isPreNativeNewGeneration()), admitted as a 5.x. */
  [[nodiscard]] inline bool isPeerPreNative() const noexcept { return m_isPeerPreNative; }

  /**
   * @brief Whether the peer ever sent a byte: read already, or waiting in the socket's buffer.
   *
   * **Deliberately any byte, not a frame**: a BeeBEEP 6 answers an old HELLO with its own Bye before it closes, so
   * a dial closed with nothing at all met no new client -- most likely a 5.x quitting in that second.
   */
  [[nodiscard]] inline bool receivedAnyByte() const { return m_receivedAnyByte || bytesAvailable() > 0; }

  /** @return Milliseconds since the last real activity, or 0 if none yet or aborted. */
  [[nodiscard]] int activityIdleMsecs() const;

  /** @brief Advances handshake timeout and keepalive; driven by the owner's shared tick. */
  void onTickEvent();

signals:
  /** @brief The HELLO pair is done and the session cipher is installed; peer_hello is the peer's HELLO. */
  void handshakeCompleted( const LegacyHello& peer_hello );

  /** @brief A decoded message after the handshake, never a BEE-PING or BEE-PONG; never emitted in raw-frame mode. */
  void messageReceived( const LegacyMessage& message );

  /** @brief A decrypted frame in raw-frame mode, as the peer sent it. */
  void rawFrameReceived( const QByteArray& payload );

  /** @brief The owner should abort this connection: refused handshake, broken framing, timeout or I/O error. */
  void abortRequest();

protected:
  /** @brief The configuration this instance was constructed with, for subclasses that need to read it. */
  [[nodiscard]] inline const Config& config() const noexcept { return m_config; }

protected slots:
  /** @brief LowDelayOption and KeepAliveOption, once the socket exists (on connected(), after setSocketDescriptor()): Qt drops an option set before -- ConnectionSocket::applySocketOptions(). */
  void applySocketOptions();
  void onReadyRead();
  /**
   * @brief Sends our HELLO: first where we dialed (peer_hello null), as the answer where the peer dialed us.
   * @param peer_hello The HELLO the peer sent first, where it dialed us; the workgroups we name come from it
   *        (workgroupsToName()).
   */
  void sendHello( const LegacyHello* peer_hello );
  void onBytesWritten( qint64 bytes_written );

private:
  /**
   * @brief The workgroups our HELLO names: the one place that decides them.
   *
   * Where circles count from this link's end (a Private network), all of ours. Where they do not, none -- **except
   * to a 5.x that dialed us**: it spoke first, so our answer names the workgroups its own HELLO named that are also
   * ours, as we spell them. That is all its AcceptConnectionsOnlyFromWorkgroups check needs to keep the link, and
   * it tells the 5.x nothing it did not say first: a circle's name keys the Announce's circle tokens, so one never
   * goes to whoever merely dials. **Deliberately not to a 5.x we dialed**: we speak first, knowing nothing of its
   * workgroups.
   * @param ours Our circles.
   * @param circles_count Whether circles count from this link's own end.
   * @param peer_hello The HELLO the peer sent first, where it dialed us; null where we dialed.
   */
  /** @brief Whether circles count from this link's own end (LegacyConnectionSocketConfig::circlesCountFrom; none set: they do). */
  [[nodiscard]] bool circlesCount() const;

  [[nodiscard]] static QString workgroupsToName( const CircleList& ours, bool circles_count, const LegacyHello* peer_hello );

  /** @brief Outcome of trying to take one frame off the socket. */
  enum class FrameRead
  {
    NeedMoreBytes,
    Frame,
    Malformed
  };

  [[nodiscard]] FrameRead readFrame( QByteArray& payload );
  [[nodiscard]] bool writeFrame( const QByteArray& payload );
  void handleFrame( const QByteArray& payload );
  void processHello( const QByteArray& payload );
  /** @brief Aborts the handshake; logs why unless logged is false (a refusal its owner says, once). */
  void refuse( const char* reason, bool logged = true );
  bool sendControl( LegacyMessage::Type type, quint64 id );
  void sendPing();
  [[nodiscard]] bool checkHandshakeTimeout();
  [[nodiscard]] bool checkPongTimeout();

  Config m_config;
  NetworkAddress m_networkAddress;
  LegacyKeyExchange m_keys;
  LegacyCipher m_handshakeCipher;
  std::unique_ptr<LegacyCipher> mp_sessionCipher;
  LegacyHello m_peerHello;

  bool m_isServerSocket{ false };
  bool m_isHelloSent{ false };
  bool m_isHandshakeCompleted{ false };
  bool m_isAborted{ false };
  bool m_isRefusedOutOfSight{ false };
  bool m_isRefusedForPassword{ false };
  bool m_isPeerPreNative{ false }; /**< The peer is a pre-native BeeBEEP 6, admitted as a 5.x: LegacyCodec::isPreNativeNewGeneration(). */
  bool m_receivedAnyByte{ false };
  bool m_isRawFrameMode{ false };
  bool m_suppressActivityOnNextWrite{ false }; /**< Set just before writing a ping, so onBytesWritten() does not count it as activity. */
  QDateTime m_lastPingSentDateTime;            /**< Rate-limits ping retries only. */
  QDateTime m_latestActivityDateTime;
  int m_tickCounter{ 0 };
};

#endif // MM_LEGACYCONNECTIONSOCKET_H
