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


#ifndef MM_HKDFSHA256_H
#define MM_HKDFSHA256_H

#include <QByteArray>

/**
 * @namespace HkdfSha256
 * @brief HKDF (RFC 5869) with SHA-256, extract-and-expand, no salt: the one implementation every key derivation here goes through.
 *
 * **Deliberately no salt parameter**: every input this codebase derives
 * from is already a uniformly random secret or a Diffie-Hellman output
 * meant for exactly this extract step (RFC 5869 2.2's zero-length salt),
 * and the context that separates two derivations always travels in the
 * info. One parameter fewer is one way fewer to derive two keys that
 * should have been different.
 */
namespace HkdfSha256
{

/**
 * @brief Derives @p length bytes from @p ikm under @p info.
 * @param ikm The input keying material, not empty (OpenSSL's HKDF refuses a missing key).
 * @param info The context, exactly as it is bound (a caller's label keeps its NUL by passing it with sizeof).
 * @param length The number of bytes to derive, 1 to 8160 (255 SHA-256 blocks).
 * @param out_key Filled with @p length bytes on success; left untouched on failure.
 * @return True on success.
 */
[[nodiscard]] bool derive( const QByteArray& ikm, const QByteArray& info, int length, QByteArray& out_key );

} // namespace HkdfSha256

#endif // MM_HKDFSHA256_H
