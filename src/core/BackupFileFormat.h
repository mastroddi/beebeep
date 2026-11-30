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

#ifndef MM_BACKUPFILEFORMAT_H
#define MM_BACKUPFILEFORMAT_H

#include "BackupEntryKind.h"

#include <QByteArray>
#include <QString>

#include <limits>

/**
 * @namespace BackupFileFormat
 * @brief What BackupFileWriter and BackupFileReader agree on: the header's constants and bounds, the password's bytes, the entries' fixed names.
 *
 * **The header grows**: magic, format version, flags, then a quint16 with
 * the header's whole size, so a later build appends fields and an older
 * reader skips them; the format version is bumped only for what an older
 * reader truly cannot read.
 */
namespace BackupFileFormat
{

/** @brief The file's first bytes. */
inline constexpr char c_magic[] = "BEEBACKUP";
inline constexpr int c_magicSize = 9;

/** @brief The format version this build writes and the highest it reads. */
inline constexpr quint8 c_formatVersion = 1;

/** @brief Flags bit 0: the entries are sealed under a password's key. */
inline constexpr quint8 c_flagSealed = 0x01;

/** @brief The header's size bounds: magic to chunk size at least; a reader refuses more than c_maxHeaderBytes. */
inline constexpr int c_minHeaderBytes = c_magicSize + 1 + 1 + 2 + 4;
inline constexpr int c_maxHeaderBytes = 4096;

/** @brief The salt's size in a sealed header. */
inline constexpr int c_saltSize = 16;

/** @brief The chunk size written today, and the most a reader accepts. */
inline constexpr quint32 c_chunkBytes = 1024 * 1024;
inline constexpr quint32 c_maxChunkBytes = 16 * 1024 * 1024;

/** @brief The password check's entry index: never an entry's. */
inline constexpr quint32 c_passwordCheckIndex = 0xFFFFFFFF;

/** @brief The unsealed End entry's content: a SHA-256. */
inline constexpr quint64 c_digestBytes = 32;

/** @brief The longest entry name a reader accepts, in characters. */
inline constexpr int c_maxNameChars = 255;

/** @brief The longest entry: what a device can hold (a qint64 size). A longer length is damage, refused before its chunks are counted. */
inline constexpr quint64 c_maxEntryBytes = quint64( std::numeric_limits<qint64>::max() );

/** @brief The most an Info entry may hold: it is read whole. */
inline constexpr quint64 c_maxInfoBytes = 64 * 1024;

/**
 * @brief The bytes a backup password is derived from: Unicode NFC, then trimmed as the network password is, then UTF-8.
 *
 * **NFC first**: a Mac types "é" decomposed, Windows composed; a file made
 * on one must open on the other. Empty after the trim means no password:
 * the file is written unsealed, never sealed under an empty key.
 */
[[nodiscard]] QByteArray passwordBytes( const QString& password );

/**
 * @brief The fixed name of an entry of kind: never a path, an account or a uuid -- the names travel in clear.
 * @return Empty for End and for a kind this build does not know.
 */
[[nodiscard]] QString entryName( BackupEntryKind kind );

/**
 * @brief An entry's header as the file carries it: quint8 kind, the name as QDataStream writes a QString (quint32 byte count, UTF-16 big-endian -- never the null marker), quint64 length.
 */
[[nodiscard]] QByteArray entryHeader( quint8 kind, const QString& name, quint64 length );

} // namespace BackupFileFormat

#endif // MM_BACKUPFILEFORMAT_H
