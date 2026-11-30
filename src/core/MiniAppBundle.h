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



#ifndef MM_MINIAPPBUNDLE_H
#define MM_MINIAPPBUNDLE_H

#include <QByteArray>
#include <QHash>
#include <QString>

/**
 * @class MiniAppBundle
 * @brief A mini-app bundle's files, read into memory and checked against their SHA-256, as MiniAppServer serves them.
 *
 * **Deliberately served from memory, never from a path join at request
 * time**: a request is a lookup in this map, so a path that climbs out of
 * the bundle has nothing to find, and a file changed on disk after the
 * check is never served -- the check and the bytes served are the same
 * read. The map is what the signed manifest lists (`"bundle": { "files":
 * { path: sha256 } }`): a file on disk it does not list is not read, a
 * listed one that is missing, too big, or does not match is a refusal.
 *
 * A value type, cheap to share: the files are implicitly shared
 * QByteArrays.
 */
class MiniAppBundle
{
public:
  /** @brief At most this many files in a bundle: a decode bound, not a tunable. */
  static constexpr int c_maxFiles = 1024;

  /** @brief The SDK file BeeBEEP serves itself beside every bundle's files; a bundle may not ship one of its own. */
  static const QString c_sdkFileName;

  MiniAppBundle() = default;

  /**
   * @brief Reads every file of expected_sha256 (bundle-relative path -> 32-byte SHA-256) from folder and checks it.
   * @param folder The bundle's folder; only the files expected_sha256 lists are read from it.
   * @param expected_sha256 Bundle-relative path -> 32-byte SHA-256, from the signed manifest.
   * @param entry The page the session opens: one of the files, an `.html`.
   * @param max_bytes [Plugins] bundleMaxBytes: every file together.
   * @param error Set to why, in English, when the result is invalid.
   * @return The bundle, or an invalid one: an unsafe path, a type not in the MIME table, the SDK's own name, a missing or changed file, the bounds.
   */
  [[nodiscard]] static MiniAppBundle load( const QString& folder, const QString& entry, const QHash<QString, QByteArray>& expected_sha256, qint64 max_bytes,
                                           QString* error = nullptr );

  /** @brief The Content-Type a bundle file of path's extension is served with; empty when the extension is not one a bundle may carry. */
  [[nodiscard]] static QByteArray mimeTypeFor( const QString& path );

  /** @brief True for a path a bundle may name: relative, `/`-separated, no empty, `.` or `..` segment, no backslash, colon or control character. */
  [[nodiscard]] static bool isBundlePath( const QString& path );

  /**
   * @brief True for a name at a bundle's top that is BeeBEEP's, never the bundle's: the SDK file, `manifest.json` and its `.sig`.
   *
   * **Deliberately case-blind**: the installer writes the checked manifest first and every listed file after it, and a case-blind
   * disk (Windows, macOS) takes `Manifest.JSON` for `manifest.json` -- a listed file of that name would replace, after every check,
   * the very manifest the signature and the hashes were checked against.
   */
  [[nodiscard]] static bool isBeeBeepsOwn( const QString& path );

  [[nodiscard]] bool isValid() const noexcept { return !m_entry.isEmpty(); }
  /** @brief The page a session opens. */
  [[nodiscard]] const QString& entry() const noexcept { return m_entry; }
  /** @brief The bytes of path, or nullptr when the bundle has no such file. */
  [[nodiscard]] const QByteArray* file( const QString& path ) const;
  /** @brief How many files. */
  [[nodiscard]] qsizetype fileCount() const noexcept { return m_files.size(); }
  /** @brief Every file's bytes together. */
  [[nodiscard]] qint64 totalBytes() const noexcept { return m_totalBytes; }

  /**
   * @brief The bundle's icon, a PNG already checked at registration (its SHA-256 the manifest's, 256 x 256): the page's favicon.
   *
   * **Deliberately given, not looked up among the files**: the plugin keeps
   * the icon it checked when it was registered, header included, and the
   * session serves that one -- a file named as the icon but refused then is
   * never a favicon.
   */
  void setIconPng( const QByteArray& png ) { m_iconPng = png; }
  /** @brief The icon's PNG; empty when the bundle has none. */
  [[nodiscard]] const QByteArray& iconPng() const noexcept { return m_iconPng; }

private:
  QString m_entry;
  QHash<QString, QByteArray> m_files;
  qint64 m_totalBytes{ 0 };
  QByteArray m_iconPng;
};

#endif // MM_MINIAPPBUNDLE_H
