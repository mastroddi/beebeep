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

#ifndef MM_SEPARATEIDENTITY_H
#define MM_SEPARATEIDENTITY_H

#include "SecretStoreInterface.h"

#include <QSettings>
#include <QUuid>

/**
 * @namespace SeparateIdentity
 * @brief "Use a separate identity on this computer": this data folder becomes a new person, its chats kept.
 *
 * The answer to two installations presenting one identity (the banner "Your profile is open on another device").
 * The secret store keys its entries by the local uuid (`Database/EncryptionPassword/<uuid>`,
 * `Identity/E2EPrivateKey/<uuid>`), so a new uuid alone would leave the database unreadable: **the database
 * password is copied** to the new uuid's key, and the old entry stays ("never delete, only add": a lost file finds it
 * again). **The keys are not copied**: a new identity has keys of its own, minted at the next start as for any new
 * uuid (E2EIdentityStore). The new uuid takes effect at that start; nothing running changes.
 */
namespace SeparateIdentity
{

/**
 * @brief Makes a new random uuid this data folder's identity from the next start, carrying the database password over.
 * @param settings The data folder's settings (beebeep6.ini), where the uuid is stored.
 * @param secret_store The store holding the database password under current_uuid.
 * @param current_uuid The identity running now.
 * @return The new uuid, or a null one when nothing was changed (the password could not be read or written).
 */
[[nodiscard]] QUuid apply( QSettings& settings, SecretStoreInterface& secret_store, const QUuid& current_uuid );

} // namespace SeparateIdentity

#endif // MM_SEPARATEIDENTITY_H
