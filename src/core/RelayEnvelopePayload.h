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

#ifndef MM_RELAYENVELOPEPAYLOAD_H
#define MM_RELAYENVELOPEPAYLOAD_H

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>
#include <QUuid>

/**
 * @class RelayEnvelopePayload
 * @brief Network payload carried by a Message::Type::Relay message.
 *
 * Wraps an already-serialized Message on its way through one relay hop
 * between two peers with no direct connection to each other.
 * Deliberately a wrapper around Message, never a field on Message
 * itself. A relay only ever needs to decide "forward again or deliver
 * locally" (carried by finalRecipientUuid) plus a hop-count loop guard;
 * originUuid is the wrapped message's true sender, distinct from
 * whichever relay actually handed this envelope over on the wire.
 *
 * **originUuid()/finalRecipientUuid() are QUuids, never VNumbers**: a
 * VNumber is a per-installation-local id, seeded independently by each
 * node's own VNumberManager, so it means nothing (or collides with an
 * unrelated peer) once it crosses to another node -- the same reason
 * GroupPayload's own member/admin lists are QUuids, never VNumbers (see
 * that class's own comment). Every hop along the way resolves each QUuid
 * to its own local VNumber via Core::resolveOrMintUserId() only when it
 * actually needs one (to consult its own RelayRoutingTable, or to attribute
 * an unwrapped message to its sender) -- the envelope's own wire content
 * never needs translating as it passes through, only interpreting locally
 * at each hop; see Core::onRelayMessageReceived().
 *
 * hopCount is decremented at every relay and the envelope is
 * dropped once it reaches zero -- the loop guard against routing
 * loops. A visited-peer set stays a deliberately deferred addition,
 * not built here.
 *
 * **envelopeId()**: a random QUuid minted per send attempt by the
 * originating node, kept unchanged by every hop. A hop can't read the
 * wrapped message (it may be E2E-encrypted), so a RelayRefusalPayload
 * needs an id of the envelope itself to say which one was refused.
 *
 * **isE2eEncrypted()**: when true, wrappedMessageBytes() is not a plain
 * Message::toByteArray() but a SecurityManager::encryptBufferWithKey()
 * blob of one -- the static-static ECDH shared secret between
 * originUuid()'s and finalRecipientUuid()'s own persistent E2E identity
 * keys (Core::e2eIdentity() and User::e2ePublicKey()), opaque to every
 * relay hop in between, which only ever sees this envelope's routing
 * fields in the clear. Only ever set when the sender actually had both
 * its own E2E identity and the true recipient's cached public key at
 * send time (Core::onTickEvent()'s own relay-wrap branch) -- false is a
 * perfectly normal, expected value (no key cached yet for that peer),
 * not an error; the wrapped Message is plain bytes in that case,
 * re-encrypted hop-by-hop like a direct message.
 *
 * **originProfileVersion()**: the origin's own
 * UserProfile::lastModified() when it sealed this envelope, so a recipient
 * that reaches it only through relays learns that its name or color moved
 * and asks the origin itself (Core::requestIdentityThroughRelay()).
 * **Deliberately in the clear, beside the routing fields**: a hop could
 * change it, and the worst that buys is one extra request per wait or one
 * update hidden -- a hop can already drop the envelope itself -- while the
 * identity asked for still comes sealed from the origin, so nothing a hop
 * writes here is ever applied. It tells a hop when a profile last changed,
 * nothing more.
 */
class RelayEnvelopePayload
{
public:
  /**
   * @brief The hop budget an origin gives an envelope, and the most a hop forwards with.
   *
   * Generous for any LAN topology the next-hop table can produce, without
   * being unbounded. **A hop clamps what it received to it** before
   * forwarding: a peer's 255 would otherwise be 255 forwards of one frame
   * round a cycle.
   */
  static constexpr quint8 c_initialHopCount = 8;

  /** @brief Constructs an empty (invalid) payload. */
  RelayEnvelopePayload() = default;

  /** @brief Returns this envelope's own id, minted once by the originating node and kept by every hop. */
  [[nodiscard]] inline const QUuid& envelopeId() const noexcept;
  /** @brief Sets this envelope's own id. */
  inline void setEnvelopeId( const QUuid& uuid ) noexcept;
  /** @brief Returns the wrapped message's true originating peer. */
  [[nodiscard]] inline const QUuid& originUuid() const noexcept;

  /** @brief Sets the wrapped message's true originating peer. */
  inline void setOriginUuid( const QUuid& uuid ) noexcept;

  /** @brief Returns the peer this envelope is ultimately addressed to. */
  [[nodiscard]] inline const QUuid& finalRecipientUuid() const noexcept;

  /** @brief Sets the peer this envelope is ultimately addressed to. */
  inline void setFinalRecipientUuid( const QUuid& uuid ) noexcept;

  /** @brief Returns the remaining hop budget; a relay decrements this before forwarding, and drops the envelope once it reaches zero. */
  [[nodiscard]] inline quint8 hopCount() const noexcept;

  /** @brief Sets the remaining hop budget. */
  inline void setHopCount( quint8 hop_count ) noexcept;

  /** @brief Returns the wrapped Message bytes -- either a plain Message::toByteArray(), or (if isE2eEncrypted()) a SecurityManager::encryptBufferWithKey() blob of one; see this class's own comment. */
  [[nodiscard]] inline const QByteArray& wrappedMessageBytes() const noexcept;

  /** @brief Sets the wrapped Message bytes -- plain or E2E-encrypted, matching whatever isE2eEncrypted() is set to. */
  inline void setWrappedMessageBytes( const QByteArray& bytes );

  /** @brief Returns whether wrappedMessageBytes() is an E2E-encrypted blob rather than plain Message bytes -- see this class's own comment. */
  [[nodiscard]] inline bool isE2eEncrypted() const noexcept;

  /** @brief Sets whether wrappedMessageBytes() is an E2E-encrypted blob. */
  inline void setE2eEncrypted( bool encrypted ) noexcept;

  /** @brief Returns the origin's own profile version when it sealed this envelope; null when it has none -- see this class's own comment. */
  [[nodiscard]] inline const QDateTime& originProfileVersion() const noexcept;

  /** @brief Sets the origin's own profile version. */
  inline void setOriginProfileVersion( const QDateTime& profile_version );

  /**
   * @brief The origin's RelayReplayCounter for this recipient when it sealed this envelope; 0 on a plain one.
   *
   * In the associated data, so a hop can neither change nor strip it; the
   * recipient refuses a sealed envelope whose counter its RelayReplayWindow
   * for that origin has taken, or 0. A plain envelope binds nothing, so its
   * counter is never read.
   */
  [[nodiscard]] inline quint64 replayCounter() const noexcept;

  /** @brief Sets the replay counter -- see replayCounter(). */
  inline void setReplayCounter( quint64 counter ) noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed, of an unsupported version, or carries a null envelope id (**deliberately refused**: the deduplicator cannot remember it, so a hostile peer's copies of it would never be caught).
   * @return Reconstructed RelayEnvelopePayload; default-constructed on failure.
   */
  [[nodiscard]] static RelayEnvelopePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /**
   * @brief Returns received envelope bytes with only the hop count rewritten.
   * @param envelope_bytes An envelope as received, already accepted by fromByteArray().
   * @param hop_count The hop budget the next hop gets.
   * @return The same bytes, one byte changed; empty if they are too short to hold a hop count.
   *
   * **Deliberately the received bytes, never toByteArray() of the decoded
   * payload**: a relay hop is a pass-through. A field a newer origin
   * appended after the ones this build knows, and its higher format byte,
   * reach the next hop untouched -- a re-serialization would drop them at
   * the first older hop, forever. The hop count sits at a fixed offset (the
   * format byte, then the two QUuids), a prefix that never moves under
   * fields only grow.
   */
  [[nodiscard]] static QByteArray withHopCount( const QByteArray& envelope_bytes, quint8 hop_count );

  /**
   * @brief What the E2E seal authenticates of an envelope this build writes: associatedDataOf() its own bytes.
   *
   * The sender's form: the wrapped bytes are left out whole, so it is the
   * same before and after they are set. A receiver uses associatedDataOf()
   * on the bytes as received, which also covers the fields a newer origin
   * appended.
   */
  [[nodiscard]] QByteArray associatedData() const;

  /**
   * @brief What the E2E seal authenticates beside its blob, from an envelope's bytes as they travel: every byte but two kinds.
   *
   * **The hop count is zeroed** at its fixed offset (every relay lowers
   * it, withHopCount()), **the wrapped bytes are left out whole** -- their
   * quint32 length at the next fixed offset and that many bytes; the seal
   * is over them -- and **the sealed flag right after them is zeroed**: it
   * is set once the seal is made, and its flip only makes the bytes
   * unreadable as a plain Message. **Everything else is in**: the format
   * byte, the origin, the recipient, the id, the profile version,
   * the replay counter, and **any field a later version appends**, which
   * this reader authenticates without reading it -- so a newer origin's
   * envelope still opens here. A relay that rewrites any of them leaves a
   * seal that does not open.
   *
   * **Deliberately from the bytes, never from the fields this build
   * knows**: rebuilt from them, an older reader's associated data would
   * lack a newer field, and no newer envelope would open there.
   * **A field a relay rewrites can never be appended**: it would be in
   * every older reader's associated data and break every seal of an older
   * sender. Such a field needs a new outer layer or a new kind.
   * @param envelope_bytes The envelope as received, or as written.
   * @return The associated data; empty when the bytes are too short to hold the wrapped bytes' length or the bytes it claims.
   */
  [[nodiscard]] static QByteArray associatedDataOf( const QByteArray& envelope_bytes );

private:
  QUuid m_envelopeId;
  QUuid m_originUuid;
  QUuid m_finalRecipientUuid;
  quint8 m_hopCount{ 0 };
  QByteArray m_wrappedMessageBytes;
  bool m_isE2eEncrypted{ false };
  QDateTime m_originProfileVersion;
  quint64 m_replayCounter{ 0 };
};

// Inline Functions
inline const QUuid& RelayEnvelopePayload::envelopeId() const noexcept { return m_envelopeId; }
inline void RelayEnvelopePayload::setEnvelopeId( const QUuid& uuid ) noexcept { m_envelopeId = uuid; }
inline const QUuid& RelayEnvelopePayload::originUuid() const noexcept { return m_originUuid; }
inline void RelayEnvelopePayload::setOriginUuid( const QUuid& uuid ) noexcept { m_originUuid = uuid; }
inline const QUuid& RelayEnvelopePayload::finalRecipientUuid() const noexcept { return m_finalRecipientUuid; }
inline void RelayEnvelopePayload::setFinalRecipientUuid( const QUuid& uuid ) noexcept { m_finalRecipientUuid = uuid; }
inline quint8 RelayEnvelopePayload::hopCount() const noexcept { return m_hopCount; }
inline void RelayEnvelopePayload::setHopCount( quint8 hop_count ) noexcept { m_hopCount = hop_count; }
inline const QByteArray& RelayEnvelopePayload::wrappedMessageBytes() const noexcept { return m_wrappedMessageBytes; }
inline void RelayEnvelopePayload::setWrappedMessageBytes( const QByteArray& bytes ) { m_wrappedMessageBytes = bytes; }
inline bool RelayEnvelopePayload::isE2eEncrypted() const noexcept { return m_isE2eEncrypted; }
inline void RelayEnvelopePayload::setE2eEncrypted( bool encrypted ) noexcept { m_isE2eEncrypted = encrypted; }
inline const QDateTime& RelayEnvelopePayload::originProfileVersion() const noexcept { return m_originProfileVersion; }
inline void RelayEnvelopePayload::setOriginProfileVersion( const QDateTime& profile_version ) { m_originProfileVersion = profile_version; }
inline quint64 RelayEnvelopePayload::replayCounter() const noexcept { return m_replayCounter; }
inline void RelayEnvelopePayload::setReplayCounter( quint64 counter ) noexcept { m_replayCounter = counter; }

Q_DECLARE_METATYPE( RelayEnvelopePayload )

#endif // MM_RELAYENVELOPEPAYLOAD_H
