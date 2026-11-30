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

#ifndef MM_WINDOWSACCOUNTFACTS_H
#define MM_WINDOWSACCOUNTFACTS_H

#include <QString>

/**
 * @brief What Windows says about who is signed in: LocalIdentity::accountFromWindowsFacts() decides from these, with no call to the system.
 *
 * **Deliberately bare camelCase fields**: a plain data holder.
 */
struct WindowsAccountFacts
{
  bool joinedToDomain{ false }; /**< NetGetJoinInformation() said NetSetupDomainName: a workgroup or nothing is false. */
  QString joinName;             /**< The name it gave: the domain's short name when joined. */
  QString samCompatibleName;    /**< GetUserNameExW( NameSamCompatible ): DOMAIN\\account, or HOST\\account for a local one; empty if refused. */
  QString environmentUser;      /**< USERNAME, used only when the name above is refused. */
  QString dnsDomain;            /**< The configured DNS suffix: says nothing by itself about a domain. */
  QString hostName;
};

#endif // MM_WINDOWSACCOUNTFACTS_H
