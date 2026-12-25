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

#ifndef MM_LEGACYIMPORT_H
#define MM_LEGACYIMPORT_H

#include "CircleList.h"
#include "GroupPayload.h"
#include "KnownAddress.h"
#include "LegacyGroupRecord.h"
#include "LegacyUserRecord.h"
#include "User.h"
#include "UserProfile.h"

#include <QList>
#include <QString>
#include <QStringList>

/**
 * @struct LegacyImport
 * @brief An old installation turned into what the new client stores: native users, groups and profile for Core, legacy records for LegacyDirectory.
 *
 * Built by LegacyInstallationImporter::toImport(), applied by
 * ServiceHost::importLegacyInstallation(). Users carry no VNumber yet
 * (ID_INVALID): Core assigns one to each user it does not already know.
 */
struct LegacyImport
{
  QList<User> users;          ///< Every contact and every group member, once each, never the local user.
  QStringList contactsMerged; ///< The names of the contacts left out because another of the file is the same installation (the same hash twice), or an older record with no hash.
  QList<GroupPayload> groups; ///< Groups the user is still in; every member an admin, as for any old group.
  UserProfile localProfile;   ///< Only the fields the old profile had.
  QByteArray localAvatarPng; ///< Empty when the old profile had no usable picture.

  QList<LegacyUserRecord> directoryUsers; ///< users and the 6.x identities the file names, as the directory already learned them.
  QList<LegacyGroupRecord> directoryGroups; ///< Every group id, the refused ones with hasLeft.
  QList<KnownAddress> directoryAddresses;

  QString beehostsFilePath;

  CircleList circles;            ///< The old workgroups as circles, when the old filter was on; empty otherwise.
  QStringList workgroupsLeftOut; ///< The old workgroups, when the filter was off: labels there, as circles they would hide people.
  QStringList circlesShortened;  ///< Old names over CircleName::c_maxLength, as written there; circles holds them shortened.
  QStringList circlesRefused;    ///< Old names the rules refuse otherwise (an emoji, a comma), or that would overfill the list: dropped.
  bool groupUsersByCircle = false; ///< The old user list was grouped by workgroup.
};

#endif // MM_LEGACYIMPORT_H
