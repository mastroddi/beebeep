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

#ifndef MM_UPDATEFILESIGNATURES_H
#define MM_UPDATEFILESIGNATURES_H

#include "UpdateFileSigner.h"

#include <QByteArray>

/**
 * @namespace UpdateFileSignatures
 * @brief Reads `latest.json.sig`: N signatures of 64 bytes, one after the other, over the file's bytes as fetched.
 *
 * **Any signature under any key**: a release is signed with one command
 * (the online key); a second signature is the next 64 bytes. No key id:
 * each signature is tried under both keys, at most c_maxSignatures of
 * them, so the cost of a hostile `.sig` is bounded.
 */
namespace UpdateFileSignatures
{

/** @brief The most signatures one `.sig` may carry. */
inline constexpr int c_maxSignatures = 8;

/**
 * @brief Which keys signed \p bytes.
 * @param bytes The file exactly as fetched.
 * @param signatures The `.sig` as fetched: a whole number of 64-byte signatures, 1 to c_maxSignatures; anything else verifies nothing.
 * @param online_key The online key's 32 raw bytes.
 * @param offline_key The offline key's 32 raw bytes.
 */
[[nodiscard]] UpdateFileSigner verify( const QByteArray& bytes, const QByteArray& signatures, const QByteArray& online_key, const QByteArray& offline_key );

} // namespace UpdateFileSignatures

#endif // MM_UPDATEFILESIGNATURES_H
