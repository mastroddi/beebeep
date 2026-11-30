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

#ifndef MM_MASTERSECRETFILE_H
#define MM_MASTERSECRETFILE_H

#include <QByteArray>
#include <QString>

/**
 * @namespace MasterSecretFile
 * @brief Reads the master secret that unlocks EncryptedFileSecretStore, as `--secret-file` names it.
 *
 * **Raw bytes, not text**: whatever the file holds is the secret, so a
 * TPM-sealed `systemd-creds` blob or 32 bytes from `/dev/urandom` work
 * unchanged. Exactly one trailing newline is stripped, because editors add
 * one and `systemd-creds` does not.
 *
 * **A missing file is an error, never auto-generated**: with
 * auto-generation a mistyped path in a systemd unit would silently create a
 * new identity and a new database instead of failing.
 */
namespace MasterSecretFile
{

/** @brief Fewer bytes than this is accepted but warned about: a short secret is a passphrase someone typed, not a key. */
constexpr qint64 c_shortSecretBytes = 16;

/**
 * @brief Reads path's bytes as the master secret.
 * @param path The file named by --secret-file.
 * @param error Cleared on success; set to a human-readable reason otherwise. Must not be null.
 * @return The secret bytes, or an empty QByteArray on error (unreadable, or empty after stripping the trailing newline).
 */
[[nodiscard]] QByteArray read( const QString& path, QString* error );

} // namespace MasterSecretFile

#endif // MM_MASTERSECRETFILE_H
