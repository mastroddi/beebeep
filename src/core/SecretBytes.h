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

#ifndef MM_SECRETBYTES_H
#define MM_SECRETBYTES_H

#include <QByteArray>
#include <QString>

#include <cstddef>

#include <openssl/crypto.h>

/**
 * @namespace SecretBytes
 * @brief The one way key material is wiped before its memory goes back: OpenSSL's cleanse, which the compiler may not drop.
 *
 * **Deliberately one place** for every key, nonce, shared secret and digest
 * of a key that BeeBEEP holds for a moment: a plain fill before a free is
 * an assignment nobody reads afterwards, and an optimizer may remove it.
 */
namespace SecretBytes
{

/** @brief Overwrites size bytes at data; nothing for none. */
inline void wipe( void* data, std::size_t size ) noexcept
{
  if( data != nullptr && size > 0 )
    OPENSSL_cleanse( data, size );
}

/** @brief Overwrites every byte bytes holds; nothing for an empty array. */
inline void wipe( QByteArray& bytes ) noexcept
{
  if( !bytes.isEmpty() )
    wipe( bytes.data(), static_cast<std::size_t>( bytes.size() ) );
}

/**
 * @brief Overwrites every character text holds, in its own buffer; nothing for an empty text.
 *
 * **A shared text is detached first**: another QString holding the same characters keeps them, and only this
 * holder's copy is overwritten -- wipe a password where it was handed over by move, so no other holder exists.
 */
inline void wipe( QString& text ) noexcept
{
  if( !text.isEmpty() )
    wipe( text.data(), static_cast<std::size_t>( text.size() ) * sizeof( QChar ) );
}

} // namespace SecretBytes

#endif // MM_SECRETBYTES_H
