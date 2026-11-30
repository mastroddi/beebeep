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

// Vendored from the old BeeBEEP 5.x tree (src/core/Rijndael.h, svn r1592).
// The declarations are the original ones, only moved into a namespace so
// the reference-implementation names can never clash with another
// Rijndael/AES symbol linked into the binary.

#ifndef MM_LEGACY_RIJNDAEL_H
#define MM_LEGACY_RIJNDAEL_H

/**
 * @namespace LegacyRijndael
 * @brief The public-domain Rijndael reference implementation the old BeeBEEP 5.x generation encrypts its connections with.
 *
 * **Deliberately `unsigned long` round keys, as in the original**: the
 * values stored never exceed 32 bits, so the result is identical whether
 * `unsigned long` is 32 (Windows) or 64 bits (Linux, macOS, Android, iOS),
 * which is exactly how the old generation already interoperates across
 * those platforms. Only LegacyCipher calls into this.
 */
namespace LegacyRijndael
{

int rijndaelSetupEncrypt(unsigned long *rk, const unsigned char *key, int keybits);
int rijndaelSetupDecrypt(unsigned long *rk, const unsigned char *key, int keybits);
void rijndaelEncrypt(const unsigned long *rk, int nrounds, const unsigned char plaintext[16], unsigned char ciphertext[16]);
void rijndaelDecrypt(const unsigned long *rk, int nrounds, const unsigned char ciphertext[16], unsigned char plaintext[16]);

#define KEYLENGTH(keybits) ((keybits)/8)
#define RKLENGTH(keybits)  ((keybits)/8+28)
#define NROUNDS(keybits)   ((keybits)/32+6)

} // namespace LegacyRijndael

#endif // MM_LEGACY_RIJNDAEL_H
