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

#ifndef MM_GROUPREQUESTPAYLOAD_H
#define MM_GROUPREQUESTPAYLOAD_H

#include <QByteArray>
#include <QList>
#include <QMetaType>
#include <QUuid>

/**
 * @class GroupRequestPayload
 * @brief Network payload carried by a Message::Type::GroupRequest message: the groups whose snapshot the sender asks for.
 *
 * The answer to a GroupDigestPayload, naming every group whose digest
 * differs from the asker's own or that the asker does not hold: one frame
 * for all of them. Each is answered with a Message::Type::Group snapshot,
 * only for a group the asker is a member of in the answerer's view.
 *
 * Format 1: a quint16 count, then count group uuids. **A reader keeps the
 * first maxGroups()**: the uuids past it are read and dropped, never the
 * payload.
 */
class GroupRequestPayload
{
public:
  /** @brief Constructs an empty request. */
  GroupRequestPayload() = default;

  /**
   * @brief Constructs a request for group_uuids' snapshots.
   * @param group_uuids The groups asked for; a writer sends at most maxGroups() of them.
   */
  explicit GroupRequestPayload( const QList<QUuid>& group_uuids );

  /** @brief The groups asked for. */
  [[nodiscard]] inline const QList<QUuid>& groupUuids() const noexcept;

  /** @brief The most groups one request names, and what a reader keeps: as many as one GroupDigestPayload. */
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
   * @return Reconstructed GroupRequestPayload; default-constructed on failure.
   */
  [[nodiscard]] static GroupRequestPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QList<QUuid> m_groupUuids;
};

// Inline Functions
inline const QList<QUuid>& GroupRequestPayload::groupUuids() const noexcept { return m_groupUuids; }

Q_DECLARE_METATYPE( GroupRequestPayload )

#endif // MM_GROUPREQUESTPAYLOAD_H
