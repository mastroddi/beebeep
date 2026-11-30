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


#ifndef MM_PLUGINSIGNINGKEY_H
#define MM_PLUGINSIGNINGKEY_H

/**
 * @file PluginSigningKey.h
 * @brief The raw Ed25519 public key every plugin library must be signed with to be loaded.
 *
 * **Deliberately a constant compiled into `core`**, never a file: a key
 * read from disk is a key an ordinary user can replace, and then any
 * library dropped in the plugin folder loads with the process's rights.
 * The matching private key is the maintainer's, kept outside the
 * repository (`sdk/sign_plugin.sh` says where); `[Plugins]
 * AllowUnsigned=true` in the rc file is the development bypass, an
 * administrator's choice. PluginLoader::setSigningPublicKey() is the
 * tests' seam.
 */
inline constexpr unsigned char c_pluginSigningPublicKey[ 32 ] = {
  0x80, 0xa9, 0x94, 0xd1, 0xfa, 0x6c, 0x31, 0x9f, 0xf1, 0xb3, 0x94, 0xba, 0x30, 0x66, 0x1a, 0x88,
  0x29, 0xe9, 0xf2, 0xb7, 0xd5, 0x3f, 0x81, 0x4f, 0x1e, 0xd9, 0x6f, 0xf2, 0xfd, 0xee, 0x33, 0xb5,
};

#endif // MM_PLUGINSIGNINGKEY_H
