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


#ifndef MM_DEFAULTCHATPREVIEW_H
#define MM_DEFAULTCHATPREVIEW_H

#include "CoreTypes.h"

#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QUuid>

#include <optional>

/**
 * @struct DefaultChatPreview
 * @brief What BEEP shows of a message sent to it that it does not take: which kind it was, and where the whole of it is.
 *
 * Plain data holder, **never on the wire**: the row that carries it is
 * written by this device in the room (ChatMessage::isWrittenHere()), its
 * text the first characters of a long text or a code, while the whole
 * message is stored in the private chat with its sender
 * (SmartDefaultChatPlacement). A null messageUuid is "no preview".
 */
struct DefaultChatPreview
{
  /** @brief What the whole message is. **Persisted**: explicit values, append-only. */
  enum class Kind : quint8
  {
    Text = 0,         /**< A text longer than the room takes. */
    Code = 1,         /**< A code message. */
    File = 2,         /**< A file. */
    VoiceMessage = 3, /**< A voice message. */
    NumKinds
  };

  QUuid messageUuid;        /**< The whole message, in the private chat with its sender; null for "no preview". */
  Kind kind{ Kind::Text };
  QString fileName;         /**< A file's or a voice message's name; empty otherwise. */
  FileSizeType fileSize{ 0 }; /**< A file's size in bytes; 0 otherwise. */
  qint64 durationMs{ 0 };   /**< A voice message's length; 0 otherwise. */

  [[nodiscard]] bool isValid() const noexcept { return !messageUuid.isNull(); }
  [[nodiscard]] bool operator==( const DefaultChatPreview& other ) const = default;

  /** @brief A stable lower-case name for kind, for the JSON, the console and the UI ("text", "code", "file", "voiceMessage"). */
  [[nodiscard]] static QString kindName( Kind kind );
  /** @brief The kind kindName() names; nullopt for a name this build does not know. */
  [[nodiscard]] static std::optional<Kind> kindFromName( const QString& name );

  /** @brief The preview as a ChatMessage's JSON row and the console show it. */
  [[nodiscard]] QJsonObject toJsonObject() const;
  /** @brief A preview from toJsonObject()'s shape; a kind this build does not know reads as Text, and an absent uuid gives no preview. */
  [[nodiscard]] static DefaultChatPreview fromJsonObject( const QJsonObject& json );
};

Q_DECLARE_METATYPE( DefaultChatPreview )

#endif // MM_DEFAULTCHATPREVIEW_H
