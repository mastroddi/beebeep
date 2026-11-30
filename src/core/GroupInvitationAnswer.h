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

#ifndef MM_GROUPINVITATIONANSWER_H
#define MM_GROUPINVITATIONANSWER_H

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QMetaType>
#include <QUuid>

class SigningIdentity;

/**
 * @struct GroupInvitationAnswer
 * @brief The answer block a ChatMessage carries back about a group invitation: accept, decline, or "no longer valid".
 *
 * Plain data holder. **One block for the three answers**: the invitee's
 * Accept or Decline to the inviter, the inviter's NoLongerValid back; its
 * presence is the message's kind, as the invitation's is. It rides the
 * private chat's pipeline -- the persisted outbox ("joining..." until the
 * inviter is reachable), relays, Bluetooth, the history -- which a
 * Message::Type of its own would have to rebuild.
 *
 * **Only an acceptance is signed**, by the invitee's signing key under
 * SigningLabels::c_groupJoin, over the group, the invitation and the time
 * (joinBytes()): it cannot be reused for another group or another
 * invitation, and it carries her identity card. A decline or a "no longer
 * valid" gives no consent: the private chat's own delivery (a proven link,
 * or the E2E envelope over a relay) already says who sent it.
 */
struct GroupInvitationAnswer
{
  /** @brief What the answer says. **On the wire and persisted**: explicit values, append-only. */
  enum class Answer : quint8
  {
    Accept = 0,        /**< The invitee joins: signed, with her card. */
    Decline = 1,       /**< The invitee does not join. */
    NoLongerValid = 2, /**< The inviter cannot complete the invitation (withdrawn, expired, no admin any more, the group gone). */
    NumAnswers
  };

  QUuid groupUuid;                  /**< The group the invitation was for; null for "no answer". */
  QUuid invitationId;               /**< The invitation answered (GroupInvitation::invitationId). */
  Answer answer{ Answer::Decline }; /**< What it says. */
  QDateTime answeredAt;             /**< When, by the answerer's clock (ClockGuard); signed in an acceptance. */
  QByteArray identityCard;          /**< The invitee's IdentityCardPayload bytes; Accept only. */
  QByteArray signature;             /**< The 64-byte Ed25519 signature over joinBytes(); Accept only. */

  [[nodiscard]] bool isValid() const noexcept { return !groupUuid.isNull() && !invitationId.isNull(); }
  [[nodiscard]] bool operator==( const GroupInvitationAnswer& other ) const = default;

  /** @brief The bytes an acceptance signs: group uuid, invitation id, the time -- nothing else. */
  [[nodiscard]] static QByteArray joinBytes( const QUuid& group_uuid, const QUuid& invitation_id, const QDateTime& answered_at );
  /** @brief Signs this acceptance with signing_identity (sets signature()); false when it cannot. */
  bool sign( const SigningIdentity& signing_identity );
  /** @brief True only when signature is signing_public_key's over joinBytes() of this answer. */
  [[nodiscard]] bool verify( const QByteArray& signing_public_key ) const;

  /** @brief The block as a ChatMessage's JSON holds it. */
  [[nodiscard]] QJsonObject toJsonObject() const;
  /** @brief A block from toJsonObject()'s shape; an out-of-range answer reads as Decline (never an acceptance by accident). */
  [[nodiscard]] static GroupInvitationAnswer fromJsonObject( const QJsonObject& json );
  /** @brief A stable lower-case name for answer, for the console ("accept", "decline", "noLongerValid"). */
  [[nodiscard]] static QString answerName( Answer answer );
};

Q_DECLARE_METATYPE( GroupInvitationAnswer )

#endif // MM_GROUPINVITATIONANSWER_H
