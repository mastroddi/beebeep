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


#ifndef MM_PLUGININVITATIONANSWER_H
#define MM_PLUGININVITATIONANSWER_H

#include <QDateTime>
#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @struct PluginInvitationAnswer
 * @brief The block a ChatMessage carries to answer a PluginInvitation.
 *
 * Plain data holder; a null sessionId is "no answer". In the private chat
 * with the inviter, on the same pipeline as the invitation (the persisted
 * outbox carries an acceptance for days if need be). Two of the answers
 * are BeeBEEP's own, given without asking the user: Busy while a live
 * session is active here, Unavailable when the plugin is not here.
 */
struct PluginInvitationAnswer
{
  /** @brief What the answer says. **On the wire and persisted**: explicit values, append-only. */
  enum class Answer : quint8
  {
    Accept = 0,      /**< The invitee plays. */
    Decline = 1,     /**< The invitee refused. */
    Busy = 2,        /**< BeeBEEP's own: a live session is active on the invitee's side, the user was never asked. */
    Unavailable = 3, /**< BeeBEEP's own: the plugin is not on the invitee's side (missing, or disabled by the administrator). */
    NoMicrophone = 4, /**< BeeBEEP's own: the mode needs a microphone and the invitee's computer lists none, so it never rang there. */
    NumAnswers
  };

  QUuid sessionId;                  /**< The session the invitation was for; null for "no answer". */
  Answer answer{ Answer::Decline }; /**< What it says. */
  QDateTime answeredAt;             /**< When, by the answerer's clock (ClockGuard). */

  [[nodiscard]] bool isValid() const noexcept { return !sessionId.isNull(); }
  [[nodiscard]] bool operator==( const PluginInvitationAnswer& other ) const = default;

  /** @brief The block as a ChatMessage's JSON holds it. */
  [[nodiscard]] QJsonObject toJsonObject() const;

  /** @brief A block from toJsonObject()'s shape; an out-of-range answer reads as Decline (never an acceptance by accident). */
  [[nodiscard]] static PluginInvitationAnswer fromJsonObject( const QJsonObject& json );

  /** @brief A stable lower-case name for answer, for the console ("accept", "decline", "busy", "unavailable"). */
  [[nodiscard]] static QString answerName( Answer answer );
};

Q_DECLARE_METATYPE( PluginInvitationAnswer )

#endif // MM_PLUGININVITATIONANSWER_H
