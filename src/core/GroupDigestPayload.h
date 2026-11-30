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

#ifndef MM_GROUPDIGESTPAYLOAD_H
#define MM_GROUPDIGESTPAYLOAD_H

#include <QByteArray>
#include <QMap>
#include <QMetaType>
#include <QUuid>

/**
 * @class GroupDigestPayload
 * @brief Network payload carried by a Message::Type::GroupDigest message: each group the sender shares with the receiver, and its GroupDigest.
 *
 * Posted once at connect in place of one snapshot per shared group: the
 * receiver asks (GroupRequestPayload) only for the groups whose digest
 * differs from its own, or that it does not hold. **Lists only the groups
 * the receiver is a member of in the sender's view**, as the snapshots it
 * replaces: a group's uuid, and how many there are, never reach anyone
 * else.
 *
 * Format 1: a quint16 count, then count entries of a group uuid and its
 * GroupDigest::c_size digest bytes. **A reader keeps the first
 * maxGroups()**: the entries past it are read and dropped, never the
 * payload.
 */
class GroupDigestPayload
{
public:
  /** @brief Constructs an empty digest. */
  GroupDigestPayload() = default;

  /**
   * @brief Constructs a digest of the groups given.
   * @param digests Each group's uuid and its GroupDigest; a writer sends at most maxGroups() of them.
   */
  explicit GroupDigestPayload( const QMap<QUuid, QByteArray>& digests );

  /** @brief Each group's uuid and its digest. */
  [[nodiscard]] inline const QMap<QUuid, QByteArray>& digests() const noexcept;

  /** @brief The most groups one digest names, and what a reader keeps: more than a node ever shares with one peer. */
  [[nodiscard]] static qsizetype maxGroups() noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   *
   * Trailing bytes are ignored: a later format may append a field.
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is truncated.
   * @return Reconstructed GroupDigestPayload; default-constructed on failure.
   */
  [[nodiscard]] static GroupDigestPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QMap<QUuid, QByteArray> m_digests;
};

// Inline Functions
inline const QMap<QUuid, QByteArray>& GroupDigestPayload::digests() const noexcept { return m_digests; }

Q_DECLARE_METATYPE( GroupDigestPayload )

#endif // MM_GROUPDIGESTPAYLOAD_H
