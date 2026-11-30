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
#ifndef MM_LINKCAPABILITY_H
#define MM_LINKCAPABILITY_H

#include <QtGlobal>

/**
 * @brief One bit of UserPreferences::linkCapabilities(): what a node can open or understand beyond the LAN.
 *
 * Announced on every connect, so a sender chooses by what the peer says it
 * can do. **Deliberately bits and not the operating system's name to
 * choose by**: two phones of one system differ in their radios, and a
 * desktop may lack the rights a way needs -- the name is for a person to
 * read, the choice reads the bits.
 * **Append-only bits, explicit values**, each set only by a build that has
 * what it names. **A bit a receiver does not know is kept and ignored**,
 * never a malformed payload: it is a newer peer's ability, not garbage.
 */
enum class LinkCapability : quint32
{
  LanEndpoints = 0x00000001,  /**< Understands Message::Type::LanEndpoints: the LAN endpoints sent over a Bluetooth link. */
  ReducedPhotos = 0x00000002  /**< Shows a photo reduced to fit Bluetooth as such: the file offer's flag. */
};

#endif // MM_LINKCAPABILITY_H
