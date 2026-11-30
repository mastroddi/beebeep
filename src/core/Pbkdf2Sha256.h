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


#ifndef MM_PBKDF2SHA256_H
#define MM_PBKDF2SHA256_H

#include <QByteArrayView>

/**
 * @namespace Pbkdf2Sha256
 * @brief PBKDF2-HMAC-SHA256 (RFC 8018) through OpenSSL: the one implementation every key derived from a password goes through.
 *
 * **OpenSSL's, not QPasswordDigestor**: the two give the same bytes (the
 * same RFC), but Qt's runs its HMAC loop in Qt's own code -- about 11 times
 * slower against Qt's release libraries and about 29 times slower against
 * its debug ones, at the 210000 iterations used here. A guesser never runs
 * Qt's loop, so that time only slowed BeeBEEP down, not an attacker.
 */
namespace Pbkdf2Sha256
{

/**
 * @brief Derives @p length bytes from @p password and @p salt in @p iterations rounds.
 * @param password The password, not empty.
 * @param salt The salt, as it is bound (may be empty, though no caller here passes one).
 * @param iterations At least 1.
 * @param out_key Room for @p length bytes; filled on success, cleansed on failure.
 * @param length The number of bytes to derive, at least 1.
 * @return True on success.
 */
[[nodiscard]] bool derive( QByteArrayView password, QByteArrayView salt, int iterations, quint8* out_key, int length );

} // namespace Pbkdf2Sha256

#endif // MM_PBKDF2SHA256_H
