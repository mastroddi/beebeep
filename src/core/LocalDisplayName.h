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
#ifndef MM_LOCALDISPLAYNAME_H
#define MM_LOCALDISPLAYNAME_H

#include "DisplayNameRule.h"

#include <QString>

class UserProfile;

/**
 * @class LocalDisplayName
 * @brief The local user's display name: the person's own, what was proposed to them, and the administrator's rule over both.
 *
 * Two names are kept: own() and proposed(), the last name a source, or
 * the first run, put there by itself. **Chosen is what differs from what
 * was proposed then**: while the two are equal the person never chose, and
 * the name follows its source, start after start and at every profile
 * change; once they differ the name is theirs and a source alone never
 * takes it. Under a lock (isLocked()) the shown name is the rule's and a
 * name asked for is not taken, **but the person's own is never overwritten**:
 * theirs again the day the rc drops the lock. Core holds one and asks it
 * at start, at each change, at each save.
 */
class LocalDisplayName
{
public:
  /** @brief Sets the rule: the administrator's, or the default one. */
  void setRule( const DisplayNameRule& rule );

  /** @brief The rule in force. */
  [[nodiscard]] const DisplayNameRule& rule() const noexcept;

  /**
   * @brief True while the person may not change the name: shown with the administrator's mark.
   *
   * **Never without an account's name** (a phone): nothing could stand in
   * for the name, so it is the person's to type.
   */
  [[nodiscard]] bool isLocked() const noexcept;

  /** @brief The person's own name, or the one proposed while they chose none; empty until load() or propose(). */
  [[nodiscard]] const QString& own() const noexcept;

  /** @brief The last name proposed; empty on an installation that never recorded one. */
  [[nodiscard]] const QString& proposed() const noexcept;

  /** @brief True while own() is the person's: it differs from what was proposed or, with nothing recorded, from what the account would give. */
  [[nodiscard]] bool isChosen() const;

  /** @brief The two names as the settings file kept them. */
  void load( const QString& own_name, const QString& proposed_name );

  /** @brief A first run's name, put there by BeeBEEP: not the person's. */
  void propose( const QString& name );

  /** @brief The name to show for profile now: at start, and when the rule changes. A name not chosen becomes the source's. */
  [[nodiscard]] QString apply( const UserProfile& profile );

  /**
   * @brief The name to show after a change asked for: profile's display name is the one asked, shown_now the one there was.
   *
   * Locked, it is not taken. Left as it was, a name not chosen follows the
   * source, which a first or last name typed may have recomposed; the
   * source's own name typed is no choice; any other is the person's.
   */
  [[nodiscard]] QString change( const UserProfile& profile, const QString& shown_now );

private:
  DisplayNameRule m_rule;
  QString m_own;
  QString m_proposed;
};

#endif // MM_LOCALDISPLAYNAME_H
