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


#ifndef MM_MINIAPPARCHIVE_H
#define MM_MINIAPPARCHIVE_H

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

#include <optional>

/**
 * @class MiniAppArchive
 * @brief A mini-app bundle as one file, `<id>-<version>.beebundle`: BeeBEEP's own framed payload, read with bounds -- never a zip.
 *
 * ```
 * "BEEBUNDLE" (9 raw bytes)  quint8 format (2)
 * QByteArray manifest        the bytes of manifest.json, exactly as signed
 * QByteArray signature       manifest.json.sig; empty when the bundle is unsigned
 * quint32 count              the files
 * count x { QByteArray path (UTF-8), quint32 size }
 * QByteArray packed          qCompress() of every file's bytes, one after the other in the list's order
 * ```
 * `QDataStream` pinned to `Qt_6_0`/`BigEndian` for ever, as every payload of ours; a later format only appends (the format byte says
 * what follows), and a reader reads what it knows. **Why not a zip**: Qt's zip reader is private API, so a zip means a new library
 * on five platforms; and a zip reader is a classic attack surface -- paths climbing out, bombs, duplicate names, a central directory
 * that disagrees with the local headers, symbolic links -- where this reader is a few bounded `QDataStream` reads that only fill a
 * list. What a zip would give -- opening it with any tool -- `sdk/bundle_archive.py unpack` gives.
 *
 * **The files compressed as one stream** (format 2): a game's files share most of their text -- the same engine in every module,
 * a deck's cards the same drawing -- and one stream compresses across them, where a file compressed alone cannot (a card game
 * went from 164 KB to 124). The list says each file's size, so the total is read and checked before anything is allocated. **Deliberately format 1 is not read**: each file compressed alone, written before 6.0.0, when nothing was to be
 * read back; a file of it is refused with words that say to make it again.
 *
 * **The archive is not signed, its manifest is**: the manifest lists every file's SHA-256, one signature covers the lot, and the
 * installer (MiniAppInstaller) checks all of it before a byte reaches the disk. This class only frames and unframes; it checks the
 * bounds -- the number of files, their total from the list before the stream is read and the stream's own claim against it, both
 * before anything is uncompressed (a bomb never gets allocated) -- and that a path is one a bundle may carry
 * (MiniAppBundle::isBundlePath()), no more.
 */
class MiniAppArchive
{
public:
  MiniAppArchive() = delete;

  static constexpr quint8 c_formatVersion = 2;

  /** @brief What an archive holds, unframed and unchecked beyond its bounds. */
  struct Content
  {
    QByteArray manifest;
    QByteArray signature;
    QList<QPair<QString, QByteArray>> files; /**< Bundle-relative path -> its bytes, in the archive's order. */
  };

  /** @brief The framed bytes of manifest (and signature, possibly empty) with files (path -> bytes, written in path order). */
  [[nodiscard]] static QByteArray pack( const QByteArray& manifest, const QByteArray& signature, const QList<QPair<QString, QByteArray>>& files );

  /**
   * @brief The archive of the bundle folder: its `manifest.json`, its signature if there is one, and every file the manifest lists.
   * @param folder A bundle folder, as MiniAppBundle::load() reads it.
   * @param error Set to why, in English, when the result is empty.
   */
  [[nodiscard]] static QByteArray packFolder( const QString& folder, QString* error );

  /**
   * @brief Unframes bytes. Empty (invalid) with *error set when it is not an archive of this format or any bound is crossed.
   * @param bytes An archive as pack() wrote it; untrusted.
   * @param max_bytes Every file together, uncompressed: [Plugins] bundleMaxBytes.
   * @param error Set to why, in English, when the result is empty.
   */
  [[nodiscard]] static std::optional<Content> unpack( const QByteArray& bytes, qint64 max_bytes, QString* error );
};

#endif // MM_MINIAPPARCHIVE_H
