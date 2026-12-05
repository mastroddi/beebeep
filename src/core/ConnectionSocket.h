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

#ifndef MM_CONNECTIONSOCKET_H
#define MM_CONNECTIONSOCKET_H

#include "LinkFrameSeal.h"
#include "ConnectionSocketConfig.h"
#include "LinkHandshake.h"
#include "KeepaliveClock.h"
#include "KeepaliveSchedule.h"
#include "LinkByeReason.h"
#include "LinkSendQueue.h"
#include "Message.h"
#include "NetworkAddress.h"
#include "SmartSendClass.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QTcpSocket>

#include <memory>
#include <optional>

class LinkStaticKeyInterface;
class NetworkStats;
class SecurityManager;

/**
 * @class ConnectionSocket
 * @brief Single P2P connection to one peer: TCP transport, handshake, and Message framing.
 *
 * Handles both roles of a connection with the same class: the outbound/client
 * side (connectToNetworkAddress()) and the inbound/server side (initSocket(),
 * used from a QTcpServer::incomingConnection() handler). Each instance backs
 * exactly one TCP connection and negotiates its own session key.
 *
 * Handshake: Noise XX in three Message::Type::Hello frames (LinkHandshake):
 * the dialer's ephemeral key, the acceptor's answer with its static key
 * (LinkStaticKeyInterface) encrypted, then the dialer's static key
 * encrypted -- no static key in clear, and the dialer's only after the
 * acceptor proved its own. Beside the keys each side states its
 * EncryptionPolicy/CompressionPolicy stance (LinkHelloPayload). Optional stances negotiate as a
 * logical AND, falling back to the disabled state without failing the
 * handshake; a Required or Forbidden stance can instead reject the connection
 * outright if the peer's stance is incompatible (see EncryptionPolicy). If
 * a network password is configured, the Hello exchange itself is sealed
 * with its key (Config::helloSeal, HelloSeal: one HKDF and one AES-GCM per
 * frame, no key derivation from the password here); otherwise it travels
 * in the clear, since no session key exists yet at that point.
 *
 * Once the handshake completes, every Message is compressed (if negotiated),
 * then encrypted (if negotiated) with the per-connection session key, framed
 * with a length prefix, and written to the socket. Compression always happens
 * before encryption, never after: encrypted data is high entropy and does not
 * compress, and compressing ciphertext-adjacent plaintext after encryption
 * would not be meaningful; compressing before encrypting is standard practice,
 * with the known caveat that ciphertext length can leak information about
 * compressible plaintext structure to an active network observer.
 *
 * Keepalive: a single clock, activityIdleMsecs(), drives everything --
 * deliberately not reset by sending a Ping itself (only real incoming data,
 * or a substantive outgoing message, counts as activity; see
 * onBytesWritten()). Past pingIdleMsecs of real silence, onTickEvent()
 * sends a Message::Type::Ping, retried at most once per
 * pingRetryIntervalMsecs for as long as the silence continues (mainly to
 * keep a NAT/firewall mapping alive during a long quiet stretch, not a
 * reliability mechanism: a Ping that gets no reply on a TCP connection
 * means the path is genuinely dead, and a retry would not fare any
 * better). Past pongTimeoutMsecs of the same real silence -- regardless of
 * how many Pings were sent along the way -- the connection is treated as
 * dead and closed: a peer whose TCP connection is still technically open
 * but whose process is no longer responding (its own machine suspended, a
 * NAT/router silently dropped the mapping, ...) would otherwise sit
 * "connected" forever. Both Ping and Pong are handled entirely inside this
 * class -- neither is ever surfaced through messageReceived() -- so an idle
 * but healthy connection stays quiet instead of trading pings when data is
 * already flowing.
 *
 * A SecurityManager is not owned by this class: callers share one instance
 * across every ConnectionSocket, for the session-key encryption once the
 * handshake completes.
 */
class ConnectionSocket : public QTcpSocket
{
  Q_OBJECT

public:
  using Config = ConnectionSocketConfig;

  /**
   * @brief Constructs the socket, ready to either connect out or accept an inbound connection.
   * @param security_manager Shared crypto engine for the session-key message encryption. Not owned; must outlive this instance.
   * @param static_key This installation's static key, proven to the peer by the handshake (LinkHandshake). Not owned; must outlive this instance.
   * @param config Per-connection policy; defaults to encryption and compression both desired, no network password.
   * @param local_listen_port This host's own TCP listening port (NetworkManager::listenPort()), announced to the peer in this side's own HELLO so it can store a genuinely dialable NetworkAddress for this instance -- see HelloIntent::listenPort.
   * @param parent Optional QObject parent.
   */
  explicit ConnectionSocket( SecurityManager& security_manager,
                             const LinkStaticKeyInterface& static_key,
                             const Config& config = Config(),
                             quint16 local_listen_port = 0,
                             QObject* parent = Q_NULLPTR );

  /** @brief Severs this object's connections to itself first, so QAbstractSocket's own close in its destructor calls nothing of this class. */
  ~ConnectionSocket() override;

  /**
   * @brief Initiates an outbound connection to a remote peer, acting as the handshake initiator.
   * @param network_address Remote host and port to connect to.
   */
  void connectToNetworkAddress( const NetworkAddress& network_address );

  /**
   * @brief Adopts an already-accepted inbound connection, acting as the handshake responder.
   * @param socket_descriptor Native socket descriptor accepted by a QTcpServer.
   */
  void initSocket( qintptr socket_descriptor );

  /**
   * @brief Optionally compresses and encrypts an already-serialized payload, then sends it to the peer.
   *
   * This is the low-level counterpart of Connection::sendMessage(): it moves
   * bytes, with no notion of Message or identity attached to them. Callers
   * that want to send a Message should serialize it first (Message::toByteArray()).
   *
   * **Queued, not written**: the frame waits in this link's LinkSendQueue,
   * in the class SmartSendClass gives its type, and reaches the socket
   * once the frames ahead of it have and QTcpSocket's buffer is under
   * linkWriteHighWaterBytes -- a chat message never waits behind a file
   * transfer's window.
   *
   * @param payload Already-serialized bytes to send; only valid once the handshake has completed.
   * @param send_class_hint A sender's in-process wish, never on the wire: only Media or Bulk for PluginData is honoured, and only to lower it (SmartSendClass::classFor()).
   * @return True if the frame was queued (or written), false otherwise (including before handshake completion).
   */
  bool sendData( const QByteArray& payload, std::optional<SmartSendClass::Class> send_class_hint = std::nullopt );

  /** @brief This link's send queues, for the tests and the counters. */
  [[nodiscard]] inline const LinkSendQueue& sendQueue() const noexcept;

  /**
   * @brief Sends a graceful close notice carrying the reason's code, then closes the connection.
   *
   * Usable both during the handshake (e.g. an incompatible policy: sealed
   * with the network password's key the same way the Hello is) and on an
   * already established connection (encrypted/compressed like a regular
   * message). The connection is closed automatically once the notice has
   * been flushed -- the caller does not need to (and should not) also call
   * closeConnection() itself. The actual close happens on the next event
   * loop iteration rather than synchronously, since sendBye() itself can be
   * called from inside frame processing (e.g. rejecting an incompatible
   * peer's HELLO), where closing immediately would reenter it.
   *
   * @param reason Why: the peer says it in its own language (LinkByeReason).
   * @param text Optional: something more than the code, for the peer's logs (packLinkBye()).
   */
  void sendBye( LinkByeReason reason, const QString& text = QString() );

  /**
   * @brief Holds the refusal of an inbound Hello that does not open for @p msecs before it is sent; 0, the default, sends it at once.
   *
   * Set by the owner when the connection is accepted, for a host that
   * keeps sending Hellos that do not open. While held, nothing more is read
   * from the peer; a Hello that opens is never held.
   */
  inline void setHelloRefusalDelayMsecs( int msecs ) noexcept;

  /**
   * @brief Drains and processes any buffered incoming data, then flushes pending writes.
   */
  void flushAll();

  /**
   * @brief Gracefully closes the connection, discarding handshake and session state.
   *
   * **After our Bye it lingers** (isLingering()): the Bye is flushed, the
   * write side shut down behind it, and the peer's bytes are read and thrown
   * away until its end comes or `closeLingerMsecs` runs out; then the socket
   * closes and lingerEnded() is emitted. A close with bytes left unread
   * resets the link on Windows and macOS, and a reset makes the peer's
   * stack drop what it had not read yet -- the Bye. The handshake's bounded
   * read buffer makes unread bytes at a refusal the normal case.
   */
  void closeConnection();

  /**
   * @brief Aborts the connection, discarding handshake and session state.
   * @param may_linger After our Bye, linger as closeConnection() does instead of aborting at once; false, the owner's bound reached, aborts now (a linger under way too).
   */
  void abortConnection( bool may_linger = true );

  /** @return True while a close after our Bye waits for the peer's end (closeConnection()); lingerEnded() follows. */
  [[nodiscard]] inline bool isLingering() const noexcept { return m_isLingering; }

  /**
   * @brief Reports whether the underlying socket is in a connected state.
   * @return True if open and connected or bound.
   */
  [[nodiscard]] inline bool isConnected() const;

  /**
   * @brief Reports whether the underlying socket is still resolving or establishing a connection.
   * @return True if open and in host-lookup or connecting state.
   */
  [[nodiscard]] inline bool isConnecting() const;

  /**
   * @brief Reports whether this instance was set up via initSocket() (inbound/server role).
   * @return True if acting as the server side of the connection.
   */
  [[nodiscard]] inline bool isServerSocket() const noexcept;

  /**
   * @brief Reports whether the Hello handshake has completed and a session key is active.
   * @return True once sendMessage()/incoming messages are usable.
   */
  [[nodiscard]] inline bool isHandshakeCompleted() const noexcept;

  /** @brief True once this connection is on its way out (a Bye sent, an abort): nothing more is sent or read on it. */
  [[nodiscard]] inline bool isAborted() const noexcept;

  /** @brief True once our own connection timeout fired while this outbound socket was still looking the host up or connecting -- a DialEndFacts fact. */
  [[nodiscard]] inline bool hasTimedOutConnecting() const noexcept;

  /** @brief True once our own connection timeout fired after the TCP connect, with the handshake unfinished -- a DialEndFacts fact. */
  [[nodiscard]] inline bool hasTimedOutHandshaking() const noexcept;

  /** @brief The code of the first Bye this side sent since it was last set up (sendBye()) -- a DialEndFacts fact; empty when it sent none. A refused Hello's answer counts, though its code never travels. */
  [[nodiscard]] inline std::optional<LinkByeReason> sentByeReason() const noexcept;

  /** @brief The first error the socket reported since it was last set up (initSocket()/connectToNetworkAddress()) -- a DialEndFacts fact. */
  [[nodiscard]] inline std::optional<QAbstractSocket::SocketError> firstSocketError() const noexcept;

  /** @brief True once our keepalive gave up on this link (checkPongTimeout()): the peer stayed silent past the dead clock -- a DialEndFacts fact. */
  [[nodiscard]] inline bool hasKeepaliveGivenUp() const noexcept;

  /**
   * @brief Reports the negotiated encryption state for this connection.
   * @return True if messages on this connection are encrypted; only meaningful after the handshake.
   */
  [[nodiscard]] inline bool isEncrypted() const noexcept;

  /**
   * @brief Reports the negotiated compression state for this connection.
   * @return True if messages on this connection are compressed; only meaningful after the handshake.
   */
  [[nodiscard]] inline bool isCompressed() const noexcept;

  /**
   * @brief The id naming this link on both ends: random and non-zero from the dialer, echoed by the accepting side in its Hello.
   *
   * 0 on an accepted connection until the dialer's Hello arrives. A Hello
   * without a link id, or a dialer's echo that does not match, ends the
   * handshake with a Bye.
   */
  [[nodiscard]] inline quint64 linkId() const noexcept;

  /**
   * @brief The peer's static X25519 public key, from its Hello, once the handshake completed; empty before.
   *
   * **Announced, not yet proven, at this layer**: the session key already
   * depends on it, but only the peer's Identity proof (Connection,
   * LinkIdentityProof) shows the other end holds its private half. Read it
   * as proven only after Connection::identityAnnounced().
   */
  [[nodiscard]] inline const QByteArray& peerStaticKey() const noexcept;

  /**
   * @brief Returns the run id the peer's Hello carried (HelloIntent::runId), empty from a build before it or before the Hello.
   *
   * Bound like the static key: the handshake's transcript covers the whole
   * Hello, so it is the one the peer sent once the first sealed frame opens.
   */
  [[nodiscard]] inline const QByteArray& peerRunId() const noexcept;

  /**
   * @brief Returns the remote peer's network address.
   * @return Const reference to the peer's NetworkAddress.
   */
  [[nodiscard]] inline const NetworkAddress& networkAddress() const noexcept;

  /**
   * @brief Returns the timestamp of the latest observed socket activity (read or meaningful write).
   * @return Const reference to the last activity QDateTime.
   */
  [[nodiscard]] inline QDateTime latestActivityDateTime() const noexcept;

  /**
   * @brief Computes how long this connection has been idle.
   * @return Milliseconds since the last observed activity, or 0 if never active or aborted.
   */
  [[nodiscard]] int activityIdleMsecs() const;

  /** @brief KeepaliveClock::msecsSinceUnansweredWrite(): how long ago the message the peer owes an answer to was written, -1 for none -- the witnesses' "after the write" (SmartSilenceJudge). */
  [[nodiscard]] qint64 msecsSinceUnansweredWrite() const noexcept;

  /** @brief Where the probe on send stands on this link -- NotResponding is never a witness (SmartSilenceJudge). */
  [[nodiscard]] KeepaliveClock::ProbeState keepaliveProbeState() const noexcept;

  /** @brief KeepaliveClock::restartProbe(): a late tick's forgiveness, or a held report asked again -- see there for why never on a reported one. */
  void restartProbe() noexcept;

  /**
   * @brief Advances the connection's tick-driven bookkeeping: timeout checks and periodic ping requests.
   *
   * Meant to be driven by an external periodic ticker shared across many
   * connections, rather than an independent QTimer per socket.
   */
  void onTickEvent();

  /**
   * @brief Sends a Ping now, whatever the idle clock says, so the answering Pong yields an rttMeasured() sample.
   *
   * NetworkManager calls it on a peer's links while it has more than one,
   * since a busy link never goes idle long enough for the keepalive Ping.
   * A no-op before the handshake or once the connection is closing.
   */
  void probeRtt();

  /**
   * @brief Asks the peer now, as the probe on send would: a Ping, then probePingSent() -- the silence that follows is judged and reported like any probe's.
   *
   * A received "please check X" (SmartPeerCheck) runs our own probe of
   * X, so only our own unanswered Ping ever says anything about it, and
   * SmartSilenceJudge judges that silence with our own witnesses.
   * isProbeOnRequest() is true for the duration of the emission, which
   * is how the judge tells this probe from one that followed a write of
   * ours (no cascade: a hint's probe never produces a hint). A no-op
   * before the handshake or once the connection is closing.
   */
  void probeNow();

  /**
   * @brief The probe on silence: the peer's broadcast claim expired while this link is up -- a Ping now, owed an answer like a message of ours.
   *
   * **Counted as a question the peer owes an answer to**
   * (KeepaliveClock::noteAnswerExpectingWrite() first), so the silence
   * after it is timed by the probe on send's own clocks: probeSilenceMsecs
   * to "not responding", and the **unstretched** deadSilenceMsecs to dead,
   * whatever the idle pace -- no clock of its own. Emits probePingSent()
   * with isProbeWithoutOwnWrite() true: judged with witnesses like a
   * hint's probe and, like it, **never the start of a hint of ours** --
   * every observer of a silent broadcaster probes it at the same moment,
   * so telling the group would be N-1 hints for one fact. **A question
   * already running** (a write of ours armed the probe on send, or a Ping
   * is out) **is left to run**: only the unstretched dead clock is started
   * if nothing started it. A no-op before the handshake or once the
   * connection is closing.
   * @return True when a Ping went out.
   */
  bool probeOnSilence();

  /** @brief True only while probeNow()'s or probeOnSilence()'s own probePingSent() is being emitted: a probe no write of ours asked for. */
  [[nodiscard]] bool isProbeWithoutOwnWrite() const noexcept { return m_isProbeWithoutOwnWrite; }

  /**
   * @brief Points this connection at the process-wide counters every frame it sends or receives is added to.
   *
   * **Not owned, and null by default**: a ConnectionSocket counts nothing
   * unless somebody hands it a collector (NetworkManager does, for every
   * Connection it creates), so a unit test constructs one exactly as
   * before. p_network_stats must outlive this connection.
   *
   * @param p_network_stats The shared collector, or nullptr to stop counting.
   */
  void setNetworkStats( NetworkStats* p_network_stats ) noexcept;

  /**
   * @brief Hands this connection the keepalive numbers stretched to this tick's load.
   *
   * NetworkManager builds one KeepaliveSchedule per tick from its count of
   * native connections and calls this on every one of them before their
   * onTickEvent(). **The only source of the stretch**: whatever the
   * previous tick said is replaced, so a count that drops brings the
   * interval down at the very next tick. A socket never given one keeps
   * its own configuration's numbers, unstretched.
   */
  void setKeepaliveSchedule( const KeepaliveSchedule& schedule ) noexcept;

  /** @brief The schedule last handed by setKeepaliveSchedule() -- a default one before that. */
  [[nodiscard]] inline const KeepaliveSchedule& keepaliveSchedule() const noexcept;

  /**
   * @brief Whether the peer is heard in broadcast right now (a live Broadcast claim in Core's lease table) -- its idle link then runs at the schedule's heard pace.
   *
   * Handed every tick by NetworkManager beside the schedule, and replaced
   * the same way: **the only source**, so a claim gone brings the link
   * back to the formula at the next tick. **The silence the heard pace
   * allowed is never condemned by the formula's dead time**: from a
   * heard-to-not-heard change the idle dead clock counts only from that
   * moment (checkPongTimeout()) -- a peer whose broadcasts were merely
   * lost gets its Ping (the probe on silence, or the formula's idle one)
   * and the time to answer it.
   */
  void setHeardInBroadcast( bool is_heard ) noexcept;

  /** @brief What setHeardInBroadcast() last said -- false before that. */
  [[nodiscard]] inline bool isHeardInBroadcast() const noexcept;

  /**
   * @brief This side's own idle threshold right now: the caller's when it dialed, the callee's when it accepted, both stretched by the schedule.
   *
   * **The roles**: the side that opened the connection pings after its
   * idle threshold, the side that accepted it only after a larger one,
   * so while the caller is alive its Ping always reaches the callee
   * first and the callee never pings. A Ping received is a read like
   * any other and restarts the receiver's idle clock, so a link runs
   * at the faster side's pace and a peer set to equal thresholds is
   * never starved.
   */
  [[nodiscard]] qint64 pingIdleThresholdMsecs() const noexcept;

  /** @brief The Ping retry stretched to the link's pace -- the idle keepalive's own; the probe on send never waits for it. */
  [[nodiscard]] qint64 pingRetryMsecs() const noexcept;

  /** @brief This node's own keepalive interval from this tick's schedule -- what this side's Pongs tell the peer. */
  [[nodiscard]] qint64 ownIntervalMsecs() const noexcept;

  /**
   * @brief The peer's keepalive interval, as its latest Pong said, clamped by keepaliveMaxAdoptedIntervalMsecs; 0 when it said none.
   *
   * **Pace adopted from the peer**: each end stretches on its own count,
   * and a link runs at the faster side's pace, so without this a hub of
   * 300 links would answer 300 small peers pinging at 5-7 s. The Pong
   * carries the responder's interval and **the pinging side adapts** --
   * the one that can: the hub cannot refuse to answer a Ping, but whoever
   * sends it can send it less often. **Clamped**: untrusted input, and a
   * peer advertising an hour must not switch our dead clock off. The
   * probe on send is never touched by it.
   */
  [[nodiscard]] qint64 adoptedIntervalMsecs() const noexcept;

  /** @brief The pace the budget formula gives this link: the slower of our own interval and the adopted one. */
  [[nodiscard]] qint64 effectiveIntervalMsecs() const noexcept;

  /**
   * @brief The pace this link idles at: effectiveIntervalMsecs(), or the schedule's heard pace when the peer is heard in broadcast and that is slower -- the idle threshold, the retry and the idle dead clock scale with it.
   *
   * **Never faster than the formula** (at a large N the formula may
   * pass the heard pace). **Our own Pongs keep telling
   * ownIntervalMsecs()**, never this: the heard pace is our saving
   * because *we* hear the peer, and asking the peer to slow down would
   * stretch its detection of us where it does not hear our broadcasts.
   * The probe on send never reads it.
   */
  [[nodiscard]] qint64 idleIntervalMsecs() const noexcept;

signals:
  /** @brief A lingering close ended (isLingering()): the socket is closed, its owner may delete it. */
  void lingerEnded();

  /**
   * @brief Emitted for every successfully decoded application Message once the handshake has completed.
   * @param message Decoded Message.
   */
  void messageReceived( const Message& message );

  /**
   * @brief Emitted for a well-formed post-handshake frame whose Message::Type value this build doesn't recognize (Message::DecodeError::TypeOutOfRange).
   *
   * Deliberately does not abort the connection (see handleFrame()'s own
   * comment on which single failure does): a frame that decodes cleanly
   * except for an unrecognized type is exactly the shape a genuinely
   * newer peer's message would take, not necessarily corruption or
   * tampering. The connection stays open; the owner (Connection) is
   * expected to reply with something like "type %1 not supported" once it
   * can attach a resolved sender identity to raw_type_value, rather than
   * this class -- which has no notion of peer identity -- trying to build
   * that reply itself.
   * @param raw_type_value The unrecognized type value actually read from the wire.
   */
  void unsupportedMessageTypeReceived( qint32 raw_type_value );

  /**
   * @brief Emitted once the Hello handshake completes and the session key is ready for use.
   */
  void handshakeCompleted();

  /**
   * @brief Emitted when the peer sent a Bye message, before or after the handshake.
   *
   * The connection is closed automatically right after this signal is
   * emitted (on the next event loop iteration, same as sendBye()): a Bye is
   * the peer announcing it is going away, so there is nothing left to keep
   * this side of the connection open for either.
   *
   * @param reason The code the peer gave; Unspecified when it gave none this build knows.
   * @param text The text the peer gave beside it, cleaned; empty for none.
   */
  void byeReceived( LinkByeReason reason, const QString& text );

  /**
   * @brief Emitted on an accepted connection when the peer's Hello did not open under the network password -- before its refusal is sent (or held).
   *
   * Never on a dial: what the owner counts is who keeps knocking.
   */
  void helloNotOpened();

  /**
   * @brief Emitted when this connection should be aborted by its owner (protocol error, handshake failure, ...).
   *
   * Whenever the problem is something the peer sent (a HELLO that can't be
   * decrypted or parsed, a message that fails authentication, ...) rather
   * than a purely local failure, sendBye() is called with the reason's
   * code just before this signal, so the peer knows why instead of
   * just seeing the connection disappear.
   */
  void abortRequest();

  /**
   * @brief A Pong answered this side's latest Ping, rtt_msecs after it was sent.
   *
   * **Matched by token**: every Ping carries a random quint32 and the Pong
   * echoes it, so a late Pong to a superseded Ping is ignored rather than
   * misread, and so is a Pong without a token. Keepalive Pings count too.
   */
  void rttMeasured( int rtt_msecs );

  /**
   * @brief Emitted once when a message this peer was expected to answer, and then a Ping, have both gone unanswered for probeSilenceMsecs.
   *
   * **Not a disconnection**: the link is still open and still dies on
   * its own at pongTimeoutMsecs. This is the earlier, softer statement
   * the user needs -- 4-5 s instead of 21.
   */
  void peerNotResponding();

  /** @brief Emitted once when a peer that had been reported not responding says anything at all. */
  void peerRespondingAgain();

  /**
   * @brief Emitted when the probe on send pings the peer: a message it owes an answer to has met probeSilenceMsecs of silence.
   *
   * The moment NetworkManager asks SmartSilenceJudge whether anything
   * read elsewhere already explains the silence, or whom to ask. Never
   * for the idle keepalive's Ping.
   */
  void probePingSent();

  /**
   * @brief Emitted when the peer says anything while a question to it was in flight (Armed or Probing): the question is answered.
   *
   * The moment an open judgment about this link has nothing left to
   * judge -- told at once, never polled on the next tick, which a new
   * write or an idle Ping in between would hide. A peer that was already
   * reported says so with peerRespondingAgain().
   */
  void probeAnswered();

protected slots:
  void onReadyRead();
  void sendHello();

protected:
  /** @brief This end's role in the Hello's seal: the acceptor when it adopted an inbound socket, the dialer otherwise. */
  [[nodiscard]] inline HelloSeal::Role localSealRole() const noexcept;

  /**
   * @brief Length-prefixes payload and queues it for the socket, in the class its frame_type gets (see sendData()).
   *
   * **Written at once, ahead of the queues**: anything before the
   * handshake (Hello, a refusal's Bye) and every Bye -- which first hands
   * the queued Control and Media frames to the socket, so nothing the
   * caller sent before it is overtaken, and leaves the Bulk ones to the
   * close. With linkWriteHighWaterBytes 0 every frame is written at once,
   * as with no queue.
   * @param payload The bytes to frame: after the handshake, what LinkFrameSeal::pack() gave (writeFrame() encrypts it); before it, the Hello or Bye as it goes.
   * @param frame_type What the frame carries: its send class, and NetworkStats; it is never written to the wire (the type already travels inside payload).
   * @param send_class_hint See sendData().
   * @return True if the whole frame was queued or written.
   */
  bool sendFrame( const QByteArray& payload, Message::Type frame_type, std::optional<SmartSendClass::Class> send_class_hint = std::nullopt );
  void handleFrame( const QByteArray& frame );
  void processHello( const Message& hello, const QByteArray& hello_frame );
  /** @brief Writes this side's next handshake message, sealed under the network password when there is one; asks for the abort on any failure. */
  bool sendHandshakeMessage( const LinkHelloPayload& payload );
  /** @brief This side's payload for its next handshake message: the wishes always, then what that message is for (LinkHelloPayload). */
  [[nodiscard]] LinkHelloPayload localHelloPayload() const;
  /** @brief Negotiates both policy axes with the peer's wishes; sends the refusal and asks for the abort when they cannot meet. */
  [[nodiscard]] bool negotiate( const HelloIntent& peer_intent );
  /** @brief The handshake's end: the frame keys and the confirmation key, the peer's static key, handshakeCompleted(). */
  void completeHandshake();
  bool checkConnectionTimeout( int ticks );
  /** @brief Gives an outbound dial up once it has been connecting for connectTimeoutMsecs -- see ConnectionSocketConfig::connectTimeoutMsecs. */
  void checkConnectTimeout( quint64 dial_generation );
  /** @return True when a close now should linger: our Bye was sent, the socket is connected, `closeLingerMsecs` is not 0. */
  [[nodiscard]] bool isLingerDue() const;
  /** @brief Begins a lingering close (closeConnection()): the Bye flushed, the write side shut down once sent, reads thrown away, a timer for the end. */
  void startLinger();
  /** @brief The half-close, once every byte written has left Qt's buffer. */
  void shutDownWriteWhenSent();
  /** @brief Reads and throws away whatever the peer sent. */
  void discardIncoming();
  /** @brief Ends a linger: the socket closed at once, lingerEnded() emitted. */
  void endLinger();
  /** @brief Sends a Ping with a fresh token; false when it could not be written (nothing is then waited for). */
  bool sendPing();
  void onPongReceived( const QByteArray& payload );

  /**
   * @brief True when a Ping just received from the peer says the adopted pace may be stale -- we then ping it back.
   *
   * **A stale adopted pace**: it is refreshed only by a Pong to *our*
   * Ping. A peer that speeds up again (a hub back to 5 s) starts pinging
   * us before our idle clock reaches the stale pace, so we would never
   * ping, never hear a fresh Pong, and see that peer dead at 4.2 x the
   * stale pace (~201 s) instead of 21 s. An idle keepalive Ping sooner
   * than the adopted pace after our last write is that sign -- the peer
   * counts its silence from what we write. **Deliberately a question, not
   * a reset**: an RTT probe (a peer with several links) or a probe on
   * send is a Ping sent before any threshold, and resetting on it would
   * drop a hub's pace every few seconds and ping it at ours; the Pong to
   * our own Ping says what the pace is now, whichever Ping it was. **At
   * most once per adopted interval** (since our latest Ping), so the
   * question costs no more than the pace itself; a stale pace lasts at
   * most about one adopted interval more.
   */
  [[nodiscard]] bool isTheAdoptedPaceInDoubt() const noexcept;
  bool checkPongTimeout();
  void scheduleClose();
  /**
   * @brief Hands queued frames to the socket in LinkSendQueue's order while its buffer is under linkWriteHighWaterBytes; run after every queued frame and on bytesWritten().
   *
   * **A re-pump through the event loop when its own flush() empties the buffer**: QAbstractSocket emits
   * bytesWritten() from flush() only when not already inside a bytesWritten() emission, and stops its write
   * notifications once its buffer is empty. A pump run as the bytesWritten() slot whose flush() hands the kernel
   * everything therefore gets no later bytesWritten() at all (and one entered from sendData() has its own refused
   * by m_isPumping), so frames left in the queue would wait for the next frame anyone sends. When frames are left
   * and the buffer is under the cap, one pumpSendQueue() is posted to the event loop instead -- at most one
   * pending. **Deliberately not a loop here**: a kernel that keeps taking the buffer would receive a whole file
   * before the event loop runs again, and a chat message sent next would find all of it ahead in the kernel.
   */
  void pumpSendQueue();
  /** @brief Hands every queued Control and Media frame to the socket at once, whatever the cap: a Bye or a close is about to go, and only Bulk is dropped with it. */
  void writeQueuedAheadOfClose();
  /**
   * @brief Writes one frame and does the bookkeeping of a real write: the keepalive clock, the last-write timer, the counters. No flush.
   *
   * **After the handshake the frame is encrypted here, never earlier**: its
   * nonce is the next number of this direction, and only the write knows
   * the order the queue hands frames out in. A frame that cannot be
   * encrypted is not written and the link closes.
   * @param payload As sendFrame() took it.
   * @param frame_type As sendFrame() took it.
   */
  bool writeFrame( const QByteArray& payload, Message::Type frame_type );
  /** @brief What payload takes on the wire once writeFrame() has encrypted and length-prefixed it. */
  [[nodiscard]] qint64 wireBytesOf( const QByteArray& payload ) const noexcept;
  /** @brief Empties the send queues when the link goes (LinkSendQueue::clear()), keeping the counters' gauges true. */
  void dropSendQueue();
  /**
   * @brief Applies the link's socket options once the socket exists: on connected() for an outgoing link, after setSocketDescriptor() for an accepted one.
   *
   * LowDelayOption (TCP_NODELAY: Nagle off) and KeepAliveOption (the OS's own keepalive at its defaults -- BeeBEEP's liveness is its Ping/Pong, never this), then applyKernelUnsentLowat(). **Deliberately not in the constructor**: Qt drops, without a
   * word, an option set while the QTcpSocket has no socket yet: every link would run with Nagle on.
   */
  /** @brief Bounds what Qt buffers from the peer to one handshake frame until the handshake completes (handshake-time reads and a held refusal alike). */
  void boundReadBufferUntilHandshake();
  void applySocketOptions();
  /** @brief Sets TCP_NOTSENT_LOWAT to linkKernelUnsentLowatBytes where the platform has it -- the kernel's side of the cap. */
  void applyKernelUnsentLowat();

  /**
   * @brief Returns the policy/tuning knobs this instance was constructed with, for subclasses that need to read (not change) them.
   */
  [[nodiscard]] inline const Config& config() const noexcept;

  /**
   * @brief The key this link's Identity proofs are made and checked with (LinkIdentityProof), once the handshake completed; empty before.
   *
   * **The frame keys never leave this class**: a subclass gets only this
   * key, derived from them and the handshake hash one way
   * (LinkConfirmationKey).
   */
  [[nodiscard]] inline const QByteArray& linkConfirmationKey() const noexcept;


private:
  SecurityManager& m_securityManager;
  const LinkStaticKeyInterface& m_staticKey;
  Config m_config;

  /** Process-wide traffic counters, or null when nobody asked for counting -- see setNetworkStats(). */
  NetworkStats* mp_networkStats{ Q_NULLPTR };

  std::unique_ptr<LinkHandshake> mp_handshake; /**< The handshake under way: made when the link starts, gone once it completes or ends. */
  QByteArray m_linkConfirmationKey; /**< See linkConfirmationKey(). */
  LinkFrameSeal m_frameSeal; /**< Every frame after the handshake, sealed and opened (both direction keys and counters live there). */
  QByteArray m_peerStaticKey; /**< See peerStaticKey(). */
  QByteArray m_peerRunId;     /**< See peerRunId(). */

  /**
   * The peer's own address. Always set by the time a connection attempt
   * starts (initSocket()/connectToNetworkAddress()), never left default --
   * "unset" is not a signal for anything. For an outbound connection this
   * is correct from the start (it is literally the address just dialed);
   * for an inbound one, the host is already correct (read straight off the
   * accepted socket) but the port starts out as the peer's ephemeral
   * outbound source port, corrected to the peer's real listening port only
   * once its own HELLO arrives -- see processHello()'s own comment.
   */
  NetworkAddress m_networkAddress;

  /**
   * True once initSocket() has adopted an already-accepted inbound
   * connection; false (including for an outbound one, see
   * connectToNetworkAddress()) otherwise -- see isServerSocket(), which
   * NetworkManager::peerConnected()'s own was_outbound_dial depends on.
   * Purely a role/provenance flag, carrying no port value of its own:
   * see m_localListenPort for this host's actual listening port, valid
   * regardless of this connection's own direction.
   */
  bool m_isServerSocket{ false };

  /**
   * This host's own TCP listening port (NetworkManager::listenPort()),
   * announced to the peer in this side's own HELLO regardless of which
   * side dialed -- see the constructor's own doc comment. Always known at
   * construction time (threaded in by whoever creates this instance),
   * unlike m_isServerSocket, which only becomes meaningful once this
   * particular connection's own role (inbound/outbound) is decided.
   */
  quint16 m_localListenPort{ 0 };

  bool m_isHelloSent{ false };
  bool m_isPeerSealOpened{ false };
  int m_helloRefusalDelayMsecs{ 0 }; /**< See setHelloRefusalDelayMsecs(). */
  bool m_isHelloRefusalHeld{ false }; /**< A refusal is waiting for its delay: nothing more is read. */ /**< A frame of the peer's opened under our Hello seal: it holds the password, and our Bye may be sealed for it (sendBye()). */
  bool m_isHandshakeCompleted{ false };
  quint64 m_linkId{ 0 }; /**< See linkId(). */
  bool m_isEncrypted{ true };
  bool m_isCompressed{ true };
  bool m_hasWarnedUnpack{ false }; /**< A frame that did not unpack was warned about: the next ones are debug lines. */
  bool m_hasWarnedUndecodable{ false }; /**< A frame that did not decode (malformed, or below the oldest readable format) was warned about: the next ones are debug lines. */
  bool m_isAborted{ false };
  bool m_checkConnectionTimeout{ false };
  bool m_timedOutConnecting{ false };  /**< See hasTimedOutConnecting(). */
  bool m_timedOutHandshaking{ false }; /**< See hasTimedOutHandshaking(). */
  std::optional<LinkByeReason> m_sentByeReason; /**< See sentByeReason(); reset with the flags around it. */
  bool m_isLingering{ false };         /**< See isLingering(). */
  bool m_isWriteShutDown{ false };     /**< The linger's half-close was made. */
  quint64 m_lingerGeneration{ 0 };     /**< Bumped at each linger's start and end, so a stale linger timer is ignored. */
  quint64 m_dialGeneration{ 0 };       /**< Bumped by every connectToNetworkAddress(), so a stale connect timer is ignored. */
  std::optional<QAbstractSocket::SocketError> m_firstSocketError; /**< See firstSocketError(); reset with the two flags above. */
  bool m_keepaliveGaveUp{ false };     /**< See hasKeepaliveGivenUp(); reset with the flags above. */

  quint32 m_outstandingPingToken{ 0 };         /**< Token of the latest Ping sent -- see rttMeasured(). */
  bool m_isPingOutstanding{ false };           /**< True until a Pong answers the latest Ping. */
  bool m_isProbeWithoutOwnWrite{ false };      /**< Set around probeNow()'s and probeOnSilence()'s probePingSent() only -- see isProbeWithoutOwnWrite(). */
  QElapsedTimer m_pingSentTimer;               /**< Started when the latest Ping went out. */
  QElapsedTimer m_lastWriteTimer;              /**< Restarted by every frame written -- see isTheAdoptedPaceInDoubt(). */

  /**
   * When the peer was last heard from, and the probe state built on it.
   * **Reads only, and monotonic** -- see KeepaliveClock.
   */
  KeepaliveClock m_keepaliveClock;
  KeepaliveSchedule m_keepaliveSchedule; /**< This tick's stretch -- see setKeepaliveSchedule(). */
  bool m_isHeardInBroadcast{ false };    /**< This tick's word on the peer's Broadcast claim -- see setHeardInBroadcast(). */
  QElapsedTimer m_heardPaceEndedTimer;   /**< Started when the peer stopped being heard, invalid while it is: the idle dead clock's floor -- see setHeardInBroadcast(). */
  quint32 m_adoptedIntervalMsecs{ 0 };   /**< The peer's interval from its latest Pong, unclamped; 0 for none -- see adoptedIntervalMsecs(). */
  int m_tickCounter{ 0 };

  /** Bytes of an oversized frame still to read and throw away -- see onReadyRead() and FrameLimits. */
  qint64 m_discardBytesRemaining{ 0 };

  LinkSendQueue m_sendQueue; /**< See sendData(). */
  bool m_isPumping{ false }; /**< pumpSendQueue() is running: a bytesWritten() emitted inside its own flush() must not re-enter it. */
  bool m_isRepumpPending{ false }; /**< A pumpSendQueue() is posted to the event loop and has not run yet -- see pumpSendQueue(). */
};

// Inline Functions
inline bool ConnectionSocket::isConnected() const { return isOpen() && ( state() == QAbstractSocket::ConnectedState || state() == QAbstractSocket::BoundState ); }
inline bool ConnectionSocket::isConnecting() const { return isOpen() && ( state() == QAbstractSocket::HostLookupState || state() == QAbstractSocket::ConnectingState ); }
inline bool ConnectionSocket::isServerSocket() const noexcept { return m_isServerSocket; }
inline HelloSeal::Role ConnectionSocket::localSealRole() const noexcept { return m_isServerSocket ? HelloSeal::Role::Acceptor : HelloSeal::Role::Dialer; }
inline bool ConnectionSocket::isHandshakeCompleted() const noexcept { return m_isHandshakeCompleted; }
inline bool ConnectionSocket::isAborted() const noexcept { return m_isAborted; }
inline bool ConnectionSocket::hasTimedOutConnecting() const noexcept { return m_timedOutConnecting; }
inline bool ConnectionSocket::hasTimedOutHandshaking() const noexcept { return m_timedOutHandshaking; }
inline std::optional<LinkByeReason> ConnectionSocket::sentByeReason() const noexcept { return m_sentByeReason; }
inline void ConnectionSocket::setHelloRefusalDelayMsecs( int msecs ) noexcept { m_helloRefusalDelayMsecs = std::max( msecs, 0 ); }
inline std::optional<QAbstractSocket::SocketError> ConnectionSocket::firstSocketError() const noexcept { return m_firstSocketError; }
inline bool ConnectionSocket::hasKeepaliveGivenUp() const noexcept { return m_keepaliveGaveUp; }
inline bool ConnectionSocket::isEncrypted() const noexcept { return m_isEncrypted; }
inline bool ConnectionSocket::isCompressed() const noexcept { return m_isCompressed; }
inline quint64 ConnectionSocket::linkId() const noexcept { return m_linkId; }
inline const QByteArray& ConnectionSocket::peerStaticKey() const noexcept { return m_peerStaticKey; }
inline const QByteArray& ConnectionSocket::peerRunId() const noexcept { return m_peerRunId; }
inline const LinkSendQueue& ConnectionSocket::sendQueue() const noexcept { return m_sendQueue; }
inline const QByteArray& ConnectionSocket::linkConfirmationKey() const noexcept { return m_linkConfirmationKey; }
inline const NetworkAddress& ConnectionSocket::networkAddress() const noexcept { return m_networkAddress; }
inline QDateTime ConnectionSocket::latestActivityDateTime() const noexcept { return m_keepaliveClock.latestActivityDateTime(); }
inline const ConnectionSocket::Config& ConnectionSocket::config() const noexcept { return m_config; }
inline const KeepaliveSchedule& ConnectionSocket::keepaliveSchedule() const noexcept { return m_keepaliveSchedule; }
inline bool ConnectionSocket::isHeardInBroadcast() const noexcept { return m_isHeardInBroadcast; }

#endif // MM_CONNECTIONSOCKET_H
