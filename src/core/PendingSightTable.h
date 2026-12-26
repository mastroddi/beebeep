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


#ifndef MM_PENDINGSIGHTTABLE_H
#define MM_PENDINGSIGHTTABLE_H

#include "CoreTypes.h"
#include "LinkByeReason.h"
#include "Message.h"
#include "NetworkAddress.h"
#include "SightPeer.h"

#include <QHash>
#include <QList>
#include <QString>

#include <optional>

/**
 * @class PendingSightTable
 * @brief The linked peers whose circles have not been judged yet: what their links brought, kept until their UserPreferences say whether they are in sight.
 *
 * A peer linked for the first time (no link of it was up) is not shown,
 * not Online and asked nothing until the circles it declares say it is in
 * sight: its entry keeps **how its links arrived** (the facts Core needs
 * to run the arrival once it is admitted), **what it sent meanwhile**
 * (held, delivered in order on admission, dropped on refusal) and **a
 * deadline** for its declaration. A refused entry stays until its links
 * are gone, so that what still arrives on them is discarded.
 *
 * **Per user and key** (SightPeer): another key under a person's uuid
 * waits, is refused and runs out of time on its own, and never holds the
 * person back nor has them refused with it.
 *
 * **A plain container**: Core judges (CircleSight) and acts; this only
 * remembers. **Bounded**: one entry per peer and key with a live link (c_maxOtherKeys), at most
 * c_maxHeldMessages messages and the bytes Core allows each -- one more
 * is the sender's fault and hold() says so; the bytes of every entry
 * together are counted here, for Core to keep under its total
 * (largestHolder()).
 */
class PendingSightTable
{
public:
  /** @brief How a network link reached a peer, as NetworkManager::peerConnected() said it: what Core runs on admission. */
  struct NetworkArrival
  {
    NetworkAddress address;                /**< The peer's address on that link. */
    bool wasOutboundDial{ false };         /**< We dialed it. */
    bool viaDiscovery{ false };            /**< The dial answered an Announce. */
    bool dialedForQueuedMessages{ false }; /**< The dial was for messages waiting in the outbox. */
    QString dialedHostName;                /**< The host name the dial looked up, if any. */
    bool dialedByHand{ false };            /**< The user (or the administrator's file) asked for the dial. */
    bool dialedForUnicastAnnounce{ false };/**< The dial answered an Announce addressed to us alone. */
  };

  /** @brief Where an entry stands. */
  enum class State : quint8 {
    Waiting, /**< Its declaration has not arrived yet. */
    Refused  /**< Judged out of sight (or silent): its links are closing. */
  };

  /** @brief What hold() did with a message. */
  enum class Hold : quint8 {
    Held,        /**< Kept, to be delivered on admission. */
    Full,        /**< Not kept: the peer sent more than c_maxHeldMessages before declaring itself. */
    TooManyBytes /**< Not kept: the peer's held bytes would pass the bound Core gave. */
  };

  /** @brief One peer's entry. */
  /**
   * @struct HeldMessage
   * @brief One message a held peer sent, with how it came: what the choke point reads of a relayed one is kept with it.
   */
  struct HeldMessage
  {
    Message message;
    bool relayed{ false };        /**< It came inside a Relay envelope from this peer as its origin. */
    bool plaintextRelay{ false }; /**< That envelope was in clear: its origin only claimed. */
  };

  struct Entry
  {
    State state{ State::Waiting };
    bool minted{ false };                   /**< Its user row was made by this link: never seen before, forgotten if never admitted. */
    qint64 deadlineMsecs{ 0 };              /**< Monotonic: Waiting, when its silence ends the links; Refused, when the entry goes even if a link lingers. */
    bool declarationSent{ false };          /**< Our SightDeclaration went out on its first link. */
    LinkByeReason refusal{ LinkByeReason::Unspecified }; /**< Refused: the reason its links closed with, for a link that comes up after. */
    std::optional<NetworkArrival> network;  /**< Its network links' arrival, while one is up. */
    bool bluetooth{ false };                /**< A Bluetooth link of it is up. */
    QList<HeldMessage> held;                /**< What it sent before its declaration, in order, each with how it came. */
    qint64 heldBytes{ 0 };                  /**< The size on the wire of what held keeps. */
    int linksToCome{ 0 };                   /**< Links whose identity was resolved and that are not up yet: they come up on the row this entry keeps. */
    quint64 openedOrder{ 0 };               /**< Counts up with each open(): the smaller, the longer it has waited. */
  };

  /**
   * @brief How many messages a peer may send before its declaration: as many as a link holds before its identity.
   *
   * **The same bound as a link's own before its identity is proven**: a
   * peer of this build sends its UserPreferences first, so only the order
   * across two links can put anything ahead of them -- a handful at most.
   */
  static constexpr int c_maxHeldMessages = 64;

  /**
   * @brief How many keys other than the pinned one a person's uuid may be linked under at once, held or admitted: the next is refused.
   *
   * **Never the pinned key**: whoever fills this with keys of their own
   * must not keep the person out. One is a reinstall; the rest is room for
   * links of it that overlap.
   */
  static constexpr int c_maxOtherKeys = 4;

  PendingSightTable() = default;

  /**
   * @brief Starts waiting for its declaration; a no-op when it is already here.
   * @param peer The peer's installation-local id, as the other calls take it.
   * @param minted Its user row was made for this link.
   * @param deadline_msecs Monotonic milliseconds when its silence ends the wait.
   */
  void open( const SightPeer& peer, bool minted, qint64 deadline_msecs );

  /** @brief Whether peer has an entry, Waiting or Refused. */
  [[nodiscard]] inline bool contains( const SightPeer& peer ) const noexcept { return m_entries.contains( peer ); }

  /** @brief Whether peer waits for its declaration. */
  [[nodiscard]] bool isWaiting( const SightPeer& peer ) const noexcept;

  /** @brief Whether peer has an entry whose user row was made by its link. */
  [[nodiscard]] bool isMinted( const SightPeer& peer ) const noexcept;

  /** @brief Whether peer was refused and its links are closing. */
  [[nodiscard]] bool isRefused( const SightPeer& peer ) const noexcept;

  /** @brief A link of peer had its identity resolved: it is to come up (noteLinkUp()), whatever ends meanwhile. A no-op without an entry. */
  void noteLinkToCome( const SightPeer& peer );

  /** @brief A link noteLinkToCome() told of is up. */
  void noteLinkUp( const SightPeer& peer );

  /**
   * @brief Starts afresh, for the links still to come, what entry was when its last link ended.
   *
   * **Afresh, never as it stood**: a link that comes up on a refused entry
   * would be closed without our declaration, and on one that already sent
   * it would never be given it.
   * @param peer Whose it was; a no-op when it has an entry.
   * @param gone What noteTransportGone() returned.
   * @param deadline_msecs When the wait ends, for a link that never comes too.
   */
  void openAgain( const SightPeer& peer, const Entry& gone, qint64 deadline_msecs );

  /** @brief A network link of peer is up: what Core runs on admission (the latest arrival replaces an earlier one). */
  void noteNetworkArrival( const SightPeer& peer, const NetworkArrival& arrival );

  /** @brief A Bluetooth link of peer is up. */
  void noteBluetoothArrival( const SightPeer& peer );

  /**
   * @brief Whether our SightDeclaration is still to be sent to peer, marking it sent.
   * @return True only the first time it is asked for a Waiting entry.
   */
  [[nodiscard]] bool takeDeclarationToSend( const SightPeer& peer );

  /**
   * @brief Keeps message, from peer while it waits, for its admission.
   * @param peer A Waiting entry; any other is answered Full.
   * @param message What it sent.
   * @param message_bytes Its size on the wire, which the bounds count.
   * @param bytes_per_peer_max The most peer may hold, in bytes.
   * @param relayed True for one that came inside a Relay envelope, replayed as such on admission.
   * @param plaintext_relay True when that envelope was in clear.
   * @return Held; Full when it already holds c_maxHeldMessages; TooManyBytes when it would pass bytes_per_peer_max (message dropped either way).
   */
  [[nodiscard]] Hold hold( const SightPeer& peer, const Message& message, qint64 message_bytes, qint64 bytes_per_peer_max, bool relayed = false,
                           bool plaintext_relay = false );

  /**
   * @brief Marks peer refused: what it held is dropped and what still arrives is discarded until its links are gone.
   * @param peer An entry that exists or not: a peer with none is given a Refused one.
   * @param reason What its links close with.
   * @param deadline_msecs When the entry goes even if a link lingers.
   */
  void refuse( const SightPeer& peer, LinkByeReason reason, qint64 deadline_msecs );

  /** @brief Removes its entry and returns it; std::nullopt when it has none. */
  [[nodiscard]] std::optional<Entry> take( const SightPeer& peer );

  /**
   * @brief One of its transports went down.
   * @param peer The peer whose link ended.
   * @param bluetooth Which one: Bluetooth, or the network.
   * @return Its entry, removed, when no link of it is left; std::nullopt otherwise (or when it has no entry).
   */
  [[nodiscard]] std::optional<Entry> noteTransportGone( const SightPeer& peer, bool bluetooth );

  /** @brief A copy of its entry; std::nullopt when it has none. */
  [[nodiscard]] std::optional<Entry> entry( const SightPeer& peer ) const;

  /** @brief Every peer waiting for its declaration, in no particular order. */
  [[nodiscard]] QList<SightPeer> waiting() const;

  /** @brief The entries whose deadline has passed, in no particular order -- on Core's tick, no timer per entry. */
  [[nodiscard]] QList<SightPeer> due( qint64 now_msecs ) const;

  /** @brief The keys user_id has an entry under, in the order they were opened. */
  [[nodiscard]] inline QList<QByteArray> keysOf( VNumber user_id ) const { return m_keysOf.value( user_id ); }

  /** @brief Whether user_id's row was made by one of the links held here, none of them admitted: nobody to show yet. */
  [[nodiscard]] bool isUserMinted( VNumber user_id ) const;

  /** @brief peer's entry answers for the row from now on, or no longer does. */
  void setMinted( const SightPeer& peer, bool minted );

  /** @brief peer's entry is under new_key from now on: only for links that prove no key, whose key is the pin. A no-op without one, or when new_key has its own. */
  void rekey( const SightPeer& peer, const QByteArray& new_key );

  /** @brief How many entries there are. */
  [[nodiscard]] inline int size() const noexcept { return static_cast<int>( m_entries.size() ); }

  /** @brief The bytes every entry holds together. */
  [[nodiscard]] inline qint64 heldBytes() const noexcept { return m_heldBytes; }

  /** @brief The bytes peer holds; 0 when it has no entry. */
  [[nodiscard]] qint64 heldBytesOf( const SightPeer& peer ) const noexcept;

  /**
   * @brief The Waiting peer holding the most bytes, the one waiting longest among equals; std::nullopt when none holds any.
   *
   * **Deliberately the largest, never the oldest message**: whoever fills
   * the total pays for it, and a peer of this build, which declares its
   * circles first, holds a handful of small messages at most.
   */
  [[nodiscard]] std::optional<SightPeer> largestHolder() const noexcept;

private:
  /** @brief Takes entry's held bytes out of the total, emptying what it holds. */
  void dropHeld( Entry& entry ) noexcept;

  QHash<SightPeer, Entry> m_entries; /**< Bounded as the class comment says. */
  QHash<VNumber, QList<QByteArray>> m_keysOf; /**< Derived from m_entries, kept in step by open(), take() and rekey(). */
  qint64 m_heldBytes{ 0 };         /**< The sum of every entry's heldBytes. */
  quint64 m_nextOpenedOrder{ 0 };  /**< The next entry's openedOrder. */
};

#endif // MM_PENDINGSIGHTTABLE_H
