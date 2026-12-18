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


#ifndef MM_PLUGINMISSEDATTEMPT_H
#define MM_PLUGINMISSEDATTEMPT_H

#include "PluginManifest.h"

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QUuid>

#include <optional>

/**
 * @struct PluginMissedAttempt
 * @brief The block a ChatMessage carries to say that someone tried to reach its reader through a mode that rings, and missed.
 *
 * Plain data holder with its own wire form; a null sessionId is "no
 * attempt". **Deliberately not an invitation**: the receiver never makes a
 * session record of it, never counts it among the pending invitations,
 * never rings and never offers an answer -- so no clock, right or wrong,
 * decides anything about it. The inviter's clock gives attemptAt, which is
 * shown and never compared.
 *
 * **One row for every missed attempt, whoever writes it**: the inviter
 * sends one when the invitee is not reachable now (the pager), and the
 * invitee's own host writes one for what only it knows -- a ring that
 * expired unanswered here, one cancelled while ringing, one answered busy
 * by BeeBEEP itself. Those are writtenHere: never sent, never acknowledged.
 * The block names the plugin and the mode, never "a call": every mode
 * that rings shares it.
 *
 * **Its own format byte**: the chat payload carries the block as one
 * length-prefixed byte array, so its fields grow here, at the end, without
 * another chat payload format.
 */
struct PluginMissedAttempt
{
  /** @brief Why the attempt was missed. **On the wire and persisted**: explicit values, append-only. */
  enum class Reason : quint8
  {
    Unreachable = 0, /**< Sent by the inviter: the invitee was not reachable then. */
    NotAnswered = 1, /**< Written by the invitee's host: it rang here, nobody answered. */
    Busy = 2,        /**< Written by the invitee's host: answered busy by BeeBEEP, another live session was on. */
    Cancelled = 3,   /**< Written by the invitee's host: the inviter hung up while it rang. */
    ArrivedLate = 4, /**< Written by the invitee's host: the invitation came already over by this side's clock, so it never rang here. */
    NoMicrophone = 5, /**< Written by the invitee's host: the mode needs a microphone and none was there, so it never rang here. */
    NotAContact = 6, /**< Written by the invitee's host: the inviter is not one of its contacts, so it never rang or showed here -- the line offers to add them. */
    NumReasons
  };

  QUuid sessionId;    /**< The session the attempt was; null for "no attempt". */
  QString pluginId;   /**< The plugin's stable id (PluginManifest::id): what calling back starts. */
  QString modeId;     /**< The mode's id (PluginMode::id). */
  QString pluginName; /**< What the reader sees, whether or not it has the plugin. */
  QString modeName;   /**< The mode's name as the inviter's plugin calls it. */
  std::optional<PluginManifest::Category> category; /**< The plugin's category as the inviter declares it; nullopt when not told or not known here. */
  QDateTime attemptAt; /**< When, by the inviter's clock: shown, never compared. */
  /** @brief reasonValue when nothing is said: a fixed byte far past any reason, never the sentinel (which moves when a reason is appended). */
  static constexpr quint8 c_reasonUntold = 0xFF;

  quint8 reasonValue{ c_reasonUntold }; /**< Why, as the raw byte: kept as received in the row, so a later build re-reads a reason this one does not know. reason() reads it. */
  bool writtenHere = false; /**< Never on the wire: this host wrote the block for itself (never sent, never acknowledged). */

  [[nodiscard]] bool isValid() const noexcept { return !sessionId.isNull() && !pluginId.isEmpty(); }
  /** @brief Why the attempt was missed; nullopt for a reason this reader does not know (the generic line). */
  [[nodiscard]] std::optional<Reason> reason() const noexcept { return reasonValue < static_cast<quint8>( Reason::NumReasons ) ? std::optional<Reason>( static_cast<Reason>( reasonValue ) ) : std::nullopt; }
  /** @brief Sets reason(). */
  void setReason( Reason value ) noexcept { reasonValue = static_cast<quint8>( value ); }
  [[nodiscard]] bool operator==( const PluginMissedAttempt& other ) const = default;

  /** @brief The block's wire form, its own format byte first; writtenHere is not part of it. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief A block from toByteArray()'s bytes -- a peer's, so the names are cleaned (TextRules).
   *
   * Fails only on a truncated stream or a format below the first: a later
   * format's trailing bytes are ignored, an unknown category is left
   * untold and an unknown reason is kept as its byte (reason() nullopt), the block standing.
   */
  [[nodiscard]] static PluginMissedAttempt fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /** @brief The block as a ChatMessage's JSON row and the console show it (attemptAt as epoch ms, 0 for none). */
  [[nodiscard]] QJsonObject toJsonObject() const;

  /** @brief A block from toJsonObject()'s shape; an absent or unknown field stays at its default. */
  [[nodiscard]] static PluginMissedAttempt fromJsonObject( const QJsonObject& json );

  /** @brief A stable lower-case name for reason, for the console and the UI's state ("unreachable", "notAnswered", "busy", "cancelled", "arrivedLate"; "unknown" for nullopt). */
  [[nodiscard]] static QString reasonName( std::optional<Reason> reason );

  /**
   * @brief The message uuid every row of the missed attempt at session_id to invitee_id carries, sent or written here: derived from both (UUID v5).
   *
   * **One row per attempt, across restarts too**: the database keeps one
   * row per message uuid, so a second attempt for the same session and
   * invitee -- the pager's after the local one, a peer's repeat after a
   * restart -- finds the row there and is never saved twice. A received
   * attempt with any other uuid is not taken. **The invitee too, not the
   * session alone**: a ringing session with several seats leaves one row
   * per invitee on the caller's side, and message uuids are unique across
   * the whole database. Both sides know both: the callee is the invitee.
   */
  [[nodiscard]] static QUuid messageUuidFor( const QUuid& session_id, const QUuid& invitee_id );
};

Q_DECLARE_METATYPE( PluginMissedAttempt )

#endif // MM_PLUGINMISSEDATTEMPT_H
