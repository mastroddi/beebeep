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


#ifndef MM_SUPPORTFACTS_H
#define MM_SUPPORTFACTS_H

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

class Core;

/**
 * @struct SupportFacts
 * @brief What the support file says of this installation, gathered on Core's thread in one go; SupportFile reads the files later.
 *
 * Plain data, copied across threads: fromCore() takes milliseconds, so Core's thread never reads a log; the files are named here
 * and read by SupportFile, off that thread.
 *
 * **Deliberately a smaller peer row than the console's**: a support reader needs who was seen, how and with which version --
 * never the profile a peer shared with us (email, phone, birth date). The display name stays, to match the log's lines.
 */
struct SupportFacts
{
  QDateTime madeAt;          /**< When the facts were gathered: the file's name and about.json say it. */
  QJsonObject about;         /**< The version, the build, the system. */
  QJsonObject state;         /**< The node: its uuid, the port, the problems in force, the firewall's verdict, the search. */
  QJsonObject networks;      /**< The joined networks: each one's name, interface and the system's category, never its fingerprint. */
  QJsonObject networkStats;  /**< NetworkStatsJson::of(). */
  QJsonObject meshStats;     /**< MeshStatsJson::of(). */
  QJsonArray peers;          /**< Every remote user known: uuid, display name, status, version, 5.x or not, link facts. */
  QString dataFolder;        /**< The data folder: the crash reports are under it. */
  QString logFolder;         /**< Where the dated log files are. */
  QString settingsFilePath;  /**< beebeep6.ini; empty for none. */
  QString rcFilePath;        /**< The administrator's beebeep.rc; empty, or a path with no file, for none. */
  QStringList hostsFilePaths; /**< The beehosts.ini files this start read; a path with no file is skipped. */
  QString destinationFolder; /**< Where the file goes: where received files go. */

  /** @brief Gathers the facts of core as they are now; on Core's thread. */
  [[nodiscard]] static SupportFacts fromCore( Core& core );
};

#endif // MM_SUPPORTFACTS_H
