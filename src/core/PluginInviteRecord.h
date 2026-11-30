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


#ifndef MM_PLUGININVITERECORD_H
#define MM_PLUGININVITERECORD_H

#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @struct PluginInviteRecord
 * @brief One seat of a session being put together: who was invited and what became of it.
 *
 * Kept in the PluginSession record (the inviter's list of invites; on the
 * invited side its own one), persisted with it for a persistent mode,
 * **never on the wire**: the invitee learns only its own invitation, and
 * the plugin only the final participants. Plain data holder; timestamps
 * in epoch milliseconds on ClockGuard's rules, 0 for never.
 */
struct PluginInviteRecord
{
  /** @brief What became of the invite. **Persisted**: explicit values, append-only. */
  enum class State : quint8
  {
    Pending = 0,     /**< Sent, not answered, not expired. */
    Accepted = 1,    /**< The invitee plays. */
    Declined = 2,    /**< The invitee refused: the seat is free for someone else (replaceParticipant()). */
    Busy = 3,        /**< The invitee's BeeBEEP answered busy by itself. */
    Unavailable = 4, /**< The invitee's BeeBEEP has no such plugin, or the invitee was not online when a live session had to start. */
    Expired = 5,     /**< Not answered within the invitation's expiry. */
    Replaced = 6,    /**< Closed by a replacement: another invite took this seat. */
    NoMicrophone = 7, /**< The invitee's BeeBEEP answered by itself: the mode needs a microphone and none is there. */
    NumStates
  };

  QUuid userId;                 /**< The invitee. */
  State state{ State::Pending };
  qint64 sentAtMsecs{ 0 };
  qint64 expiresAtMsecs{ 0 };   /**< The invitation's expiry, by the inviter's clock. */
  qint64 answeredAtMsecs{ 0 };  /**< When the state left Pending. */
  QUuid messageUuid;            /**< The invitation message this invite went out as: what an expiry withdraws from the outbox while still undelivered; null on the invited side and for an older row. */

  [[nodiscard]] bool isPending() const noexcept { return state == State::Pending; }
  /** @brief True for a seat that still counts toward the table: pending or accepted. */
  [[nodiscard]] bool isOpen() const noexcept { return state == State::Pending || state == State::Accepted; }
  [[nodiscard]] bool operator==( const PluginInviteRecord& other ) const = default;

  [[nodiscard]] QJsonObject toJsonObject() const;
  /** @brief Reads what toJsonObject() wrote; an out-of-range state reads as Expired (never an acceptance by accident). */
  [[nodiscard]] static PluginInviteRecord fromJsonObject( const QJsonObject& json );

  /** @brief A stable lower-case name for state, for the console ("pending", "accepted", ...). */
  [[nodiscard]] static QString stateName( State state );
};

Q_DECLARE_METATYPE( PluginInviteRecord )

#endif // MM_PLUGININVITERECORD_H
