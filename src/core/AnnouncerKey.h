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

#ifndef MM_ANNOUNCERKEY_H
#define MM_ANNOUNCERKEY_H

#include <QByteArray>

#if !defined( QT_NO_DEBUG )
#include "SigningIdentity.h"
#endif

/**
 * @brief BeeBEEP's announcer key: what authorises a venue's announcement over Bluetooth.
 *
 * A receiver shows a venue only when this key signed its key and name
 * (CompactAnnouncementPayload::isAuthorisedBy()). The real pair is an
 * offline key, as the update file's: its public half is compiled in here
 * once it exists, its private half never leaves the maintainer.
 *
 * **Deliberately none in a released build until then**: an empty key
 * authorises nobody, so a release hears no venue rather than a key anyone
 * could sign with. **A Debug build has a test announcer** whose seed is in
 * the source: tests and the Debug console sign with it, and no released
 * build ever accepts it.
 */
namespace AnnouncerKey
{
/** @brief The raw Ed25519 public key a venue's authorisation is checked against; empty: none is authorised. */
[[nodiscard]] QByteArray publicKey();

#if !defined( QT_NO_DEBUG )
/** @brief A Debug build's test announcer: signs the tests' and the Debug console's authorisations. */
[[nodiscard]] SigningIdentity debugTestAnnouncer();
#endif
} // namespace AnnouncerKey

#endif // MM_ANNOUNCERKEY_H
