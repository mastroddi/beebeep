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

#ifndef MM_NOTIFICATION_H
#define MM_NOTIFICATION_H

#include "CoreTypes.h"
#include "TranslatableText.h"

#include <QDateTime>
#include <QMetaType>
#include <QString>

/**
 * @class Notification
 * @brief A local, ephemeral event Core raises for the UI -- never serialized, never sent over the network.
 *
 * Distinct from Message on purpose: Message is this project's wire
 * envelope for a frame exchanged with a peer (see its own class
 * comment), always eventually reaching NetworkManager's send path. A
 * Notification never does -- it exists purely to tell whoever is
 * watching Core (CoreServices today, a future UI layer) that something
 * worth surfacing just happened locally. Confusing the two by reusing a
 * Message::Type (a System value, since removed) for this purpose was
 * considered and rejected: a Message that never travels the wire and
 * has no sending peer breaks the very assumptions Message's own class
 * comment documents.
 *
 * Only Notification::Type::System exists today -- events not tied to
 * any specific peer or chat (network availability changing, an OS
 * suspend/resume, a connection rejected before authentication
 * completed). A peer/chat-specific event (e.g. "user joined the group")
 * deliberately does **not** get a Notification::Type::User counterpart:
 * that kind of event is an ordinary ChatMessage with
 * isPersistent(false) instead, so it renders inline in the conversation
 * like any other row with no separate UI-model path. File-transfer
 * progress specifically already updates in place on the real, persisted
 * offer message (MessageBubble.qml's own ProgressBar), needing neither
 * this class nor that one.
 *
 * Deliberately never persisted -- matching the legacy codebase's own
 * behavior of never writing its system messages to disk, only real chat
 * content.
 */
class Notification
{
public:
  /**
   * @enum Type
   * @brief What kind of local event this Notification represents.
   */
  enum class Type {
    System = 0 /**< Not tied to any specific peer or chat; sourceId() is ID_SYSTEM. */
  };

  /** @brief Default constructor; not meant to represent anything meaningful on its own (see the type-carrying constructor). */
  Notification() = default;

  /**
   * @brief Constructs a Notification, timestamped at the moment of construction.
   * @param type Classification of this event -- see Type.
   * @param text Human-readable text describing the event, already translated if applicable.
   * @param source_id Who/what this event is about; defaults to ID_SYSTEM (see Type::System).
   */
  /** @brief A notification whose text is English in the log and on the console, translated where the interface shows it. */
  explicit Notification( Notification::Type type, TranslatableText text, VNumber source_id = ID_SYSTEM );

  /** @brief Returns this event's classification. */
  [[nodiscard]] inline Notification::Type type() const noexcept;

  /** @brief Returns the human-readable text describing this event. */
  [[nodiscard]] inline const TranslatableText& text() const noexcept;

  /** @brief Returns who/what this event is about (ID_SYSTEM for Type::System). */
  [[nodiscard]] inline VNumber sourceId() const noexcept;

  /** @brief Returns when this event was constructed. */
  [[nodiscard]] inline const QDateTime& timestamp() const noexcept;

private:
  Notification::Type m_type{ Notification::Type::System };
  TranslatableText m_text;
  VNumber m_sourceId{ ID_SYSTEM };
  QDateTime m_timestamp;
};

// Inline Functions
inline Notification::Type Notification::type() const noexcept { return m_type; }
inline const TranslatableText& Notification::text() const noexcept { return m_text; }
inline VNumber Notification::sourceId() const noexcept { return m_sourceId; }
inline const QDateTime& Notification::timestamp() const noexcept { return m_timestamp; }

Q_DECLARE_METATYPE( Notification )

#endif // MM_NOTIFICATION_H
