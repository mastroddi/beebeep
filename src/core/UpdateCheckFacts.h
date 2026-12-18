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

#ifndef MM_UPDATECHECKFACTS_H
#define MM_UPDATECHECKFACTS_H

#include <QString>
#include <QUrlQuery>

/**
 * @struct UpdateCheckFacts
 * @brief The six coarse facts the update check tells the site, each shared by thousands of installations.
 *
 * `v` the version as About shows it, `os` the build's platform, `osv` the
 * system's major version (Windows 10 or 11 by its build number, nothing on
 * Linux), `arch` the machine's, `pkg` InstallationPackage's, `lang` the
 * interface's. **Each value from an allow-list**: anything outside it goes
 * as "other", never a free string. **Never** an id, a host or user name, a
 * count of anything, the network, the full system version, the region.
 *
 * **The one place**: the support file's language and package come from here
 * too, so the two never disagree. **Keys only grow**: never renamed, never
 * a changed meaning; a new one appended (the site ignores what it does not
 * know).
 */
struct UpdateCheckFacts
{
  QString version;                /**< `v`: "5.99.2-5100", else "other". */
  QString operatingSystem;        /**< `os`: "windows", "macos", "linux", "android", "ios", else "other". */
  QString operatingSystemVersion; /**< `osv`: a major version ("11", "15"); empty on Linux; else "other". */
  QString architecture;           /**< `arch`: "x64", "arm64", else "other". */
  QString package;                /**< `pkg`: InstallationPackage's kind, else "other". */
  QString language;               /**< `lang`: "it", "pt-BR"; "en" with no translation; else "other". */

  /** @brief This installation's facts; translation_language is the loaded translation's language ("it", "pt_BR"), empty for none. */
  [[nodiscard]] static UpdateCheckFacts ofThisInstallation( const QString& translation_language );

  /** @brief The query, its keys always in the order v, os, osv, arch, pkg, lang. */
  [[nodiscard]] QUrlQuery toQuery() const;

  /** @brief `v` from QCoreApplication::applicationVersion(). */
  [[nodiscard]] static QString versionFrom( const QString& application_version );

  /** @brief `osv` from the build's `os` and QSysInfo's productVersion() and kernelVersion() ("10.0.22631": build 22000 and up is 11). */
  [[nodiscard]] static QString operatingSystemVersionFrom( const QString& operating_system, const QString& product_version, const QString& kernel_version );

  /** @brief `arch` from QSysInfo::currentCpuArchitecture(). */
  [[nodiscard]] static QString architectureFrom( const QString& cpu_architecture );

  /** @brief `pkg` from InstallationPackage's answer. */
  [[nodiscard]] static QString packageFrom( const QString& package_kind );

  /** @brief `lang` from the translation's language: "pt_BR" is "pt-BR", none is "en". */
  [[nodiscard]] static QString languageFrom( const QString& translation_language );
};

#endif // MM_UPDATECHECKFACTS_H
