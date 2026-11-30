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


#ifndef MM_COMPACTMESHROUTER_H
#define MM_COMPACTMESHROUTER_H

#include "ByteTokenBucket.h"
#include "CompactEnvelopeKind.h"
#include "CompactPacketStore.h"
#include "MeshConfig.h"
#include "MeshSeenFilter.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QSet>

#include <optional>

/**
 * @class CompactMeshRouter
 * @brief Floods compact envelopes through a mesh of links: deduplication, the hop limit, the relay's delay, a store for links that come later.
 *
 * A frame on a mesh link is `hop byte 1 | envelope`. The hop byte stays
 * outside the envelope: a relay lowers it and nothing covers it, so the
 * envelope's seal or signature holds over every hop. **Its low 4 bits are
 * the hops left** (meshHopLimit is at most 15); **bits 4 and 5 are
 * reserved, and either one set makes the frame link-local**
 * (c_linkLocalMark): delivered to the caller every time it arrives, never
 * deduplicated, relayed nor stored. **Deliberately so from 6.0.0**: a
 * later build can say something to its neighbour alone -- a control frame,
 * a new kind of link -- and a 6.0.0 relay neither floods it nor carries it,
 * whatever its envelope. The two bits above them are the link layer's
 * chunk marks (BluetoothMeshFraming), never seen here. An envelope is at most
 * c_maxEnvelopeSize bytes, a size that fits every hop whatever the link
 * layer below chunks.
 *
 * * **Seen once**: the key is the first 8 bytes of SHA-256 over the whole
 *   envelope, the hop byte excluded -- the same packet over two paths, or
 *   back from a neighbour, is the same key. A piece of a fragmented message
 *   is an envelope like any other. The set keeps meshSeenEntries keys
 *   (1000) for meshSeenSecs (300 s), the oldest dropped first, **but never
 *   for less time than meshStoreSecs**: a store keeps a packet that long
 *   and gives it back to every link that comes up, so a shorter memory
 *   would take it for new, deliver it again and flood it again. A key this
 *   node's own store holds is seen too, whatever the set dropped. What the
 *   set lets go for its count is still answered, for meshStoreSecs at
 *   least, by MeshSeenFilter: a fixed-size pair of Bloom filters,
 *   consulted only when the set misses. **Deliberately whatever the
 *   numbers configured**: no value of meshSeenSecs nor meshSeenEntries can
 *   make a stored packet come back as new, short of a radio flooding past
 *   the filter's capacity, which shortens that memory rather than block
 *   every fresh packet.
 * * **Delivered**: every envelope seen for the first time goes to the
 *   caller, whatever its hops: only the recipient can tell it is theirs.
 * * **Relayed**: one that arrived with hops left goes out again with one
 *   hop less to every link but the one it came from, after a random delay
 *   in [meshRelayJitterMinMsecs, meshRelayJitterMaxMsecs] (10-220 ms); a
 *   frame claiming more hops than meshHopLimit is read as that. **A copy
 *   heard meanwhile takes its link out of the relay**: the waiting relay
 *   keeps the links the packet came from, each copy adds its own, and the
 *   relay leaves on the links not among them -- dropped, as cancelled, only
 *   when every link up has sent it already. **Deliberately the link, not
 *   the whole relay**: a neighbour reached through this node alone still
 *   gets the packet, whatever the others heard; the writes saved are the
 *   ones that would have gone back to a link that has it.
 *   One that arrived with none is delivered and not relayed.
 * * **Stored**: a packet this node relayed or sent is kept -- every kind
 *   but a Signed one (the public beep) and a Tagged one (a presence), so a
 *   kind a later build adds is carried for later too --
 *   meshStoreBytes (11648, 64 frames of 182) for meshStoreSecs (1800 s),
 *   and pushed whole,
 *   with the hops it had left, to every link that comes up; the
 *   neighbour's seen-set drops what it has. **Deliberately not a
 *   presence**: it is flooded again fresh, and a stale one would only be
 *   dropped.
 * * **Ephemeral kinds** (0x40-0x7F, isEphemeralCompactEnvelopeKind()):
 *   seen once and relayed as any packet, but never stored, so never pushed
 *   to a later link -- relayed or this node's own. Their relay leaves
 *   between meshRelayJitterMinMsecs and meshEphemeralJitterMaxMsecs (40 ms):
 *   soon, and **deliberately a window, not one fixed delay**, which would
 *   send every neighbour's copy at the same instant, fighting for the air
 *   and leaving nobody's copy to cancel the others'.
 * * **Urgent kinds** (0x60-0x7F, inside them) are served first: among the
 *   relays due, takeDue() returns them before the others. They stay inside
 *   the per-link cap below, never enter the store and remove nothing
 *   waiting. **A share per sender, the sender being the ingress link**: a
 *   link with meshUrgentLinkRelays (4) urgent relays waiting has its next
 *   one queued as an ordinary relay. **Deliberately the link, not an id in
 *   the envelope**: a sender's id in clear would let every relay track
 *   that sender across the mesh; the link tells a relay nothing it does
 *   not already know.
 * * **Shared per link**: the packets from one link -- this node's own
 *   count as one more -- hold at most meshStoreLinkPercent (50 %) of the
 *   store; past it that link's oldest goes. A full store with the link
 *   under its share drops the oldest packet of the largest holder. A link
 *   with meshPendingLinkRelays (16) relays waiting has its next packet
 *   delivered, not relayed nor stored. **Deliberately**: one chatty or
 *   hostile neighbour cannot push everyone else's packets out of the
 *   store nor fill the air with its own. A link is the caller's id: the
 *   caller decides what shares one bucket.
 *
 * **A rate per ingress link, before anything else** (receive()): each
 * link's frames spend a ByteTokenBucket of meshLinkBytesBurst bytes,
 * refilled at meshLinkBytesPerSec. Over it a frame is dropped whole -- not
 * delivered, not remembered, not relayed -- and counted
 * (droppedOverRate). **Deliberately before the seen set**: a radio talking
 * fresh frames at the link's speed would otherwise make every node relay
 * them mesh-wide and, remembering each, flush what every node has seen.
 * **A reserve the square cannot spend**: a Public frame is refused while
 * taking it would leave less than meshLinkSealedReservePercent (10 %) of
 * the burst; Sealed and every other kind spend the whole bucket. Without
 * it a sender flooding the square on its own link emptied its
 * neighbours' buckets, and the Sealed texts it relayed were dropped there
 * -- where it was the only way in, never delivered. A hostile node that
 * labels its junk Sealed spends the whole bucket, as before: no worse.
 * **A higher floor for the history**: a served history frame is refused
 * while taking it would leave less than meshLinkHistoryFloorPercent (50 %),
 * so the band between the two floors is live Public's alone and the history
 * a newcomer is served never costs a live BEEP; a refused history frame
 * costs that newcomer that item, as the pace already accepts.
 * **Deliberately bytes**: a public packet is written whole up to 508
 * bytes, and the per-link relay share counts it as the 182-byte frames it
 * takes on the air.
 *
 * **The square's history** (a second store, CompactPacketStore as the
 * Sealed one, never sharing its bytes): a person's public BEEP (Public,
 * content Beep) this node relays or sends is kept meshPublicStoreBytes
 * (12168), one link's share by meshStoreLinkPercent, each for
 * publicFreshnessSecs from its signed sent time while the clock is
 * trusted, from its arrival otherwise -- never an announcement, an unknown
 * content kind, a call for help nor a BEEP at its last hop: **the store
 * never lengthens the reach a person chose**. When a link comes up the
 * caller writes squareHave() first, link-local: the keys this node holds,
 * then the newest it saw within publicFreshnessSecs and no longer holds.
 * The neighbour's Have is answered once in the link's life, with what it
 * lacks, newest first, **to that neighbour alone and in link-local frames,
 * never relayed** -- one frame at a time at meshPublicPushPercent of
 * meshLinkBytesPerSec (takeDue()), the first at once, **nothing more at
 * once**: a busy receiver's bucket stays for the live traffic. A served BEEP
 * is delivered once, **never relayed and never kept**, so never served on:
 * the history makes no hops. **The person's number, both ways**
 * (meshSquareHistoryBeeps, 10): at most that many newest it lacks served in
 * answer, and at most that many served taken here within
 * publicFreshnessSecs **over every link** -- three neighbours each serving
 * their newest do not make it three times; past it a served frame is
 * refused before the bucket. 0 writes no Have and answers none.
 *
 * **Public packets** (Public, PublicUrgent, and the public ephemeral range
 * 0x50-0x5F as the square's), read by their kind and their content kind in
 * clear, never opened:
 * * **Their hops by what they are** (hopLimitOf()): a person's beep
 *   meshPublicBeepHopLimit (3), a call for help meshSosHopLimit (7), a
 *   venue's announcement and any public content this build does not know
 *   meshPublicHopLimit (1), each at most meshHopLimit; a frame claiming
 *   more is read as that, written or relayed.
 * * **Last, and a share**: among the relays due, a Public one goes after
 *   every other (an urgent one first, as any urgent kind), and one link's
 *   Public relays hold at most meshPublicLinkSharePercent (25 %) of its
 *   share; past it, delivered and not relayed (notRelayedOverPublicShare).
 *   Under load the square thins and a private text still gets through.
 * * **Never stored**: flooded fresh, as a Signed beep is.
 * * **A venue's announcement**, after the seen set (a copy spends nothing):
 *   its signature verified, then its carried key's bucket spent --
 *   publicAnnouncementBurst (2) at once, one every
 *   publicAnnouncementRefillSecs (300) -- at most publicAnnouncementSenders
 *   (256) keys kept, the least recently heard forgotten. A forgery or a
 *   bucket spent is dropped whole. **Deliberately verified here**: a relay
 *   that spent a key's bucket on packets it had not checked would let
 *   anyone silence a venue by spraying junk under its key. Relayed only
 *   while setRelaysVenues( true ): consent covers relaying.
 *
 * Every number is MeshConfig's, live from the next frame (setConfig()).
 * setRelaying( false ) carries only this node's own packets: what arrives
 * is still delivered, never relayed nor stored, and the relays waiting are
 * dropped.
 *
 * **Deliberately no decision of its own beyond these numbers**: what to
 * send and to whom is the caller's, and a node that holds no key can relay
 * all the same -- it never opens what it carries.
 *
 * **Pure**: the caller passes the clock and the random draws, arms a
 * timer at nextDueMsecs() and sends what takeDue() returns.
 */
class CompactMeshRouter
{
public:
  /**
   * @brief The largest envelope this build writes: one write at the usual MTU (185) with its hop byte.
   *
   * What a sender cuts and pads to; a relay carries up to c_maxCarriedEnvelopeSize.
   */
  static constexpr qsizetype c_maxEnvelopeSize = 181;

  /**
   * @brief The largest envelope a relay carries and delivers: with its hop byte, one write at the largest MTU (508 bytes).
   *
   * **Deliberately above what this build writes**: a 6.0.0 relay stays in
   * the mesh for years, and a later build that measures a larger MTU on
   * every platform writes larger packets -- fewer pieces, fewer writes --
   * only if the relays already carry them. Anything longer is malformed.
   */
  static constexpr qsizetype c_maxCarriedEnvelopeSize = 507;

  /**
   * @brief The largest envelope this build writes of the kind kind_byte names: whole up to c_maxCarriedEnvelopeSize for Public and PublicUrgent, c_maxEnvelopeSize (cut into pieces past it) for every other.
   *
   * **Deliberately a public envelope is never cut**: a relay must see its
   * kind, its sent time and its content kind, which a piece hides.
   */
  [[nodiscard]] static constexpr qsizetype maxWrittenSizeOf( quint8 kind_byte ) noexcept;

  /**
   * @brief Whether a packet of kind_byte is kept for the links that come later.
   *
   * **A verdict for every kind this build knows, in a switch with no
   * default**: a kind added without one is a compiler warning, never a
   * silent default. A kind a later build adds is stored (the wire's rule
   * for 0x01-0x3F and 0x80-0xFF, so that 6.0.0 relays carry it for later),
   * an ephemeral one never.
   */
  [[nodiscard]] static bool isStoredKind( quint8 kind_byte ) noexcept;

  /** @brief The most pieces a message is cut into on the mesh. */
  static constexpr int c_maxPieces = 8;

  /** @brief The hop byte's hops left: its low 4 bits. */
  static constexpr quint8 c_hopsMask = 0x0F;

  /** @brief The hop byte's reserved bits: either one set makes a frame link-local. */
  static constexpr quint8 c_linkLocalBits = 0x30;

  /** @brief The bit this build writes on a link-local frame (linkLocalFrame()). */
  static constexpr quint8 c_linkLocalMark = 0x10;

  /** @brief What a frame received means to the caller. */
  struct Arrival
  {
    bool fresh{ false };     // seen for the first time, or link-local: deliver the envelope locally
    QByteArray envelope;
    int hopsLeft{ 0 };       // as it arrived; 0 for a link-local frame
    bool linkLocal{ false }; // for this node alone: never relayed nor stored
  };

  /** @brief One frame to write on some links. */
  struct Transmission
  {
    QByteArray frame;
    QList<int> links;
  };

  /** @brief What the router did since it was built. */
  struct Stats
  {
    quint64 framesIn{ 0 };
    quint64 droppedOverRate{ 0 }; // over its link's byte bucket: dropped whole, before the seen set
    quint64 droppedOverRatePublic{ 0 }; // of droppedOverRate, the live Public class (its reserve included)
    quint64 droppedOverRateHistory{ 0 }; // of droppedOverRate, a served history frame (its floor included)
    quint64 droppedOverRateSealed{ 0 }; // of droppedOverRate, every other kind
    quint64 droppedStale{ 0 };
    quint64 droppedOverSenderRate{ 0 }; // a venue's announcement past its key's bucket: dropped whole
    quint64 droppedForged{ 0 };         // a venue's announcement whose signature is not its carried key's: dropped whole
    quint64 venueBucketsEvicted{ 0 };   // a venue's bucket forgotten, the least recently heard, for a new one
    quint64 notRelayedVenuesOff{ 0 };   // a venue's announcement delivered, not relayed: venues are not relayed here    // a public packet older than publicFreshnessSecs or ahead by more than publicFutureSlackSecs, the clock trusted
    quint64 malformed{ 0 };
    quint64 droppedAsSeen{ 0 };
    quint64 deliveredLocally{ 0 };
    quint64 notRelayedAtHopZero{ 0 };
    quint64 relayed{ 0 };
    quint64 relaysCancelled{ 0 };  // relays dropped: every link up had sent the packet already
    quint64 notRelayedWhileOff{ 0 }; // with hops left, while setRelaying( false ): waiting or arriving
    quint64 notRelayedOverShare{ 0 }; // with hops left, while its link had meshPendingLinkRelays waiting already
    quint64 linkLocal{ 0 };           // frames with a reserved hop bit set: delivered, never relayed nor stored
    quint64 stored{ 0 };
    quint64 pushedToNewLinks{ 0 };
    quint64 notStoredEphemeral{ 0 }; // ephemeral packets relayed or sent, never stored
    quint64 urgentFirst{ 0 };         // urgent relays queued to go first, within their link's share
    quint64 notRelayedOverPublicShare{ 0 }; // a Public packet with hops left, while its link's public relays held meshPublicLinkSharePercent of its share
    quint64 squareKept{ 0 };          // public BEEPs kept in the square's store: relayed or sent, never served
    quint64 squareHaveSent{ 0 };      // Haves written at link-up
    quint64 squareHaveReceived{ 0 };  // Haves read from a neighbour
    quint64 squareHaveIgnored{ 0 };   // a second Have on a link: one answer in a link's life
    quint64 squareHaveWhileOff{ 0 };  // a Have not answered while setRelaying( false ): power saving serves no history
    quint64 squareServed{ 0 };        // BEEPs served in answer, one at a time at the pace
    quint64 squareServedSkipped{ 0 }; // paced ones gone from the store, their link down, heard from that link since, or relaying turned off
    quint64 squareServedToUs{ 0 };    // BEEPs a neighbour served here, fresh
    quint64 squareHaveNotAnswered{ 0 }; // a Have not answered: the person hands on no earlier BEEPs (meshSquareHistoryBeeps 0)
    quint64 squareServedOverCap{ 0 };   // served frames refused past meshSquareHistoryBeeps taken within publicFreshnessSecs, over every link
    quint64 droppedSquareFrames{ 0 }; // a Have in a routed frame, or a served frame holding anything but a public BEEP
  };

  explicit CompactMeshRouter( const MeshConfig& config = MeshConfig() );

  /** @brief Changes the numbers from the next frame on; a smaller set or store loses its oldest entries at the next one added. */
  void setConfig( const MeshConfig& config );

  [[nodiscard]] inline const MeshConfig& config() const noexcept;

  /** @brief Off, only this node's own packets go out: frames that arrive are delivered, never relayed nor stored, and the relays waiting are dropped. On by default. */
  void setRelaying( bool is_relaying );

  [[nodiscard]] inline bool isRelaying() const noexcept;

  /**
   * @brief The wall clock, as an offset from the monotonic one every call passes: epoch milliseconds = now_msecs + offset; none while this node's clock is not trusted.
   *
   * With one, a public packet whose signed sent time is older than
   * publicFreshnessSecs or ahead by more than publicFutureSlackSecs is
   * dropped before the seen set (droppedStale): not delivered, not
   * remembered, not relayed. **Deliberately nothing judged without one**: a
   * node whose clock may be wrong would drop the honest and pass the
   * replayed; the seen set alone holds then.
   */
  void setWallClockOffset( std::optional<qint64> offset_msecs ) noexcept;
  [[nodiscard]] inline const std::optional<qint64>& wallClockOffset() const noexcept;

  /** @brief Whether a venue's announcement is relayed: only while this person hears venues (off by default). A person's beep is relayed regardless. */
  inline void setRelaysVenues( bool relays_venues ) noexcept;
  [[nodiscard]] inline bool relaysVenues() const noexcept;

  /** @brief The venues' buckets kept now: at most publicAnnouncementSenders. */
  [[nodiscard]] inline qsizetype venueBuckets() const noexcept;

  /**
   * @brief A mesh link came up.
   * @param link The caller's id of the link.
   * @param now_msecs The clock, monotonic milliseconds.
   * @return The stored frames to write on it, oldest first.
   */
  [[nodiscard]] QList<QByteArray> linkUp( int link, qint64 now_msecs );

  /** @brief A mesh link went down: nothing more goes to it, the history waiting for it with it. */
  void linkDown( int link );

  /**
   * @brief The link-local frame the caller writes first on a link that came up: the keys this node need not be served, at most CompactSquareHavePayload::c_maxKeys.
   *
   * First its square store's, newest first; then the newest square BEEPs it
   * saw within publicFreshnessSecs and no longer holds -- **the store's win**
   * past the list's room. Count 0 from a newcomer that saw nothing: asking
   * for everything. Empty while meshSquareHistoryBeeps is 0, or while that
   * many served BEEPs were taken here within publicFreshnessSecs: the caller
   * writes nothing.
   */
  [[nodiscard]] QByteArray squareHave( int link, qint64 now_msecs );

  [[nodiscard]] inline qsizetype linkCount() const noexcept;

  /**
   * @brief Takes a frame from a link.
   * @param link The link it came from.
   * @param frame The frame (untrusted).
   * @param now_msecs The clock, monotonic milliseconds.
   * @param random_draw A uniformly random number: the relay's delay.
   * @return Whether to deliver its envelope; nothing for a malformed frame or one seen before.
   */
  [[nodiscard]] Arrival receive( int link, const QByteArray& frame, qint64 now_msecs, quint32 random_draw );

  /**
   * @brief Sends an envelope of this node's own, to every link at once.
   * @param envelope A whole envelope or a piece, at most c_maxEnvelopeSize bytes.
   * @param hop_limit The hops it may make beyond the first: meshHopLimit, or meshPresenceHopLimit for a presence; at most meshHopLimit.
   * @param now_msecs The clock, monotonic milliseconds.
   * @return The frame and every link up; an empty frame for an envelope that cannot travel.
   */
  [[nodiscard]] Transmission send( const QByteArray& envelope, int hop_limit, qint64 now_msecs );

  /** @brief The relays due at now_msecs, each to every link up but the one it came from; they leave the queue. */
  [[nodiscard]] QList<Transmission> takeDue( qint64 now_msecs );

  /** @brief When the next relay is due, monotonic milliseconds; -1 when none waits. */
  [[nodiscard]] qint64 nextDueMsecs() const noexcept;

  [[nodiscard]] inline qsizetype pendingRelays() const noexcept;
  [[nodiscard]] inline qsizetype storedPackets() const noexcept;
  /** @brief The bytes of the frames stored, what meshStoreBytes bounds. */
  [[nodiscard]] inline qsizetype storedBytes() const noexcept;
  [[nodiscard]] inline qsizetype seenPackets() const noexcept;
  /** @brief The square's store: its BEEPs and their bytes, what meshPublicStoreBytes bounds. */
  [[nodiscard]] inline qsizetype squarePackets() const noexcept;
  [[nodiscard]] inline qsizetype squareBytes() const noexcept;
  /** @brief Whether the square holds the envelope of key (seenKeyOf()). */
  [[nodiscard]] inline bool squareHolds( const QByteArray& key ) const;
  /** @brief The square's history waiting to be served at the pace. */
  [[nodiscard]] inline qsizetype pacedServes() const noexcept;
  [[nodiscard]] inline const Stats& stats() const noexcept;

  /** @brief The long memory beside the exact set, for a test to read. */
  [[nodiscard]] inline const MeshSeenFilter& seenFilter() const noexcept;

  /**
   * @brief A link-local frame: c_linkLocalMark, then the envelope, for one neighbour's link alone.
   * @return An empty frame for an envelope that cannot travel.
   */
  [[nodiscard]] static QByteArray linkLocalFrame( const QByteArray& envelope );

  /** @brief The deduplication key of an envelope: SHA-256 over it, the first 8 bytes. */
  [[nodiscard]] static QByteArray seenKeyOf( const QByteArray& envelope );

private:
  struct Seen
  {
    QByteArray key;
    qint64 atMsecs{ 0 };
  };

  struct PendingRelay
  {
    QByteArray key;
    QByteArray frame; // the hop byte already lowered
    int ingressLink{ 0 };
    QList<int> heardFrom; // the ingress link and every link a copy came from since: not written on
    qint64 dueMsecs{ 0 };
    bool urgent{ false }; // served before the others due with it
    bool isPublic{ false }; // a Public (not urgent) packet: served after the others due with it
  };

  struct PacedServe
  {
    int link{ 0 };
    QByteArray key;      // the BEEP, read from the square's store at its turn
    qint64 dueMsecs{ 0 };
  };

  void expire( qint64 now_msecs );
  void remember( const QByteArray& key, qint64 now_msecs );
  void storeIfCarried( const QByteArray& key, const QByteArray& envelope, const QByteArray& frame, int ingress_link, qint64 now_msecs );
  /** @brief Keeps a public BEEP in the square's store until its time: sent + publicFreshnessSecs by a trusted clock, arrival + it otherwise. */
  void keepInSquare( const QByteArray& key, const QByteArray& envelope, const QByteArray& frame, int ingress_link, qint64 now_msecs );
  /** @brief Whether envelope is a person's public BEEP: Public, its content kind Beep -- what the square keeps and serves. */
  [[nodiscard]] static bool isSquareBeep( const QByteArray& envelope ) noexcept;
  /** @brief Whether a kind byte is the square's class: Public, or the public ephemeral range. */
  [[nodiscard]] static bool isPublicClass( quint8 kind_byte ) noexcept;
  /** @brief A neighbour's Have, read once per link: what it lacks queued at the pace, newest first, the first due now. */
  /** @brief Notes a square BEEP delivered here (live, sent or served) in m_squareSeen: the newest c_maxKeys, for squareHave(). */
  void noteSquareSeen( const QByteArray& envelope, const QByteArray& key, qint64 now_msecs );
  void answerSquareHave( int link, const QByteArray& envelope, qint64 now_msecs );
  /** @brief The served BEEPs taken here fresh within publicFreshnessSecs, over every link; the older ones forgotten first. */
  [[nodiscard]] qsizetype servedTakenWithinFreshness( qint64 now_msecs );
  /** @brief A BEEP a neighbour served from its store: delivered once, never relayed, never kept. */
  [[nodiscard]] Arrival receiveServed( int link, const QByteArray& envelope, qint64 now_msecs );
  /** @brief A kept BEEP as it is served: the link-local mark alone, then the envelope. */
  [[nodiscard]] static QByteArray servedFrameOf( const CompactPacketStore::Entry& entry );
  /** @brief A copy of key came from link: the history waiting for that link does not serve it. */
  void dropPacedHeard( int link, const QByteArray& key );
  [[nodiscard]] bool isSeen( const QByteArray& key, qint64 now_msecs );
  [[nodiscard]] qint64 seenMsecs() const noexcept;
  /** @brief The units of the relays waiting that came from link (frameUnitsOf()); only the Public ones when public_only. */
  [[nodiscard]] qsizetype pendingUnitsFrom( int link, bool public_only = false ) const noexcept;
  /**
   * @brief Whether a venue's announcement may pass: its signature verified (a relay spends a key's bucket on that key's own packets only), then its key's bucket spent.
   * @return False, counted, for a forgery or a bucket spent.
   */
  [[nodiscard]] bool admitAnnouncement( const QByteArray& envelope, qint64 now_msecs );
  /** @brief Whether envelope is a public packet stale or from the future by the trusted wall clock (setWallClockOffset()); false with none. */
  [[nodiscard]] bool isStale( const QByteArray& envelope, qint64 now_msecs ) const noexcept;
  /** @brief The hops envelope may make beyond the first, by what it is: meshHopLimit, or a public kind's own limit within it. */
  [[nodiscard]] int hopLimitOf( const QByteArray& envelope ) const noexcept;
  /** @brief How many of the 182-byte frames this build writes the frame takes on the air, at least one: the unit of the per-link relay share. */
  [[nodiscard]] static qsizetype frameUnitsOf( const QByteArray& frame ) noexcept;

  MeshConfig m_config;
  bool m_isRelaying{ true };
  QSet<int> m_links;
  QSet<QByteArray> m_seen;
  QList<Seen> m_seenOrder; // oldest first
  MeshSeenFilter m_seenFilter; // what m_seen let go for its count
  std::optional<qint64> m_wallClockOffsetMsecs; // see setWallClockOffset()
  bool m_relaysVenues{ false }; // see setRelaysVenues()
  struct VenueBucket
  {
    ByteTokenBucket bucket; // in seconds of refill: an announcement costs publicAnnouncementRefillSecs, one is gained a second
    qint64 lastHeardMsecs{ 0 };
  };
  QHash<QByteArray, VenueBucket> m_venueBuckets; // by the venue's carried key
  QHash<int, ByteTokenBucket> m_linkBuckets; // by ingress link, made at its first frame, forgotten when it goes down
  QList<PendingRelay> m_pending;
  CompactPacketStore m_store;       // Sealed packets and pieces, for every link that comes up
  CompactPacketStore m_squareStore; // public BEEPs, for a neighbour that asks
  QList<PacedServe> m_paced;        // the square's history due one frame at a time
  QSet<int> m_haveAnswered;         // links whose Have was answered: once in a link's life
  QList<qint64> m_servedTakenMsecs; // when each served BEEP was taken fresh, oldest first: the person's number counts them all
  QList<Seen> m_squareSeen;         // the newest square BEEPs delivered here, by arrival: the seen set can neither be listed nor tell what is public
  Stats m_stats;
};

// Inline Functions
inline const MeshConfig& CompactMeshRouter::config() const noexcept { return m_config; }
inline bool CompactMeshRouter::isRelaying() const noexcept { return m_isRelaying; }
inline const std::optional<qint64>& CompactMeshRouter::wallClockOffset() const noexcept { return m_wallClockOffsetMsecs; }
inline void CompactMeshRouter::setRelaysVenues( bool relays_venues ) noexcept { m_relaysVenues = relays_venues; }
inline bool CompactMeshRouter::relaysVenues() const noexcept { return m_relaysVenues; }
inline qsizetype CompactMeshRouter::venueBuckets() const noexcept { return m_venueBuckets.size(); }
inline qsizetype CompactMeshRouter::linkCount() const noexcept { return m_links.size(); }
inline qsizetype CompactMeshRouter::pendingRelays() const noexcept { return m_pending.size(); }
inline qsizetype CompactMeshRouter::storedPackets() const noexcept { return m_store.size(); }
inline qsizetype CompactMeshRouter::storedBytes() const noexcept { return m_store.bytes(); }
inline qsizetype CompactMeshRouter::squarePackets() const noexcept { return m_squareStore.size(); }
inline qsizetype CompactMeshRouter::squareBytes() const noexcept { return m_squareStore.bytes(); }
inline bool CompactMeshRouter::squareHolds( const QByteArray& key ) const { return m_squareStore.contains( key ); }
inline qsizetype CompactMeshRouter::pacedServes() const noexcept { return m_paced.size(); }
inline qsizetype CompactMeshRouter::seenPackets() const noexcept { return m_seen.size(); }
inline const CompactMeshRouter::Stats& CompactMeshRouter::stats() const noexcept { return m_stats; }
inline const MeshSeenFilter& CompactMeshRouter::seenFilter() const noexcept { return m_seenFilter; }
constexpr qsizetype CompactMeshRouter::maxWrittenSizeOf( quint8 kind_byte ) noexcept
{
  return kind_byte == static_cast<quint8>( CompactEnvelopeKind::Public ) || kind_byte == static_cast<quint8>( CompactEnvelopeKind::PublicUrgent )
           ? c_maxCarriedEnvelopeSize : c_maxEnvelopeSize;
}

#endif // MM_COMPACTMESHROUTER_H
