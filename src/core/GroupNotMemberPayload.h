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

#ifndef MM_GROUPNOTMEMBERPAYLOAD_H
#define MM_GROUPNOTMEMBERPAYLOAD_H

#include <QByteArray>
#include <QDateTime>
#include <QUuid>

class SigningIdentity;

/**
 * @class GroupNotMemberPayload
 * @brief Network payload of a Message::Type::GroupNotMember: an admin tells a peer it is no longer a member of a group, and nothing else.
 *
 * **In place of a snapshot to a non-member**: a members snapshot told an
 * ex-member its removal, and with it the current members, their keys, the
 * name and the avatar; the members aspect cannot be cut down under its
 * signature, so this is a signature of its own. It carries the group, the
 * peer it removes, the stamp of the members it was judged on, and the
 * admin who signs it.
 *
 * **The removed uuid is signed**: a notice cannot be handed to another
 * member. **The stamp is the members' the admin holds**: the receiver
 * takes a notice only when newer than its own members, and never one it
 * already took, so a notice is never replayed past a later re-add.
 *
 * Wire: a leading quint8 format version (1), the group uuid, the removed
 * uuid, the stamp (qint64 msecs, 0 for none), the signer's uuid and the
 * signature (QByteArray, 64 bytes). Fields only grow; trailing bytes are
 * ignored.
 */
class GroupNotMemberPayload
{
public:
  /** @brief Constructs an empty payload. */
  GroupNotMemberPayload() = default;

  /**
   * @brief Constructs and signs the notice to removed_uuid for group_uuid.
   * @param group_uuid The group.
   * @param removed_uuid The peer that is no longer a member.
   * @param stamp The signer's members stamp.
   * @param signer_uuid The admin's own uuid.
   * @param signing_identity The admin's signing identity; an invalid one leaves the notice unsigned.
   */
  GroupNotMemberPayload( const QUuid& group_uuid, const QUuid& removed_uuid, const QDateTime& stamp, const QUuid& signer_uuid, const SigningIdentity& signing_identity );

  /** @brief Serialises the notice. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Reads a notice; fails only on a truncated stream or a null group or removed uuid.
   * @param bytes The message's data.
   * @param ok Set false on failure.
   */
  [[nodiscard]] static GroupNotMemberPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /** @brief The bytes the signature covers: the group, the removed peer and the stamp. */
  [[nodiscard]] QByteArray signedBytes() const;

  /** @brief True only when the signature is signing_public_key's over signedBytes(). */
  [[nodiscard]] bool verify( const QByteArray& signing_public_key ) const;

  [[nodiscard]] inline const QUuid& groupUuid() const noexcept { return m_groupUuid; }
  [[nodiscard]] inline const QUuid& removedUuid() const noexcept { return m_removedUuid; }
  [[nodiscard]] inline const QDateTime& stamp() const noexcept { return m_stamp; }
  [[nodiscard]] inline const QUuid& signerUuid() const noexcept { return m_signerUuid; }
  [[nodiscard]] inline const QByteArray& signature() const noexcept { return m_signature; }

private:
  QUuid m_groupUuid;
  QUuid m_removedUuid;
  QDateTime m_stamp;
  QUuid m_signerUuid;
  QByteArray m_signature;
};

#endif // MM_GROUPNOTMEMBERPAYLOAD_H
