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

#ifndef MM_BLUETOOTHRECOGNITION_H
#define MM_BLUETOOTHRECOGNITION_H

#include "CompactPairKeysCache.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QUuid>

/**
 * @class BluetoothRecognition
 * @brief Who a presence read over Bluetooth is from, and the presence this device serves for the contacts allowed to recognise it.
 *
 * A presence is a Tagged envelope around a CompactPresencePayload: sixteen
 * slots, each a MAC only one contact can check, over the content -- the
 * common time slot, its validity and the beacon id of the advertisement it
 * stands behind. Both directions need the same pair keys: the cache given
 * at construction, which the mesh's inbox and the private messages' uuids
 * share, so each pair is derived once.
 *
 * A presence read is a contact's only when, all together:
 * * one of its slots is that contact's (their pinned key, the caller's
 *   list: blocked users already left out);
 * * its beacon id is the one it was read behind -- a recorded presence
 *   cannot vouch for another advertisement. **Deliberately not checked for
 *   a device that puts no beacon id on the air** (an iPhone): known by its
 *   address, it carries its own beacon id inside, which nothing on the air
 *   can be compared with;
 * * its time slot is not older than the last one accepted from that
 *   contact, nor past its validity at now. A wrong clock only loses or
 *   keeps a hint: a presence never decides more.
 *
 * Not Smart: it carries out the caller's choice of recipients
 * (SmartPresenceSlots) and recognises by mechanical checks.
 */
class BluetoothRecognition
{
public:
  /** @brief A user whose pinned X25519 key a slot may be checked against, or tagged for. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Contact
  {
    QUuid user;
    QByteArray identityKey; /**< The pinned 32-byte X25519 key. */
  };

  /** @brief Keeps a reference to keys, which must outlive this instance. */
  explicit BluetoothRecognition( CompactPairKeysCache& keys );

  BluetoothRecognition( const BluetoothRecognition& ) = delete;
  BluetoothRecognition& operator=( const BluetoothRecognition& ) = delete;
  BluetoothRecognition( BluetoothRecognition&& ) = delete;
  BluetoothRecognition& operator=( BluetoothRecognition&& ) = delete;

  /**
   * @brief Whose presence was read behind key.
   * @param key BluetoothBeaconMap::keyOf() of the sighting: a beacon id, or a device key.
   * @param presence The value read (untrusted).
   * @param contacts Whom a slot may be from.
   * @param now_time_slot CompactTimeSlot::at() of now.
   * @return The contact; a null uuid for a stranger, a stale or expired presence, or one bound to another beacon id.
   */
  [[nodiscard]] QUuid recognise( const QByteArray& key, const QByteArray& presence, const QList<Contact>& contacts, quint64 now_time_slot );

  /**
   * @brief The presence this device serves behind beacon_id: a slot for each of recipients, at most CompactTaggedPayload::c_slotCount, the rest random.
   * @param beacon_id The beacon id the slots cover: the one this device's advertisement carries until the next rotation.
   * @param time_slot CompactTimeSlot::at() of now: what makes an older presence stale to its receiver.
   * @param validity_minutes How long the presence holds from its time slot.
   * @param recipients Whom a slot is made for, in order; one whose pair keys cannot be derived gets none, and those past CompactTaggedPayload::c_slotCount are left out.
   * @param hop_limit The hop byte it is flooded with, written inside (0 for the one read directly).
   * @return The Tagged envelope; empty when beacon_id is not CompactPresencePayload::c_beaconIdSize bytes.
   */
  [[nodiscard]] QByteArray presenceFor( const QByteArray& beacon_id, quint64 time_slot, quint16 validity_minutes, const QList<Contact>& recipients,
                                        quint8 hop_limit = 0 );

  /** @brief Drops user's pair keys (in the shared cache too) and last time slot: removed, blocked or re-keyed. */
  void forget( const QUuid& user );

private:
  CompactPairKeysCache& m_keys;
  QHash<QUuid, quint64> m_lastTimeSlot; /**< One per contact recognised; forget() bounds it with the user rows. */
};

#endif // MM_BLUETOOTHRECOGNITION_H
