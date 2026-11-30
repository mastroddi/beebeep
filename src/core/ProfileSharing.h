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

#ifndef MM_PROFILESHARING_H
#define MM_PROFILESHARING_H

#include <QStringList>

/**
 * @namespace ProfileSharing
 * @brief Which of the local user's profile fields only the peers allowed the full profile receive.
 *
 * **Read from the two builders, never kept by hand**: every peer gets a
 * UserIdentityPayload, the peers Core::canShareProfileWith() allows get a
 * UserProfilePayload too. contactsOnlyFields() fills a profile with a value
 * in every field, sends it through both payloads' own bytes and lists what
 * comes back only from the second -- so a field moved from one payload to
 * the other moves the profile screen's marks with it, with nothing else to
 * edit.
 */
namespace ProfileSharing
{

/**
 * @brief The profile fields that travel only in the full profile, by the key the console's user object and set_profile name them (e.g. "email").
 *
 * Computed once. The avatar is not a profile field: it goes to everyone
 * (UserAvatarPayload) and is never in the list.
 * @return The keys, sorted.
 */
[[nodiscard]] const QStringList& contactsOnlyFields();

} // namespace ProfileSharing

#endif // MM_PROFILESHARING_H
