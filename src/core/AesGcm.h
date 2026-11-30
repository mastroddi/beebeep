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


#ifndef MM_AESGCM_H
#define MM_AESGCM_H

#include <QtGlobal>

/**
 * @namespace AesGcm
 * @brief AES-256-GCM through OpenSSL EVP, the one place it is called: SecurityManager's blobs, the discovery datagrams (DiscoveryDatagramKey) and the Hello's seal (HelloSeal).
 *
 * Kept apart from SecurityManager.cpp so that every seal reuses one copy
 * of the cipher code. Raw pointers and
 * sizes on purpose: each caller lays out its own header, nonce and tag
 * in one buffer and passes views into it.
 */
namespace AesGcm
{

constexpr int c_keySize = 32;   // AES-256
constexpr int c_nonceSize = 12; // GCM standard IV length
constexpr int c_tagSize = 16;   // GCM standard tag length

/**
 * @brief Encrypts plaintext under key/nonce, authenticating aad_data on top of the ciphertext.
 *
 * ciphertext_out must have room for plaintext_size bytes, tag_out for c_tagSize bytes.
 */
[[nodiscard]] bool encrypt( const quint8* key, const quint8* nonce,
                            const quint8* aad_data, int aad_size,
                            const quint8* plaintext, qsizetype plaintext_size,
                            quint8* ciphertext_out, quint8* tag_out );

/**
 * @brief Decrypts and authenticates a GCM ciphertext.
 * @return False on any error, including a failed authentication (wrong key or tampered data); plaintext_out must not be trusted then.
 */
[[nodiscard]] bool decrypt( const quint8* key, const quint8* nonce,
                            const quint8* aad_data, int aad_size,
                            const quint8* ciphertext, qsizetype ciphertext_size,
                            const quint8* tag, quint8* plaintext_out );

} // namespace AesGcm

#endif // MM_AESGCM_H
