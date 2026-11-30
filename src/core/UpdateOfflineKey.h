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

#ifndef MM_UPDATEOFFLINEKEY_H
#define MM_UPDATEOFFLINEKEY_H

/**
 * @file UpdateOfflineKey.h
 * @brief The raw Ed25519 public key of the update file's second signer, whose private half is kept offline.
 *
 * **Deliberately a second key with powers of its own**: the plugins' key
 * (PluginSigningKey.h) signs every release on a build machine; this one
 * is the maintainer's, its private half on a stick and
 * never on a machine that builds. A file it signs may lower the serial's
 * floor once per `floorReset`, name a download page on any https host,
 * and end the trust in the other key for the update file
 * (SmartUpdateTrust). The tests sign with keys of their own
 * (UpdateChecker::setSigningPublicKeysForTesting()).
 *
 * The same key as its PEM form, `MCowBQYDK2VwAyEAQZXv2asLaGjh92b9p8qbMpps9G0c7JzkNcSG0ujt6fU=`.
 */
inline constexpr unsigned char c_updateOfflinePublicKey[ 32 ] = {
  0x41, 0x95, 0xef, 0xd9, 0xab, 0x0b, 0x68, 0x68, 0xe1, 0xf7, 0x66, 0xfd, 0xa7, 0xca, 0x9b, 0x32,
  0x9a, 0x6c, 0xf4, 0x6d, 0x1c, 0xec, 0x9c, 0xe4, 0x35, 0xc4, 0x86, 0xd2, 0xe8, 0xed, 0xe9, 0xf5,
};

#endif // MM_UPDATEOFFLINEKEY_H
