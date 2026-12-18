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

#include "LocalIdentity.h"

#include <QHostInfo>
#include <QProcessEnvironment>

namespace LocalIdentity
{

DirectoryNames directoryNames()
{
  return DirectoryNames(); // no domain's own names here
}

OsAccountInfo detectOsAccount()
{
  // Linux and macOS: none of them have a centralized-domain concept
  // comparable to Windows Active Directory, so the weak heuristic every
  // platform shares -- an OS account name plus whatever DNS domain suffix
  // happens to be configured.
  OsAccountInfo account;
  account.hostName = QHostInfo::localHostName();
#if defined( Q_OS_IOS ) || defined( Q_OS_ANDROID )
  // **Deliberately no account on a phone or a tablet**: an app sandbox has
  // no user account of its own, and what the environment says names the
  // platform, not the person -- iOS's USER is "mobile" on every iPhone and
  // iPad, so every one of them derived the same identity and two of them
  // took each other for themselves. No account: the caller generates a
  // random uuid, stored at the first start, and asks for a nickname.
  return account;
#else
  const QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
  account.accountName = environment.value( QStringLiteral( "USER" ) );
  if( account.accountName.isEmpty() )
    account.accountName = environment.value( QStringLiteral( "USERNAME" ) );
  account.domainName = QHostInfo::localDomainName();
  return account;
#endif
}

} // namespace LocalIdentity
