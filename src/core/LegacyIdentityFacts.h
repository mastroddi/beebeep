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

#ifndef MM_LEGACYIDENTITYFACTS_H
#define MM_LEGACYIDENTITYFACTS_H

#include <QString>

/**
 * @struct LegacyIdentityFacts
 * @brief What this person's own BeeBEEP 5.x installation on this machine says about who they are, read at the start.
 *
 * An account name is a person only where nobody else has it: in an office
 * whose computers all came with the same one, the installation's hash is
 * what tells them apart (LegacyDirectory::userUuid()).
 */
struct LegacyIdentityFacts
{
  bool isInstalled = false;         ///< There is a 5.x installation of this account here.
  QString userHash;                 ///< Its own hash; empty when it saved none.
  bool isOwnAccountShared = false;  ///< Its contacts include somebody else with this very account: another hash, the same uuid derived.
  bool hasSharedAccounts = false;   ///< Two or more of its contacts, or one and this person, have one account.
};

#endif // MM_LEGACYIDENTITYFACTS_H
