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

#ifndef MM_GROUPMEMBERNAMES_H
#define MM_GROUPMEMBERNAMES_H

#include <QByteArray>
#include <QMap>
#include <QString>
#include <QUuid>

/**
 * @class GroupMemberNames
 * @brief The names an admin tells for the members who have no identity card: a person on BeeBEEP 5.x, above all.
 *
 * **The value of the group's MemberNames trailing aspect** (toByteArray() /
 * fromByteArray(): a version byte, then the names by uuid, then whatever a
 * later build appends), signed by the admin who wrote it. Without it a
 * member who never met that person shows "Bee-123456" for them: a 5.x peer
 * has no card, so there is nobody to ask.
 *
 * **Only a word to show, never an identity**: it names a row nobody has
 * heard from, and the first card or identity of the person's own replaces it.
 */
class GroupMemberNames
{
public:
  GroupMemberNames() = default;
  explicit GroupMemberNames( const QMap<QUuid, QString>& names ) : m_names( names ) {}

  /** @brief The names by the member's uuid, as carried: whoever shows one cleans it first. */
  [[nodiscard]] inline const QMap<QUuid, QString>& names() const noexcept;

  /**
   * @brief The names as the aspect's value, written over received_value: the value held until now.
   *
   * **Never over the size an aspect may have** (GroupTrailingAspect::c_maxValueBytes,
   * over which every node drops it): the names that do not fit are left out, the
   * same ones every time, and those members keep their stand-in name.
   *
   * **A newer build's part is kept**, as GroupRules does: its version byte
   * when higher than this build's, and its bytes after the names.
   */
  [[nodiscard]] QByteArray toByteArray( const QByteArray& received_value = QByteArray() ) const;
  /** @brief The names a value says; none, with ok false, for one that does not read. Bytes after the known fields are ignored. */
  [[nodiscard]] static GroupMemberNames fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QMap<QUuid, QString> m_names;
};

inline const QMap<QUuid, QString>& GroupMemberNames::names() const noexcept { return m_names; }

#endif // MM_GROUPMEMBERNAMES_H
