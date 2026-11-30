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

#ifndef MM_LEGACYMESSAGE_H
#define MM_LEGACYMESSAGE_H

#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QtGlobal>

/**
 * @struct LegacyMessage
 * @brief One message of the old BeeBEEP 5.x text protocol, decoded: header kind, id, flags, data, timestamp and text.
 *
 * The in-memory counterpart of the old `Message` class, as LegacyCodec reads
 * and writes it. The wire's `text_size` field is not stored: it is always
 * `text.size()` when encoding and only used to trim the padding when
 * decoding.
 *
 * **Deliberately a plain struct, not a port of the old class**: the old
 * `Message` is a general-purpose value shared by every subsystem there;
 * here it only ever lives between LegacyCodec and the legacy socket and
 * translator, so accessors would add nothing.
 */
struct LegacyMessage
{
  /**
   * @brief The message kind, carried on the wire as an 8-char header (see LegacyCodec::headerForType()).
   *
   * Local bookkeeping only -- the wire carries the header text, never this
   * number -- so the order is free; it follows the old header table.
   */
  enum class Type
  {
    Undefined,
    Beep,
    Ping,
    Pong,
    Chat,
    Received,
    Read,
    Hello,
    System,
    User,
    File,
    Share,
    Group,
    Folder,
    Hive,
    ShareBox,
    ShareDesktop,
    Buzz,
    Test,
    Help,
    NumTypes
  };

  /**
   * @brief Bit positions of the flags field: flag `f` is `1 << f`.
   *
   * Numbered explicitly because the position is the wire value (old
   * `Message::Flag`).
   */
  enum class Flag
  {
    Private = 0,
    UserWriting = 1,
    UserStatus = 2,
    Create = 3,
    UserVCard = 4,
    Refused = 5,
    List = 6,
    Request = 7,
    GroupChat = 8,
    Delete = 9,
    Auto = 10,
    Important = 11,
    VoiceMessage = 12,
    EncryptionDisabled = 13,
    Compressed = 14,
    Delayed = 15,
    SourceCode = 16,
    NumFlags
  };

  /** Well-known ids of the old protocol's fixed-id control messages (old `Config.h`). */
  static constexpr quint64 c_idBeep = 11;
  static constexpr quint64 c_idWriting = 12;
  static constexpr quint64 c_idPing = 13;
  static constexpr quint64 c_idPong = 14;
  static constexpr quint64 c_idHello = 15;
  static constexpr quint64 c_idUserStatus = 16;
  static constexpr quint64 c_idVCard = 17;
  static constexpr quint64 c_idReceived = 26;

  Type type = Type::Undefined;
  quint64 id = 0;
  quint32 flags = 0;
  QString data;
  QDateTime timestamp;
  QString text;

  [[nodiscard]] inline bool hasFlag( Flag f ) const noexcept { return flags & ( 1u << static_cast<int>( f ) ); }
  inline void addFlag( Flag f ) noexcept { flags |= ( 1u << static_cast<int>( f ) ); }
};

Q_DECLARE_METATYPE( LegacyMessage )

#endif // MM_LEGACYMESSAGE_H
