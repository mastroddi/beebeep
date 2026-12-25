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

#ifndef MM_LEGACYIMPORTREPORT_H
#define MM_LEGACYIMPORTREPORT_H

#include <QString>
#include <QStringList>

/**
 * @struct LegacyImportReport
 * @brief What ServiceHost::importLegacyInstallation() did, for the caller to show (the console today, the UI later).
 */
struct LegacyImportReport
{
  bool found = false;        ///< An old settings file was found and read.
  QString error;             ///< Why nothing was imported, when found is false or the import could not run.
  QString settingsFilePath;
  QString programVersion;
  int usersAdded = 0;
  int usersAlreadyKnown = 0;
  QStringList contactsMerged; ///< LegacyImport::contactsMerged: contacts of the file that are one person with another of it.
  int groupsAdded = 0;
  int groupsAlreadyKnown = 0;
  int refusedGroups = 0;
  bool profileUpdated = false; ///< At least one empty profile field, or the missing avatar, was filled.
  bool beehostsCopied = false;
  QString downloadFolderImported; ///< The old download folder, now also the new client's; empty when nothing was brought over.
  int presetMessagesAdded = 0;        ///< Old preset messages appended after the ones here.
  int presetMessagesAlreadyKnown = 0; ///< Old preset messages whose text was already here: skipped.
  int presetMessagesLeftOut = 0;      ///< Old preset messages the rules refused (a text too long) or past the 200 kept.
  QStringList circlesImported;   ///< The circles the import set here; empty when the old filter was off, or the circles here were already set (by the user or the administrator's rc).
  QStringList workgroupsLeftOut; ///< Old workgroups not made circles: the old filter was off, or the circles here were already set.
  QStringList circlesShortened;  ///< Old names over 32 characters, as written there; circlesImported holds them shortened.
  QStringList circlesRefused;    ///< Old names the rules refuse (an emoji, a comma...), dropped.
  bool groupUsersByCircle = false; ///< The old user list was grouped by workgroup: the interface groups it by circle.
  QString chatHistoryFilePath;     ///< The old saved chats being imported as archives (`beebeep.dat`, or its backup); empty when there were none. What was stored follows in ChatArchiveService::importFinished().
};

#endif // MM_LEGACYIMPORTREPORT_H
