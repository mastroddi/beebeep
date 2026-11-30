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

#ifndef MM_LOCALIDENTITYRESOLUTION_H
#define MM_LOCALIDENTITYRESOLUTION_H

#include "LocalIdentity.h"

#include <QUuid>

/**
 * @struct LocalIdentityResolution
 * @brief This installation's own uuid as LocalIdentityStore::resolve() found it, and what it came from.
 *
 * **Deliberately carries the seed**: the account and domain a derived uuid
 * came from are what this installation announces as its OS account
 * (LocalIdentity::accountToAnnounce()), so the announcement keeps deriving
 * the uuid after the network's DNS suffix has changed. Every other source
 * has an empty seed and announces none.
 */
struct LocalIdentityResolution
{
  /** Where uuid came from. Local to one process: never serialized, never compared across versions. */
  enum class Source
  {
    Stored,           /**< Stored by an earlier launch (Identity/LocalUuid): never derived again. */
    Derived,          /**< Derived from the OS account now, not stored yet: stored at the first database open under it. */
    Generated,        /**< Nothing to derive and nothing stored: a fresh random uuid, stored at once. */
    Kept,             /**< The default folder's identity the keyring kept (a folder lost, BeeBEEP reinstalled): stored at once. */
    Overridden        /**< `--identity-seed`, or beside a stored value that does not parse (LocalIdentityStore::storedUuidUnreadable()): this run only, never stored. */
  };

  QUuid uuid;                          /**< This installation's identity; never null once resolved. */
  LocalIdentity::OsAccountInfo seed;   /**< The account and domain uuid was derived from; empty unless it was. */
  Source source{ Source::Generated };  /**< See Source. */
  bool holdsDatabasePassword{ false }; /**< The secret store held a database password under uuid when it was chosen. */
};

#endif // MM_LOCALIDENTITYRESOLUTION_H
