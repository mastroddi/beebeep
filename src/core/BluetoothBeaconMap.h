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

#ifndef MM_BLUETOOTHBEACONMAP_H
#define MM_BLUETOOTHBEACONMAP_H

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QUuid>

#include <optional>

/**
 * @class BluetoothBeaconMap
 * @brief What this device knows of each beacon id heard over Bluetooth: not read yet, being read, a stranger's, or a contact's.
 *
 * A beacon id is 16 random bytes a device puts on the air for one
 * rotation; only the presence read behind it says whose it is. Each one is
 * read once: a contact's maps to them until it expires, a stranger's is
 * remembered so it is not read again. A device putting no beacon id on
 * the air (an iPhone) is known by its device key instead -- its address,
 * random and renewed too -- and read again when that entry expires.
 *
 * **An entry lives one rotation from when it was first heard**: the
 * beacon id cannot have been on the air longer than that, so whatever
 * hears it after is a new rotation's, read again. The map holds at most
 * setLimits()' entries, the least recently heard dropped first: strangers
 * walking by cannot grow it.
 *
 * **A failed read is tried again, not given up**: a dial over Bluetooth
 * often fails once, and a contact marked a stranger would stay unknown for
 * a whole rotation; the next try waits the retry pause, so a device that
 * always fails costs one dial per pause, not one per advertisement.
 *
 * **Pure**: the caller passes the clock.
 */
class BluetoothBeaconMap
{
public:
  /** @brief Where a beacon id stands. Local-only: no explicit values. */
  enum class State
  {
    Unread,     /**< Heard, waiting for its read (or its retry). */
    Reading,    /**< A read is in flight. */
    Stranger,   /**< Read: nobody this device recognises. */
    Recognised  /**< Read: owner's. */
  };

  /** @brief One beacon id. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Entry
  {
    QByteArray key;              /**< keyOf(). */
    QString deviceKey;           /**< The address it was last heard from: what a dial needs. */
    State state{ State::Unread };
    QUuid owner;                 /**< Recognised: whose. */
    QByteArray ownerStaticKey;   /**< Recognised: the owner's pinned static key, for an IK dial; empty when the owner has none. */
    int rssi{ 0 };               /**< As last heard, dBm. */
    qint64 firstHeardMsecs{ 0 };
    qint64 lastHeardMsecs{ 0 };
    qint64 readNotBeforeMsecs{ 0 }; /**< Unread: no read before this. */
    bool hasNoMesh{ false };        /**< Its device never confirmed a mesh subscription: not dialed for the mesh again in this rotation. */
    qint64 meshNotBeforeMsecs{ 0 }; /**< No dial for the mesh before this. */
    int failures{ 0 };              /**< Dials of it failed in a row, a read's or the mesh's: each doubles the pause (retryPauseMsecs()). */
  };

  /** @brief The key of a sighting: the beacon id, or the device key of a device that puts none on the air. */
  [[nodiscard]] static QByteArray keyOf( const QByteArray& beacon_id, const QString& device_key );

  /** @brief Whether key is a device key keyOf() made for a device that puts no beacon id on the air. */
  [[nodiscard]] static bool isDeviceKey( const QByteArray& key );

  /**
   * @brief Sets how long an entry lives, how many are kept, and the pause before a failed read is tried again.
   *
   * Live: a smaller maximum drops the least recently heard at the next insertion.
   */
  void setLimits( qint64 lifetime_msecs, int max_entries, qint64 retry_msecs ) noexcept;

  /**
   * @brief The pause after failures dials of a key failed in a row: the retry pause, doubled at each failure after the
   * first, at most an entry's lifetime (one rotation).
   *
   * **Deliberately growing**: a flat pause dialed a device that refuses every dial -- BlueZ with
   * a link of that device's up -- every 8 s for as long as it was heard, and each dial made a phone rebuild its
   * advertiser under a new address.
   */
  [[nodiscard]] qint64 retryPauseMsecs( int failures ) const noexcept;

  /** @brief A link with key's device came up (a mesh link joined, an accepted link said its beacon id): its pause starts again from the first. */
  void linked( const QByteArray& key );

  /** @brief Notes a sighting, adding an Unread entry for a key never heard; returns the entry as it stands now. */
  Entry heard( const QByteArray& beacon_id, const QString& device_key, int rssi, qint64 now_msecs );

  /** @brief Whether key is Unread and past its retry pause: a read is wanted. */
  [[nodiscard]] bool wantsRead( const QByteArray& key, qint64 now_msecs ) const;

  /** @brief A read of key is in flight. A no-op for an unknown key. */
  void startReading( const QByteArray& key );

  /** @brief key's read said owner, whose pinned static key is owner_static_key. A no-op for a key no longer held (expired, dropped). */
  void setOwner( const QByteArray& key, const QUuid& owner, const QByteArray& owner_static_key = QByteArray() );

  /** @brief key's read matched nobody. A no-op for a key no longer held. */
  void setStranger( const QByteArray& key );

  /** @brief key's device answered with no BeeBEEP service, just before its readFailed(): the pause is at least four times the first one, and doubles from there. */
  void readFoundNoService( const QByteArray& key );

  /** @brief key's read failed (no answer, an empty value): Unread again, tried after the retry pause. */
  void readFailed( const QByteArray& key, qint64 now_msecs );

  /** @brief Whether key may be dialed or kept for the mesh now: held, never refused the mesh, past the pause after a mesh link that failed. */
  [[nodiscard]] bool wantsMeshLink( const QByteArray& key, qint64 now_msecs ) const;
  /** @brief key's mesh link failed or went (no link, refused, closed): not tried again before the retry pause. A no-op for a key no longer held. */
  void meshLinkFailed( const QByteArray& key, qint64 now_msecs );
  /** @brief key's device never confirmed a mesh subscription: not dialed for the mesh again while key lives. A no-op for a key no longer held. */
  void setNoMesh( const QByteArray& key );
  /** @brief Forgets every entry owned by owner -- a contact removed, blocked or with a new key: heard again, they are read again. */
  void forgetOwner( const QUuid& owner );

  [[nodiscard]] std::optional<Entry> entry( const QByteArray& key ) const;

  /** @brief The device key owner's most recently heard entry was heard from; empty when none. */
  [[nodiscard]] QString deviceKeyOf( const QUuid& owner ) const;

  /** @brief The key of the most recently heard entry heard from device_key; empty when none. */
  [[nodiscard]] QByteArray keyAt( const QString& device_key ) const;
  /** @brief Drops the entries a lifetime old. @return Them. */
  [[nodiscard]] QList<Entry> expire( qint64 now_msecs );

  [[nodiscard]] int size() const noexcept;

private:
  /** @brief Drops the least recently heard entries until one more fits. */
  void makeRoom();

  QHash<QByteArray, Entry> m_entries;
  qint64 m_lifetimeMsecs{ 900000 };
  int m_maxEntries{ 1000 };
  qint64 m_retryMsecs{ 8000 };
};

#endif // MM_BLUETOOTHBEACONMAP_H
