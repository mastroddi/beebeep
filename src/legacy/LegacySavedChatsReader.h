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

#ifndef MM_LEGACYSAVEDCHATSREADER_H
#define MM_LEGACYSAVEDCHATSREADER_H

#include "LegacySavedChat.h"

#include <QByteArray>
#include <QList>
#include <QString>

/**
 * @brief Reads the saved chats of an old BeeBEEP 5.x installation (`beebeep.dat`, or its `beebeep.bak`): pure functions, reading only.
 *
 * The file is what the old `SaveChatList` wrote: a `QDataStream` holding a
 * `QStringList` header (program, version, protocol, the auth code of the
 * unsent messages), a `qint32` chat count, then each chat's key and text as
 * two `QString`s, both `simpleEncrypt()`ed -- base64 of UTF-8, or before old
 * settings version 5 a XOR of each character with `'k'`.
 *
 * **Deliberately parsed by hand, not through QDataStream**: every length is
 * checked against the bytes actually left before anything is allocated, so
 * a truncated or hostile file is refused as a whole instead of reserving
 * whatever size it claims. The layout of a `QString` (a `quint32` byte
 * length, `0xFFFFFFFF` for a null string, then UTF-16 big-endian) is the
 * same in every `QDataStream` version the old client used.
 *
 * **All or nothing**: a file that fails anywhere yields no chat at all, so
 * the import never stores half an installation's history.
 */
namespace LegacySavedChatsReader
{

/** @brief Above this size a file is refused unread: a guard of the parser, not a tuning (the old client kept at most 9000 lines per chat). */
constexpr qint64 c_maxFileBytes = 256LL * 1024 * 1024;

/** @brief Above this many chats the count is taken for garbage and the file refused. */
constexpr qint32 c_maxChats = 100000;

/** @brief Above this many header fields the header is taken for garbage (the old client wrote four). */
constexpr quint32 c_maxHeaderFields = 64;

/**
 * @brief The file the old client itself would have read, by its own rule (`BuildSavedChatList::buildList()`).
 *
 * The backup (`beebeep.bak`, written by the auto-save) wins when the saved
 * file is missing, or when the backup is newer **and** larger than it; the
 * saved file otherwise.
 * @param saved_chats_path The old `beebeep.dat`.
 * @param backup_path The old `beebeep.bak`.
 * @return The path to read; empty when neither exists.
 */
[[nodiscard]] QString chooseFile( const QString& saved_chats_path, const QString& backup_path );

/** @brief The old `Settings::simpleDecrypt()`: base64 of UTF-8 from settings version 5, the XOR with `'k'` before. */
[[nodiscard]] QString simpleDecrypt( const QString& text, int settings_version );

/**
 * @brief Reads every chat of a saved-chats file held in memory.
 * @param bytes The whole file.
 * @param settings_version The old `[Version] Settings`, which decides the decoding of keys and texts.
 * @param ok Set to false when the file is not one, or is truncated anywhere.
 * @param error Set to why it was refused, in English, for a log or a report.
 * @return The chats in file order, empty ones left out; empty on failure.
 */
[[nodiscard]] QList<LegacySavedChat> fromBytes( const QByteArray& bytes, int settings_version, bool* ok = nullptr, QString* error = nullptr );

/** @brief fromBytes() on a file, refused unread above c_maxFileBytes. */
[[nodiscard]] QList<LegacySavedChat> read( const QString& file_path, int settings_version, bool* ok = nullptr, QString* error = nullptr );

} // namespace LegacySavedChatsReader

#endif // MM_LEGACYSAVEDCHATSREADER_H
