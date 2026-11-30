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

#ifndef MM_DATABASESEALCONTEXT_H
#define MM_DATABASESEALCONTEXT_H

#include "CoreTypes.h"

#include <QByteArray>
#include <QLatin1StringView>
#include <QUuid>

/**
 * @class DatabaseSealContext
 * @brief The place a database value is stored -- its table, its column, the fields of its row -- as the bytes its seal authenticates.
 *
 * DatabaseCipher binds every value to its place: the writer builds the
 * context from where it writes, the reader again from where it read, and
 * a value moved or swapped to another place fails its tag. **Built only
 * from where the value is stored**: the table, the column and fields of
 * its own row that nothing rewrites in place (a row's uuid; a column
 * rewritten in place is bound only where that rewrite seals the value
 * again). Never stored: the reader always builds it itself.
 *
 * The bytes, format c_format: the label `beebeep-db-ctx` with its NUL,
 * the format byte, then for the table, the column and each field in the
 * order added a big-endian quint32 length and the bytes -- a uuid as its
 * 16 RFC 4122 bytes, a number as 8 big-endian bytes, text as UTF-8. **The
 * format only grows**: another layout is another format byte, which the
 * blob carries (SecurityManager::databaseContextFormatOf()).
 */
class DatabaseSealContext
{
public:
  /** The one format this build writes and reads. */
  static constexpr quint8 c_format = 1;

  /**
   * @brief A message's payload: its uuid, chat, sender and time, exactly as its row stores them.
   *
   * The chat id is rewritten when two chats merge: that rewrite seals each
   * moved payload again (DatabaseMain::moveChatMessages()). Shared by the
   * writer and every reader, the read-only search's included.
   */
  [[nodiscard]] static DatabaseSealContext forMessage( const QUuid& message_uuid, VNumber group_id, VNumber sender_id, qint64 timestamp_msecs );

  /** @brief Starts the context of a value in @p table's @p column. */
  DatabaseSealContext( QLatin1StringView table, QLatin1StringView column );

  /** @brief Appends a uuid field. */
  DatabaseSealContext& add( const QUuid& uuid );
  /** @brief Appends a number field. */
  DatabaseSealContext& add( qint64 number );
  /** @brief Appends a bytes field (a content hash). */
  DatabaseSealContext& add( const QByteArray& bytes );
  /** @brief Appends a text field. */
  DatabaseSealContext& add( const QString& text );

  /** @brief The bytes the seal authenticates. */
  [[nodiscard]] inline const QByteArray& bytes() const noexcept;

private:
  void appendField( const QByteArray& field );

  QByteArray m_bytes;
};

inline const QByteArray& DatabaseSealContext::bytes() const noexcept { return m_bytes; }

#endif // MM_DATABASESEALCONTEXT_H
