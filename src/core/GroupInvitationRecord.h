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


#ifndef MM_GROUPINVITATIONRECORD_H
#define MM_GROUPINVITATIONRECORD_H

#include <QDateTime>
#include <QJsonObject>
#include <QUuid>

/**
 * @struct GroupInvitationRecord
 * @brief One invitation this installation sent for a group, as the inviter keeps it.
 *
 * **Local to the inviter, never on the wire**: the members learn of her
 * only if she accepts. Persisted in the group's own row
 * (Group::pendingInvitations()), shown to admins.
 */
struct GroupInvitationRecord
{
  /** @brief Where the invitation stands. **Persisted**: explicit values, append-only. */
  enum class State
  {
    Pending = 0,
    Accepted = 1,
    Declined = 2,
    Withdrawn = 3,
    Expired = 4,
    NumStates
  };

  QUuid inviteeUuid;
  QUuid invitationId;
  QDateTime sentAt;
  QDateTime expiresAt;
  State state{ State::Pending };

  [[nodiscard]] bool isPending() const noexcept { return state == State::Pending; }
  [[nodiscard]] bool operator==( const GroupInvitationRecord& other ) const = default;

  /** @brief The record as the groups row's JSON holds it. */
  [[nodiscard]] QJsonObject toJsonObject() const;
  /** @brief A record from toJsonObject()'s shape; an out-of-range state reads as Withdrawn (void, never pending by accident). */
  [[nodiscard]] static GroupInvitationRecord fromJsonObject( const QJsonObject& json );
  /** @brief A stable lower-case name for state, for the console ("pending", "accepted", ...). */
  [[nodiscard]] static QString stateName( State state );
};

#endif // MM_GROUPINVITATIONRECORD_H
