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
 * **A plain container**: Core judges (CircleSight) and acts; this only
 * remembers. **Bounded**: one entry per peer with a live link, at most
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
    bool preferencesSent{ false };          /**< Ours went out on its first link. */
    LinkByeReason refusal{ LinkByeReason::Unspecified }; /**< Refused: the reason its links closed with, for a link that comes up after. */
    std::optional<NetworkArrival> network;  /**< Its network links' arrival, while one is up. */
    bool bluetooth{ false };                /**< A Bluetooth link of it is up. */
    QList<HeldMessage> held;                /**< What it sent before its declaration, in order, each with how it came. */
    qint64 heldBytes{ 0 };                  /**< The size on the wire of what held keeps. */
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

  PendingSightTable() = default;

  /**
   * @brief Starts waiting for user_id's declaration; a no-op when it is already here.
   * @param user_id The peer's installation-local id, as the other calls take it.
   * @param minted Its user row was made for this link.
   * @param deadline_msecs Monotonic milliseconds when its silence ends the wait.
   */
  void open( VNumber user_id, bool minted, qint64 deadline_msecs );

  /** @brief Whether user_id has an entry, Waiting or Refused. */
  [[nodiscard]] inline bool contains( VNumber user_id ) const noexcept { return m_entries.contains( user_id ); }

  /** @brief Whether user_id waits for its declaration. */
  [[nodiscard]] bool isWaiting( VNumber user_id ) const noexcept;

  /** @brief Whether user_id has an entry whose user row was made by its link. */
  [[nodiscard]] bool isMinted( VNumber user_id ) const noexcept;

  /** @brief Whether user_id was refused and its links are closing. */
  [[nodiscard]] bool isRefused( VNumber user_id ) const noexcept;

  /** @brief A network link of user_id is up: what Core runs on admission (the latest arrival replaces an earlier one). */
  void noteNetworkArrival( VNumber user_id, const NetworkArrival& arrival );

  /** @brief A Bluetooth link of user_id is up. */
  void noteBluetoothArrival( VNumber user_id );

  /**
   * @brief Whether our preferences are still to be sent to user_id, marking them sent.
   * @return True only the first time it is asked for a Waiting entry.
   */
  [[nodiscard]] bool takePreferencesToSend( VNumber user_id );

  /**
   * @brief Keeps message, from user_id while it waits, for its admission.
   * @param user_id A Waiting entry; any other is answered Full.
   * @param message What it sent.
   * @param message_bytes Its size on the wire, which the bounds count.
   * @param bytes_per_peer_max The most user_id may hold, in bytes.
   * @param relayed True for one that came inside a Relay envelope, replayed as such on admission.
   * @param plaintext_relay True when that envelope was in clear.
   * @return Held; Full when it already holds c_maxHeldMessages; TooManyBytes when it would pass bytes_per_peer_max (message dropped either way).
   */
  [[nodiscard]] Hold hold( VNumber user_id, const Message& message, qint64 message_bytes, qint64 bytes_per_peer_max, bool relayed = false,
                           bool plaintext_relay = false );

  /**
   * @brief Marks user_id refused: what it held is dropped and what still arrives is discarded until its links are gone.
   * @param user_id An entry that exists or not: a peer with none is given a Refused one.
   * @param reason What its links close with.
   * @param deadline_msecs When the entry goes even if a link lingers.
   */
  void refuse( VNumber user_id, LinkByeReason reason, qint64 deadline_msecs );

  /** @brief Removes user_id's entry and returns it; std::nullopt when it has none. */
  [[nodiscard]] std::optional<Entry> take( VNumber user_id );

  /**
   * @brief One of user_id's transports went down.
   * @param user_id The peer whose link ended.
   * @param bluetooth Which one: Bluetooth, or the network.
   * @return Its entry, removed, when no link of it is left; std::nullopt otherwise (or when it has no entry).
   */
  [[nodiscard]] std::optional<Entry> noteTransportGone( VNumber user_id, bool bluetooth );

  /** @brief A copy of user_id's entry; std::nullopt when it has none. */
  [[nodiscard]] std::optional<Entry> entry( VNumber user_id ) const;

  /** @brief Every peer waiting for its declaration, in no particular order. */
  [[nodiscard]] QList<VNumber> waiting() const;

  /** @brief The entries whose deadline has passed, in no particular order -- on Core's tick, no timer per entry. */
  [[nodiscard]] QList<VNumber> due( qint64 now_msecs ) const;

  /** @brief How many peers have an entry. */
  [[nodiscard]] inline int size() const noexcept { return static_cast<int>( m_entries.size() ); }

  /** @brief The bytes every entry holds together. */
  [[nodiscard]] inline qint64 heldBytes() const noexcept { return m_heldBytes; }

  /** @brief The bytes user_id holds; 0 when it has no entry. */
  [[nodiscard]] qint64 heldBytesOf( VNumber user_id ) const noexcept;

  /**
   * @brief The Waiting peer holding the most bytes, the one waiting longest among equals; ID_INVALID when none holds any.
   *
   * **Deliberately the largest, never the oldest message**: whoever fills
   * the total pays for it, and a peer of this build, which declares its
   * circles first, holds a handful of small messages at most.
   */
  [[nodiscard]] VNumber largestHolder() const noexcept;

private:
  /** @brief Takes entry's held bytes out of the total, emptying what it holds. */
  void dropHeld( Entry& entry ) noexcept;

  QHash<VNumber, Entry> m_entries; /**< Bounded as the class comment says. */
  qint64 m_heldBytes{ 0 };         /**< The sum of every entry's heldBytes. */
  quint64 m_nextOpenedOrder{ 0 };  /**< The next entry's openedOrder. */
};

#endif // MM_PENDINGSIGHTTABLE_H
