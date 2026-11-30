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

#ifndef MM_LEGACYINSTALLATIONUSER_H
#define MM_LEGACYINSTALLATIONUSER_H

#include "LegacyUserRecord.h"
#include "NetworkAddress.h"

#include <QDate>
#include <QDateTime>
#include <QString>

/**
 * @struct LegacyInstallationUser
 * @brief One contact of an old BeeBEEP 5.x installation, as its `[User] List` saved it (old `Protocol::saveUserRecord()`).
 *
 * record holds what the bridge knows a user by (nickname, account,
 * domain, hash; its uuid left null until LegacyDirectory::userUuid()
 * computes it); the other fields are the contact's saved details.
 */
struct LegacyInstallationUser
{
  LegacyUserRecord record;
  NetworkAddress networkAddress; ///< Where the old client last reached the contact; may be invalid.
  bool isFavorite = false;
  QString color;
  QDateTime lastConnection;
  QDate birthday;
  QString firstName;
  QString lastName;
  QString email;
  QString phoneNumber;
  QString hostName;
};

#endif // MM_LEGACYINSTALLATIONUSER_H
