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


#ifndef MM_PLUGINSESSION_H
#define MM_PLUGINSESSION_H

#include "PluginInviteRecord.h"
#include "PluginSessionControlPayload.h"
#include "PluginSessionState.h"

#include <QJsonObject>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @brief The record BeeBEEP keeps of one plugin session: which plugin and mode, in which chat, with whom, in what state.
 *
 * It is how a move arriving three days later finds its plugin, how a
 * sender is checked to be a participant, and what the "games in
 * progress" list is made of. The *game* -- position, moves, scores -- is
 * the plugin's own to store; BeeBEEP never understands it. Persisted for
 * a persistent mode only (the plugin_sessions table), in memory
 * otherwise. A plain data holder: bare fields; the timestamps are epoch
 * milliseconds on ClockGuard's rules, 0 for never.
 */
struct PluginSession
{
  QUuid sessionId;
  QString pluginId;
  quint32 pluginVersion{ 0 };
  QString modeId;
  QUuid chatId;               /**< The PrivateGroup or CustomGroup the session lives in; null until attached. */
  QUuid inviterId;            /**< Who put the session together and sends its Start; the local user on the inviting side. */
  QList<QUuid> participants;  /**< The local user included. While Inviting on the inviter's side: the seats still open (invites pending or accepted), the local user first. */
  QList<PluginInviteRecord> invites; /**< The inviter's own list of who was invited and what became of it; on the invited side the one record of its own answer. Never on the wire. */
  PluginSessionState state{ PluginSessionState::Inviting };
  qint64 createdAtMsecs{ 0 };
  qint64 updatedAtMsecs{ 0 };
  qint64 startedAtMsecs{ 0 };  /**< When it first started here (a resume keeps it); 0 for never. A call's card reads its length from it. */
  qint64 endedAtMsecs{ 0 };    /**< When it was closed here; 0 while open. */
  bool persistent{ false };   /**< The mode's PluginMode::persistent, kept here so that a row whose plugin is gone still knows it came from the table. */
  quint32 nextSequence{ 1 };  /**< The local side's next send sequence in this session: kept with the record so a restart never reuses one (a reused sequence is a duplicate to the peer, and a Durable dropped for good). */
  /**
   * @brief The first sequence not yet covered by a save: every number below it may be spent with no save of its own.
   *
   * **Deliberately transient** (no JSON key, no column): toJsonObject() writes it as nextSequence when it is the
   * higher, so the row holds a ceiling and a restart starts above every number spent -- one save per reservation
   * instead of one per send (PluginHost::sendFromSession()).
   */
  quint32 sequenceReservedUpTo{ 0 };
  /**
   * @brief On the invited side, the invitation's message: where a call's length is written when it ends.
   *
   * **Deliberately transient** (no JSON key, no column): only a ringing mode's record needs it, and that record is
   * never saved. The inviter's side reads the same uuid from its invite records.
   */
  QUuid invitationMessageUuid;
  /**
   * @brief Why it ended, and whether this side ended it: a call's badge says a microphone that could not start.
   *
   * **Deliberately transient** (no JSON key, no column), as a call's record is never saved: after a restart the badge
   * shows the length its row keeps.
   */
  PluginSessionControlPayload::Reason endReason{ PluginSessionControlPayload::Reason::None };
  bool endedHere{ false };

  [[nodiscard]] bool isValid() const noexcept { return !sessionId.isNull() && !pluginId.isEmpty(); }
  [[nodiscard]] bool hasParticipant( const QUuid& user_id ) const { return participants.contains( user_id ); }
  [[nodiscard]] bool isInviting() const noexcept { return state == PluginSessionState::Inviting; }
  [[nodiscard]] bool isEnded() const noexcept { return state == PluginSessionState::Ended; }
  /** @brief The latest invite record of user_id (a seat invited again after an expiry or a refusal has an older, Replaced one too), or nullptr. */
  [[nodiscard]] PluginInviteRecord* findInvite( const QUuid& user_id );
  [[nodiscard]] const PluginInviteRecord* findInvite( const QUuid& user_id ) const;
  [[nodiscard]] bool operator==( const PluginSession& other ) const = default;

  /** @brief A stable lower-case name for state, for the console ("inviting", "active", "suspended", "ended"). */
  [[nodiscard]] static QString stateName( PluginSessionState state );

  /** @brief The JSON persisted form (the plugin_sessions row): every field by name, the state as a number. */
  [[nodiscard]] QJsonObject toJsonObject() const;

  /** @brief Reads what toJsonObject() wrote; an absent field stays at its default, an out-of-range state reads as Ended. */
  [[nodiscard]] static PluginSession fromJsonObject( const QJsonObject& json );
};

Q_DECLARE_METATYPE( PluginSession )

#endif // MM_PLUGINSESSION_H
