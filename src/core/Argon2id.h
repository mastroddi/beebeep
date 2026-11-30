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


#ifndef MM_ARGON2ID_H
#define MM_ARGON2ID_H

#include "Argon2idFailure.h"

#include <QByteArrayView>
#include <QtGlobal>

#include <cstddef>

/**
 * @namespace Argon2id
 * @brief Argon2id (RFC 9106) through the reference implementation built into core: the key derivation of a password that a
 * person may have chosen.
 *
 * **Why not PBKDF2 there**: PBKDF2 needs almost no memory, so a graphics card tries millions of passwords a second against
 * a stolen file; Argon2id makes every guess fill and walk @p memory_kib of memory, which is what a card cannot do in
 * parallel. **Why not OpenSSL's**: it has Argon2 from 3.2 on, and the Linux releases' and Android's OpenSSL are older -- the
 * reference code gives the same bytes everywhere (checked against RFC 9106's vector and against OpenSSL's own Argon2id).
 */
namespace Argon2id
{

/** @brief The largest parameters derive() accepts: they bound what a file's header can make a reader spend (1 GiB, 15 passes, 15 lanes). The memory's floor is Argon2's own, 8 KiB per lane. */
inline constexpr quint32 c_maxMemoryKib = 1024 * 1024;
inline constexpr quint32 c_maxTimeCost = 15;
inline constexpr quint32 c_maxLanes = 15;

/**
 * @brief Derives @p length bytes from @p password and @p salt.
 * @param password The password, not empty.
 * @param salt The salt, at least 8 bytes.
 * @param time_cost Passes over the memory, 1 to c_maxTimeCost.
 * @param memory_kib Memory in KiB, from 8 per lane to c_maxMemoryKib.
 * @param lanes Parallel lanes, 1 to c_maxLanes (computed one after the other here: the same result).
 * @param out_key Room for @p length bytes; filled on success, cleansed on failure.
 * @param length The number of bytes to derive, at least 4.
 * @param secret RFC 9106's optional key K: empty in BeeBEEP, given by the tests that check the RFC's vector.
 * @param associated_data RFC 9106's optional X: likewise.
 * @param failure Set to why no key came, Failure::None on success, when not null.
 * @return True on success.
 */
[[nodiscard]] bool derive( QByteArrayView password, QByteArrayView salt, quint32 time_cost, quint32 memory_kib, quint32 lanes,
                           quint8* out_key, int length, QByteArrayView secret = {}, QByteArrayView associated_data = {},
                           Failure* failure = nullptr );

/** @brief Takes @p bytes of memory into @p memory: 0 on success, as the library's allocation callback. */
using Allocate = int ( * )( quint8** memory, std::size_t bytes );
/** @brief Gives back what an Allocate took. */
using Deallocate = void ( * )( quint8* memory, std::size_t bytes );

/**
 * @brief derive() with its memory taken from @p allocate and given back to @p deallocate.
 *
 * **Only a test calls it**: an allocation that fails is how a test sees
 * Failure::OutOfMemory without exhausting the machine (a memory limit on
 * the process breaks under a sanitizer); the product calls derive(), whose
 * memory is the library's own.
 */
[[nodiscard]] bool deriveWithAllocator( Allocate allocate, Deallocate deallocate, QByteArrayView password, QByteArrayView salt, quint32 time_cost,
                                        quint32 memory_kib, quint32 lanes, quint8* out_key, int length, Failure* failure );

} // namespace Argon2id

#endif // MM_ARGON2ID_H
