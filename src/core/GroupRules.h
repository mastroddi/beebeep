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

#ifndef MM_GROUPRULES_H
#define MM_GROUPRULES_H

#include <QByteArray>
#include <QString>
#include <QtGlobal>

/**
 * @struct GroupRules
 * @brief The two rules a group can keep by itself: invite contacts automatically, remove members not seen for a number of active days.
 *
 * **The value of the group's Rules trailing aspect** (toByteArray() /
 * fromByteArray(): a version byte, then the fields, which only grow),
 * signed by the admin who saves them; last writer wins, and every member
 * holds them. Core applies them (Core::applyGroupRules()): the remove rule
 * every admin, the add rule only the admin who signed them.
 *
 * **Deliberately bare camelCase fields**: a plain holder. AddMode is
 * persisted: explicit values, append-only.
 */
struct GroupRules
{
  /** @brief Whom the group invites by itself. **Persisted**: explicit values, append-only. */
  enum class AddMode : quint8
  {
    Off = 0,            /**< Nobody: members join only when invited by hand. */
    ContactsOnline = 1, /**< Each Contact the moment they are online. */
    AllContacts = 2,    /**< Every Contact, online or not, and each new one. */
    NumAddModes
  };

  AddMode addMode{ AddMode::Off };
  int removeAfterDays{ 0 }; /**< Members not seen for this many active days are removed; 0 never. */

  /** @brief Whether either rule is on. */
  [[nodiscard]] bool isActive() const noexcept { return addMode != AddMode::Off || removeAfterDays > 0; }

  /**
   * @brief The rules as the value of the group's Rules trailing aspect, written over received_value: the value held until now.
   *
   * **A newer build's part is kept**: when received_value reads, its
   * version byte is written when higher than this build's -- never this
   * build's alone -- and its bytes past the fields known here follow
   * ours, so an admin of an older build who saves the rules keeps a rule a
   * newer build set. An empty or unreadable received_value: this build's
   * value alone.
   */
  [[nodiscard]] QByteArray toByteArray( const QByteArray& received_value = QByteArray() ) const;
  /**
   * @brief The rules a value says; off, with ok false, for one that does not read.
   *
   * **Read, never refused, past what is known**: an add mode of a newer
   * build reads as Off (not applied: its meaning is unknown here), the
   * days clamped, the bytes after the known fields ignored.
   */
  [[nodiscard]] static GroupRules fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /** @brief "off", "contactsOnline" or "allContacts" -- the console's words. */
  [[nodiscard]] static QString addModeName( AddMode mode );
  /** @brief The mode named name (addModeName()'s words); ok false and Off for anything else. */
  [[nodiscard]] static AddMode addModeFromName( const QString& name, bool* ok = nullptr );

  [[nodiscard]] bool operator==( const GroupRules& other ) const = default;
};

#endif // MM_GROUPRULES_H
