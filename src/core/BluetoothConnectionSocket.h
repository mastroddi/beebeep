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

#ifndef MM_BLUETOOTHCONNECTIONSOCKET_H
#define MM_BLUETOOTHCONNECTIONSOCKET_H

#include "LinkFrameSeal.h"
#include "BluetoothConnectionSocketConfig.h"
#include "HandshakeFrame.h"
#include "HelloPayload.h"
#include "NoiseHandshake.h"
#include "BluetoothLinkInterface.h"
#include "KeepaliveClock.h"
#include "LinkByeReason.h"
#include "LinkSendQueue.h"
#include "Message.h"

#include <QDateTime>
#include <QObject>

#include <memory>

class LinkStaticKeyInterface;
class SecurityManager;

/**
 * @class BluetoothConnectionSocket
 * @brief One BLE GATT link's framing, handshake, and crypto -- the Bluetooth sibling of ConnectionSocket, standalone rather than inherited.
 *
 * ConnectionSocket is a QTcpSocket subclass, so this class cannot share
 * that base. It keeps the same length-prefixed framing, the Identity
 * step after the handshake and every transport-agnostic piece
 * (Message::toByteArray()/fromByteArray(), LinkFrameSeal, HelloSeal,
 * negotiatePolicyAxis()), but **its handshake is its own: Noise**
 * (NoiseHandshake). IK when the dialer was given the acceptor's pinned key
 * (Config::peerStaticKey, a contact), XX otherwise (a search): no static
 * key ever travels in clear, IK answers nobody but the holder of the key
 * it was sealed to, and an acceptor answers XX only while it searches
 * (Config::answersStrangers). Each handshake message is a Hello whose
 * data is a HandshakeFrame, its payload a BluetoothHelloPayload,
 * sealed whole by the network password's HelloSeal when there is one.
 * The TCP handshake (LinkHandshake) runs the same NoiseHandshake, XX only, under its own prologue.
 *
 * The one real structural difference from ConnectionSocket: byte I/O is
 * injected (BluetoothLinkInterface), not inherited from a socket base class,
 * since a GATT link has no QIODevice-shaped continuous byte stream to run
 * QDataStream::startTransaction() against directly. Outgoing frames are
 * chunked into BluetoothLinkInterface::writeChunk() calls; incoming chunks arrive
 * via the public feedIncomingChunk(), accumulated into an internal buffer
 * and parsed with the exact same length-prefix format once enough bytes
 * exist for a complete frame. **Each chunk starts with a one-byte sequence
 * number**, per direction, from 0 at the link's first chunk: a chunk the
 * air loses shows at the next one, where the length prefix alone would
 * read the bytes after it as the next frame's length.
 *
 * Unlike ConnectionSocket, there is no connectToNetworkAddress()/initSocket()
 * pair to reset and reuse one instance across several connections: one
 * instance backs exactly one already-established GATT link for its whole
 * lifetime, constructed only once that link exists. The side that dialed
 * out (BluetoothDiscoverer's central role) calls startHandshake() once its
 * link is ready, mirroring ConnectionSocket's own QAbstractSocket::connected
 * -> sendHello() wiring; the accepting side (BluetoothAdvertiser's
 * peripheral role) never calls it, and answers lazily from inside
 * processHandshakeFrame() instead, exactly like ConnectionSocket's inbound role
 * already does. **The roles of the handshake are whoever called
 * startHandshake(), not the GATT roles**: on a link the central keeps for
 * the mesh the peripheral may start one too, and the central answers it
 * the same lazy way. When both start at once, the central's opening wins
 * (setYieldsOnCrossing()).
 */
class BluetoothConnectionSocket : public QObject
{
  Q_OBJECT

public:
  using Config = BluetoothConnectionSocketConfig;

  /**
   * @brief Constructs the socket, bound to an already-established GATT link for its entire lifetime.
   * @param security_manager Shared crypto engine, same instance TCP connections use. Not owned; must outlive this instance.
   * @param static_key This installation's static key, proven to the peer by the Noise handshake. Not owned; must outlive this instance.
   * @param link Where outgoing chunks are actually written. Not owned; must outlive this instance.
   * @param config Per-connection policy; defaults to encryption and compression both desired, no network password.
   * @param parent Optional QObject parent.
   */
  explicit BluetoothConnectionSocket( SecurityManager& security_manager,
                                       const LinkStaticKeyInterface& static_key,
                                       BluetoothLinkInterface& link,
                                       const Config& config = Config(),
                                       QObject* parent = Q_NULLPTR );

  /**
   * @brief Sends this side's HELLO, acting as the handshake initiator.
   *
   * Usually the central role (the side that dialed out); the peripheral
   * calls it too on a link the central keeps for the mesh. The other side
   * answers lazily from inside processHandshakeFrame(). See class comment. Calling
   * it is also what makes this side the dialer of the key agreement
   * (isServerSocket()) and marks its Hello as the opening one.
   */
  void startHandshake();

  /**
   * @brief Makes this side answer the peer's Hello when both open the handshake on one link at once: set on a connection the peripheral starts.
   *
   * Only the central of a link starts it in the usual case; the peripheral
   * may start one too, on a link the central keeps for the mesh. Should
   * both Hellos cross, the one set to yield (the peripheral) becomes the
   * acceptor, and the other stays the dialer.
   */
  inline void setYieldsOnCrossing( bool yields ) noexcept;

  /**
   * @brief Raises the bytes per write the frames are split into to chunk_size; a smaller value leaves it as it is.
   *
   * **Deliberately only up**: the link's MTU exchange ends once and only
   * grows the room, and a write sized for the old MTU still fits. A frame
   * is split whole when it is sent, so the new size applies from the next
   * frame on.
   */
  void raiseMaxChunkSize( int chunk_size ) noexcept;

  /**
   * @brief Reports whether this side accepted the link (the peripheral role) rather than dialed it -- ConnectionSocket::isServerSocket()'s counterpart.
   * @return False once startHandshake() was called, true otherwise.
   */
  [[nodiscard]] inline bool isServerSocket() const noexcept;

  /**
   * @brief Feeds a chunk of raw bytes that arrived on the real GATT link.
   *
   * Accumulates into an internal buffer and parses out as many complete,
   * length-prefixed frames as are available, in order -- the Bluetooth
   * counterpart of ConnectionSocket::onReadyRead(), operating on an
   * externally-fed buffer instead of reading a QIODevice directly.
   *
   * @param chunk Raw bytes exactly as they arrived off the GATT link: the sequence number, then the frame's bytes.
   */
  void feedIncomingChunk( const QByteArray& chunk );

  /** @brief Whether chunk carries a sequence number other than a connection's first: on a link with no connection, what one that ended had on the air. */
  [[nodiscard]] static bool isLateChunk( const QByteArray& chunk ) noexcept;

  /**
   * @brief Optionally compresses and encrypts an already-serialized payload, then sends it to the peer.
   * @param payload Already-serialized bytes to send; only valid once the handshake has completed.
   * @return True if every resulting chunk was written successfully.
   */
  bool sendData( const QByteArray& payload );

  /**
   * @brief Sends a graceful close notice carrying the reason's code, then marks the connection aborted.
   * @param reason Why: the peer says it in its own language (LinkByeReason).
   * @param text Optional: something more than the code, for the peer's logs (packLinkBye()).
   */
  void sendBye( LinkByeReason reason, const QString& text = QString() );

  /**
   * @brief Discards handshake and session state, marking this connection aborted.
   *
   * Unlike ConnectionSocket, there is no real socket to close here --
   * tearing down the actual GATT link is the owner's responsibility,
   * triggered by observing abortRequest()/byeReceived().
   */
  void abortConnection();

  /**
   * @brief Writes the frames waiting, the most urgent first, while the link takes them (BluetoothLinkInterface::takesFrames()); its owner calls it when the link says it does again.
   *
   * Nothing ever waits on a link that takes everything, as every one but an Android peripheral's.
   */
  void pumpSendQueue();

  /**
   * @brief Reports whether the Hello handshake has completed and a session key is active.
   * @return True once sendMessage()/incoming messages are usable.
   */
  [[nodiscard]] inline bool isHandshakeCompleted() const noexcept;

  /** @brief True once this connection is on its way out (a Bye sent, an abort): nothing more is sent or read on it. */
  [[nodiscard]] inline bool isAborted() const noexcept;

  /**
   * @brief Reports the negotiated encryption state for this connection.
   * @return True if messages on this connection are encrypted; only meaningful after the handshake.
   */
  [[nodiscard]] inline bool isEncrypted() const noexcept;

  /**
   * @brief Whether the connection ended because the incoming bytes no longer start at a frame boundary.
   *
   * A length past the limit or a frame failing authentication: a chunk was
   * lost on the air, so whatever follows on the link is the middle of a
   * frame. Meaningful once abortRequest() was emitted; a refusal on a whole
   * frame (a Hello that does not open, a policy) leaves it false.
   */
  [[nodiscard]] inline bool hasLostFraming() const noexcept;

  /** @brief The chunks written on the link since this connection began: a lost one shows as fewer received on the other side. */
  [[nodiscard]] inline quint64 chunksWritten() const noexcept;
  /** @brief The chunks received from the link since this connection began. */
  [[nodiscard]] inline quint64 chunksReceived() const noexcept;

  /**
   * @brief Reports the negotiated compression state for this connection.
   * @return True if messages on this connection are compressed; only meaningful after the handshake.
   */
  [[nodiscard]] inline bool isCompressed() const noexcept;

  /** @brief The peer's static X25519 public key, from its Hello, once the handshake completed -- see ConnectionSocket::peerStaticKey(). */
  [[nodiscard]] inline const QByteArray& peerStaticKey() const noexcept;
  /** @brief Whether the handshake completed was the peer's own XX, answered by this side: somebody who did not know whom it dialed. */
  [[nodiscard]] inline bool hasAnsweredXx() const noexcept;

  /** @brief The run id the peer's Hello carried, empty from a build before it -- see ConnectionSocket::peerRunId(). */
  [[nodiscard]] inline const QByteArray& peerRunId() const noexcept;

  /**
   * @brief Returns the timestamp of the latest observed link activity (a fed chunk or a substantive outgoing write).
   * @return Const reference to the last activity QDateTime.
   */
  [[nodiscard]] inline QDateTime latestActivityDateTime() const noexcept;

  /**
   * @brief Computes how long this connection has been idle.
   * @return Milliseconds since the last observed activity, or 0 if never active or aborted.
   */
  [[nodiscard]] int activityIdleMsecs() const;

  /**
   * @brief Advances the connection's tick-driven bookkeeping: periodic ping requests and the dead-connection check.
   *
   * Meant to be driven by an external periodic ticker shared across many
   * connections, rather than an independent QTimer per link.
   */
  void onTickEvent();

signals:
  /**
   * @brief Emitted for every successfully decoded application Message once the handshake has completed.
   * @param message Decoded Message.
   */
  void messageReceived( const Message& message );

  /**
   * @brief Emitted for a well-formed post-handshake frame whose Message::Type value this build doesn't recognize (Message::DecodeError::TypeOutOfRange) -- mirrors ConnectionSocket::unsupportedMessageTypeReceived() exactly, same reasoning.
   * @param raw_type_value The unrecognized type value actually read from the wire.
   */
  void unsupportedMessageTypeReceived( qint32 raw_type_value );

  /** @brief Emitted once when a message this peer owed an answer to, and then a Ping, have both gone unanswered for probeSilenceMsecs -- see ConnectionSocket::peerNotResponding(). */
  void peerNotResponding();

  /** @brief Emitted once when a peer that had been reported not responding says anything at all. */
  void peerRespondingAgain();

  /**
   * @brief Emitted once the Hello handshake completes and the session key is ready for use.
   */
  void handshakeCompleted();

  /**
   * @brief Emitted when the peer sent a Bye message, before or after the handshake.
   * @param reason The code the peer gave; Unspecified when it gave none this build knows.
   * @param text The text the peer gave beside it, cleaned; empty for none.
   */
  void byeReceived( LinkByeReason reason, const QString& text );

  /**
   * @brief Emitted when this connection should be aborted by its owner (protocol error, handshake failure, ...).
   *
   * The owner is expected to tear down the real GATT link in response --
   * this class has no socket of its own to close.
   */
  void abortRequest();

protected:
  /** @brief This end's role in the Hello's seal: the dialer once startHandshake() was called (the central), the acceptor otherwise. */
  [[nodiscard]] inline HelloSeal::Role localSealRole() const noexcept;

  bool sendFrame( const QByteArray& payload );

  /**
   * @brief The second half of sendData(): bytes already packed for this link (LinkFrameSeal::pack()) written now, or in their turn on a link that has no room (pumpSendQueue()).
   * @param packed The packed frame: on a compressed link it begins with its encoding byte.
   * @param frame_type The plaintext's type, for the keepalive (Message::expectsAnAnswer()).
   * @return True if every resulting chunk was written, or the frame waits.
   */
  bool sendPacked( const QByteArray& packed, Message::Type frame_type );
  void handleFrame( const QByteArray& frame );
  void processHandshakeFrame( const Message& hello, const QByteArray& hello_bytes );
  /** @brief Writes this side's next handshake message, payload inside: framed, its header hashed, sealed when there is a password. False after asking for the abort. */
  bool sendHandshakeMessage( const QByteArray& payload );
  /** @brief Both intents are in: false (a Bye sent) when the policies cannot meet. */
  bool negotiate( const HelloIntent& peer_intent );
  /** @brief Split, the frame seal started, the peer's keys taken: the handshake is complete. */
  void completeHandshake();
  /** @brief The Message frame's bytes before its data: bound into the handshake hash, so a header no field of which a reader uses is still nobody's to change. */
  [[nodiscard]] static QByteArray headerOf( const QByteArray& frame, const QByteArray& data );
  [[nodiscard]] QByteArray prologue( NoisePattern pattern ) const;
  void sendPing();
  bool checkPongTimeout();

  /** @brief On an encrypted link, a frame begun that got no byte for Config::stalledFrameMsecs: a Bye and abortRequest(), returning true. */
  bool checkStalledFrame();
  void scheduleClose();

  /**
   * @brief Returns the policy/tuning knobs this instance was constructed with, for subclasses that need to read (not change) them.
   */
  [[nodiscard]] inline const Config& config() const noexcept;

  /** @brief The key this link's Identity proofs are made and checked with -- see ConnectionSocket::linkConfirmationKey(). */
  [[nodiscard]] inline const QByteArray& linkConfirmationKey() const noexcept;

private slots:
  void drainBuffered();

private:
  /** @brief Encrypts a packed frame with this link's own key and counter, and writes its chunks. */
  bool writePacked( const QByteArray& packed, Message::Type frame_type );
  /**
   * @brief Answers a chunk whose sequence number is not the one due: it closes the connection unless it is a clear link after the handshake.
   * @param sequence The number the chunk carried.
   * @param expected The number that was due.
   * @return True when the chunk is read on.
   */
  bool handleSequenceGap( quint8 sequence, quint8 expected );

  SecurityManager& m_securityManager;
  const LinkStaticKeyInterface& m_staticKey;
  BluetoothLinkInterface& m_link;
  Config m_config;

  std::unique_ptr<NoiseHandshake> mp_handshake; /**< The handshake under way; gone once complete or failed. */
  QByteArray m_linkConfirmationKey; /**< See linkConfirmationKey(). */
  HelloIntent m_peerIntent;          /**< What the peer's handshake payload asked. */
  LinkFrameSeal m_frameSeal; /**< Every frame after the handshake, sealed and opened (both direction keys and counters live there). */
  QByteArray m_peerStaticKey; /**< See peerStaticKey(). */
  bool m_hasAnsweredXx{ false }; /**< See hasAnsweredXx(). */
  QByteArray m_peerRunId;     /**< See peerRunId(). */
  LinkSendQueue m_sendQueue; /**< Packed frames, not yet sealed, waiting for a link that has no room; empty on every other. */
  QByteArray m_incomingBuffer;
  quint64 m_chunksWritten{ 0 };
  quint64 m_chunksReceived{ 0 };
  quint8 m_nextOutgoingSequence{ 0 }; /**< The number the next chunk written carries. */
  quint8 m_nextIncomingSequence{ 0 }; /**< The number the next chunk received must carry. */
  qint64 m_discardBytesRemaining{ 0 }; /**< Bytes of an oversized frame still to drop from m_incomingBuffer -- see drainBuffered() and FrameLimits. */

  bool m_isDialer{ false }; /**< See isServerSocket(). */
  bool m_yieldsOnCrossing{ false }; /**< See setYieldsOnCrossing(). */
  bool m_isHelloSent{ false }; /**< This side's first handshake message is out. */
  bool m_isPeerSealOpened{ false }; /**< A frame of the peer's opened under our Hello seal: it holds the password, and our Bye may be sealed for it (sendBye()). */
  bool m_isHandshakeCompleted{ false };
  bool m_isEncrypted{ true };
  bool m_isCompressed{ true };
  bool m_hasWarnedUnpack{ false }; /**< A frame that did not unpack was warned about: the next ones are debug lines. */
  bool m_hasWarnedUndecodable{ false }; /**< A frame that did not decode (malformed, or below the oldest readable format) was warned about: the next ones are debug lines. */
  bool m_isAborted{ false };
  bool m_hasLostFraming{ false }; /**< See hasLostFraming(). */
  /**
   * When the peer was last heard from, and the probe state built on
   * it -- the same clock ConnectionSocket keeps, so the two transports
   * cannot drift apart on what "silent" means. See KeepaliveClock.
   */
  KeepaliveClock m_keepaliveClock;

  QElapsedTimer m_lastChunkTimer; /**< Started at every chunk received: how long a frame begun has waited for its next byte (checkStalledFrame()). */
  QElapsedTimer m_heldTimer; /**< Since the last tick that found the link with no room: our own writes were still here until then. Invalid before any. */
  QElapsedTimer m_pingSentTimer; /**< Started by the Ping that went out; rate-limits the retries, monotonically. */
};

// Inline Functions
inline bool BluetoothConnectionSocket::isHandshakeCompleted() const noexcept { return m_isHandshakeCompleted; }
inline bool BluetoothConnectionSocket::isAborted() const noexcept { return m_isAborted; }
inline bool BluetoothConnectionSocket::isEncrypted() const noexcept { return m_isEncrypted; }
inline bool BluetoothConnectionSocket::hasLostFraming() const noexcept { return m_hasLostFraming; }
inline quint64 BluetoothConnectionSocket::chunksWritten() const noexcept { return m_chunksWritten; }
inline quint64 BluetoothConnectionSocket::chunksReceived() const noexcept { return m_chunksReceived; }
inline bool BluetoothConnectionSocket::isCompressed() const noexcept { return m_isCompressed; }
inline bool BluetoothConnectionSocket::isServerSocket() const noexcept { return !m_isDialer; }
inline void BluetoothConnectionSocket::setYieldsOnCrossing( bool yields ) noexcept { m_yieldsOnCrossing = yields; }
inline HelloSeal::Role BluetoothConnectionSocket::localSealRole() const noexcept { return m_isDialer ? HelloSeal::Role::Dialer : HelloSeal::Role::Acceptor; }
inline const QByteArray& BluetoothConnectionSocket::peerStaticKey() const noexcept { return m_peerStaticKey; }
inline bool BluetoothConnectionSocket::hasAnsweredXx() const noexcept { return m_hasAnsweredXx; }
inline const QByteArray& BluetoothConnectionSocket::peerRunId() const noexcept { return m_peerRunId; }
inline const QByteArray& BluetoothConnectionSocket::linkConfirmationKey() const noexcept { return m_linkConfirmationKey; }
inline QDateTime BluetoothConnectionSocket::latestActivityDateTime() const noexcept { return m_keepaliveClock.latestActivityDateTime(); }
inline const BluetoothConnectionSocket::Config& BluetoothConnectionSocket::config() const noexcept { return m_config; }

#endif // MM_BLUETOOTHCONNECTIONSOCKET_H
