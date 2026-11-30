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

#ifndef MM_GROUPACCEPTANCE_H
#define MM_GROUPACCEPTANCE_H

#include <QDateTime>
#include <QJsonObject>
#include <QMetaType>
#include <QUuid>

/**
 * @struct GroupAcceptance
 * @brief An invitation the local user accepted and whose group has not arrived yet -- the "joining..." state, and the key to adopting it.
 *
 * Plain data holder, local to the invitee, never on the wire. **One per
 * group uuid**: a newer acceptance for the same group replaces an older
 * one. It is what lets a snapshot of a group we do not hold -- or of
 * one we left -- in: adoption by invitation replaces trust on first
 * contact. Dropped on adoption, on the inviter's "no longer valid", and
 * once past the invitation's expiry. **Persisted in its own encrypted
 * table**, group_acceptances: resident, since the adoption check is
 * synchronous, and surviving a restart, since the inviter may be
 * reachable only days later.
 */
struct GroupAcceptance
{
  QUuid groupUuid;      /**< The group accepted. */
  QUuid invitationId;   /**< The invitation accepted. */
  QUuid inviterUuid;    /**< Who invited: the one who completes it. */
  QDateTime answeredAt; /**< When we accepted (our clock, signed in the acceptance): a re-add of a group we left must be newer than our leave. */
  QDateTime expiresAt;  /**< The invitation's expiry (the inviter's clock); invalid when it had none. */

  [[nodiscard]] bool isValid() const noexcept { return !groupUuid.isNull() && !invitationId.isNull(); }
  [[nodiscard]] bool operator==( const GroupAcceptance& other ) const = default;

  /** @brief The record as the group_acceptances row's encrypted payload holds it. */
  [[nodiscard]] QJsonObject toJsonObject() const;
  /** @brief A record from toJsonObject()'s shape; invalid when its ids do not read. */
  [[nodiscard]] static GroupAcceptance fromJsonObject( const QJsonObject& json );
};

Q_DECLARE_METATYPE( GroupAcceptance )

#endif // MM_GROUPACCEPTANCE_H
