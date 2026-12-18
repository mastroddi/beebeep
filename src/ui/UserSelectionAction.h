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

#ifndef MM_USERSELECTIONACTION_H
#define MM_USERSELECTIONACTION_H

#include <QObject>

/**
 * @class UserSelectionAction
 * @brief What an action on the Users list's selection does to one selected person: done, or skipped and why.
 *
 * The one place of the rule, so that the bar's buttons, the confirmation's
 * names and what is finally done never disagree. A selection mixes people;
 * an action is done for whom it applies and the confirmation names the
 * others with their reason.
 *
 * **Deliberately, Add skips a contact to verify**: adding them again would
 * mark their new key as verified, which only their details page does, with
 * its own words. Remove includes them: they are stored contacts.
 */
class UserSelectionAction
{
  Q_GADGET

public:
  /** @brief The selection bar's actions. */
  enum Action
  {
    AddToContacts = 0,
    RemoveFromContacts = 1,
    Unblock = 2,
    NumActions
  };
  Q_ENUM( Action )

  /** @brief One person's verdict for an action. */
  enum Verdict
  {
    Applies = 0,
    AlreadyContact,  /**< Add: a contact already. */
    ToVerify,        /**< Add: a contact whose key changed, verified only in their details. */
    NotContact,      /**< Remove: not a stored contact. */
    NotBlocked,      /**< Unblock: not blocked. */
    Blocked,         /**< Add or Remove: blocked, never acted on from outside the Blocked list. */
    NumVerdicts
  };
  Q_ENUM( Verdict )

  /**
   * @brief The verdict of action for one person.
   * @param action The action; an out-of-range one applies to nobody (Blocked).
   * @param is_contact Stored as a contact (User::relationship()).
   * @param suspended A contact suspended by a key change.
   * @param blocked Blocked (Core::isUserBlocked()).
   */
  [[nodiscard]] static Verdict verdictOf( int action, bool is_contact, bool suspended, bool blocked ) noexcept;
};

#endif // MM_USERSELECTIONACTION_H
