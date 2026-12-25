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

#ifndef MM_LEGACYUSERRECORD_H
#define MM_LEGACYUSERRECORD_H

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QUuid>

/**
 * @struct LegacyUserRecord
 * @brief What the legacy bridge knows about one user in the old generation's own terms, keyed by the native uuid.
 *
 * Kept by LegacyDirectory and persisted by LegacyDatabase in
 * `beelegacy.db`, never in `beebeep.db`: the user itself is an ordinary
 * native User there, and this is only what is legacy *about* them.
 *
 * The four identifying fields have the names and meaning of an old member
 * record and of the matching HELLO sub-fields.
 */
struct LegacyUserRecord
{
  QUuid uuid;
  QString nickname;
  QString accountName;
  QString domainName;
  QString userHash;
  bool isNewGeneration = false; ///< A user of the new client: its hash on the old wire is its uuid.
  QDateTime lastSeenAt;         ///< Last accepted HELLO from this user; invalid when only ever listed by another peer.
  bool isListedOnly = false;    ///< Known only from another peer's member list: never heard from itself, nor seen as a native peer. LegacyDirectory keeps a bounded number of these.

  QString boundHash;            ///< The hash of the one 5.x installation this row stands for; empty while none is bound (a user only listed by others, a native one never met on 5.x). What waits for the row leaves only to a peer presenting it.
  QStringList earlierHashes;    ///< The hashes the row was bound to before a 5.x that looked reinstalled took it, the oldest first: one that says hello again was no reinstall, and is a user of its own.
  QString hostName;             ///< The computer the last accepted HELLO came from; empty before 5.7.7 and for a row never heard.

  [[nodiscard]] bool operator==( const LegacyUserRecord& ) const = default;
};

#endif // MM_LEGACYUSERRECORD_H
