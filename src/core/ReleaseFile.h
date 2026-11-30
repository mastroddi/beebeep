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

#ifndef MM_RELEASEFILE_H
#define MM_RELEASEFILE_H

#include <QByteArray>
#include <QString>

/**
 * @class ReleaseFile
 * @brief One `latest.json`, read and checked: its serial, and the version and download page it names for one platform.
 *
 * The file is static and the same for everybody, signed apart (its
 * `.sig`, checked by UpdateChecker before this reads a byte):
 *
 *     { "kind": "net.beebeep.latest", "serial": 7,
 *       "releases": [ { "platform": "linux", "version": "6.0.1",
 *                       "page": "https://www.beebeep.net/download/" } ] }
 *
 * **`kind` first**: any other signed file -- a plugin's manifest, the
 * Mini Apps catalogue -- is never taken for this one. **`serial` an
 * integer above 0**, never a date. **One entry per platform**: a platform
 * missing is no notice, not a failure, since a store may hold one back.
 * **`page` https**, never an installer, never plain http nor another
 * scheme nor a user name: a signed file pointing there is a mistake to
 * stop, so the whole file is refused. Whether it is on beebeep.net or a
 * subdomain is pageOnSite(): only the offline key may name another host
 * (SmartUpdateTrust).
 *
 * **Two optional keys only the offline key's signature makes count**
 * (SmartUpdateTrust): `"floorReset": <integer above 0>` lowers the
 * serial's floor once per number, `"onlineKeyRevoked": true` ends the
 * online key's trust for the update file. Present with another type, the
 * whole file is refused.
 *
 * **Fields only grow**: keys this reader does not know are ignored, the
 * file's and each entry's alike.
 */
class ReleaseFile
{
public:
  /** @brief The `kind` this file carries, for ever. */
  static constexpr char c_kind[] = "net.beebeep.latest";

  /** Where a newer BeeBEEP is found when no file named a page: the address every 5.x updater already knows -- the upgrade nudge, the "newer version" database screen. */
  static constexpr char c_defaultPage[] = "https://www.beebeep.net/download";

  /** @brief The most bytes read of the file: a few hundred are expected. */
  static constexpr qsizetype c_maxBytes = 64 * 1024;

  /**
   * @brief Reads \p bytes for \p platform.
   * @param bytes The file, exactly as signed.
   * @param platform "windows", "macos", "linux", "android" or "ios" (platformName() for this build).
   * @param ok Set to false when the file is refused: not JSON, too long, another kind, no serial, a floorReset or onlineKeyRevoked of another type, an entry of this platform without a version or with a page that is not https. May be null.
   * @return The file read; a default one when refused.
   */
  [[nodiscard]] static ReleaseFile fromJson( const QByteArray& bytes, const QString& platform, bool* ok );

  /** @brief This build's platform word, as the file names it. */
  [[nodiscard]] static QString platformName();

  /** @brief The file's serial; 0 for a refused one. */
  [[nodiscard]] inline qint64 serial() const noexcept;

  /** @brief The version named for the platform read; empty when the file names none. */
  [[nodiscard]] inline const QString& version() const noexcept;

  /** @brief Its download page; empty when the file names none. */
  [[nodiscard]] inline const QString& page() const noexcept;

  /** @brief True when page() is on beebeep.net or a subdomain, or there is none. */
  [[nodiscard]] inline bool pageOnSite() const noexcept;

  /** @brief The file's `floorReset`; 0 when it has none. */
  [[nodiscard]] inline qint64 floorReset() const noexcept;

  /** @brief The file's `onlineKeyRevoked`; false when it has none. */
  [[nodiscard]] inline bool onlineKeyRevoked() const noexcept;

private:
  qint64 m_serial{ 0 };
  QString m_version;
  QString m_page;
  bool m_pageOnSite{ true };
  qint64 m_floorReset{ 0 };
  bool m_onlineKeyRevoked{ false };
};

inline qint64 ReleaseFile::serial() const noexcept { return m_serial; }
inline const QString& ReleaseFile::version() const noexcept { return m_version; }
inline const QString& ReleaseFile::page() const noexcept { return m_page; }
inline bool ReleaseFile::pageOnSite() const noexcept { return m_pageOnSite; }
inline qint64 ReleaseFile::floorReset() const noexcept { return m_floorReset; }
inline bool ReleaseFile::onlineKeyRevoked() const noexcept { return m_onlineKeyRevoked; }

#endif // MM_RELEASEFILE_H
