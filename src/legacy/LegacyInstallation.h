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

#ifndef MM_LEGACYINSTALLATION_H
#define MM_LEGACYINSTALLATION_H

#include "LegacyGroupRecord.h"
#include "LegacyInstallationGroup.h"
#include "LegacyInstallationUser.h"
#include "PresetMessage.h"

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>

/**
 * @struct LegacyInstallation
 * @brief What LegacyInstallationImporter read from an old BeeBEEP 5.x installation: the local profile, the contacts, the groups.
 *
 * Plain data, nothing applied yet. **Deliberately no chat history here**:
 * the old `beebeep.dat` holds rendered HTML, not messages; only where it is
 * is kept, and LegacyChatArchiveBuilder reads it into archives.
 */
struct LegacyInstallation
{
  QString dataFolderPath;   ///< The old data folder the settings file was found in.
  QString settingsFilePath; ///< Its `beebeep.ini`.
  QString programVersion;   ///< `[Version] Program`, e.g. "5.8.6".
  int settingsVersion = 0;  ///< `[Version] Settings`: below 5 the old client wrote its saved strings in a XOR form, base64 from 5 on.

  QString userHash;         ///< `[User] LocalHash`: what tells this installation from any other, its colleagues' included; empty when it never saved one.

  // Local profile ([VCard] and [User])
  QString nickname;
  QString firstName;
  QString lastName;
  QDate birthday;
  QString email;
  QString phoneNumber;
  QString info;
  QString color;
  QByteArray photoPng; ///< The PNG bytes; empty when there was none or it is not an acceptable avatar.

  QList<LegacyInstallationUser> users;
  QList<LegacyInstallationGroup> groups;
  QList<LegacyGroupRecord> refusedGroups; ///< `[User] RefusedChats`: groups the user left; uuid left null, hasLeft set.

  QString downloadFolderPath; ///< `[Gui] DownloadDirectory`: where the old client put received files; empty when never set.
  QString beepFilePath; ///< `[Gui] BeepFilePath`: the sound 5.x played for a new message -- its own beep.wav unless the person chose another; empty when never written.
  QList<PresetMessage> presetMessages; ///< `[User] PresetMessages`, sorted by label; no ids yet (PresetMessageList mints them).

  // Workgroups, each read as the old client did: the old beebeep.rc's value
  // when it sets the key, the user's own otherwise.
  QString rcFilePath;               ///< The old `beebeep.rc` read first; empty when there was none.
  QStringList workgroups;           ///< `[Network] Workgroups`, as written.
  bool acceptsOnlyFromWorkgroups = false; ///< `[Network] AcceptConnectionsOnlyFromWorkgroups`: the filter; off, the workgroups were labels.
  bool showsUsersInWorkgroups = false;    ///< `[Gui] ShowUsersInWorkgroups`: the user list grouped by workgroup.

  QString beehostsFilePath;   ///< The old `beehosts.ini` next to the settings, when there is one.
  QString savedChatsFilePath; ///< The old `beebeep.dat`, when there is one.
  QString backupFolderPath;   ///< The old rc's `[BeeBEEP] BackupFolderPath`, where the auto-save wrote `beebeep.bak`; empty for the data folder.
};

#endif // MM_LEGACYINSTALLATION_H
