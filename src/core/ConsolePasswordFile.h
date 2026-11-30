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


#ifndef MM_CONSOLEPASSWORDFILE_H
#define MM_CONSOLEPASSWORDFILE_H

#include "ConsoleScope.h"

#include <QByteArray>
#include <QString>

#include <array>

/**
 * @class ConsolePasswordFile
 * @brief The console's role file (`--console-password-file`): one password per role, `read:`, `user:`, `admin:`.
 *
 * The grammar: UTF-8 text (a leading byte-order mark dropped), one line per role, `<role>:<password>`, the
 * role exactly `read`, `user` or `admin`, split at the **first** colon (a
 * password may contain one), the password trimmed of surrounding
 * whitespace, a trailing `\r` dropped; a line that is only whitespace is
 * skipped. A role with no line cannot be reached.
 *
 * **One format only, everything else refused**: a line with no colon --
 * the single-password file of the console before its scopes included --,
 * an unknown role (`debug` with a text of its own: it is given by
 * `--console-debug`, never by a password), a role twice, an empty
 * password, two roles sharing a password (which one did the caller
 * mean?), a file with no role at all. Reading a typo as "the whole file is
 * the admin password" would be the insecure answer; a refusal names the
 * line, **never the password**. A UTF-16 file is refused as such.
 *
 * **Only the passwords' SHA-256 digests are kept**, compared with OpenSSL's
 * CRYPTO_memcmp() (PluginBridgeToken's way): a fixed 32 bytes, so neither
 * where a guess first differs nor its length shows in the time an "auth"
 * takes, and the passwords themselves do not stay in memory.
 */
class ConsolePasswordFile
{
public:
  ConsolePasswordFile() = default;

  /** @brief Reads and parses path; on any refusal an empty object and *error naming path and what is wrong. */
  [[nodiscard]] static ConsolePasswordFile fromFile( const QString& path, QString* error );

  /** @brief Parses a role file's content; on any refusal an empty object and *error naming the line and what is wrong. */
  [[nodiscard]] static ConsolePasswordFile parse( const QByteArray& text, QString* error );

  /** @brief True when no role was read: no password file, or a refused one. */
  [[nodiscard]] bool isEmpty() const noexcept;

  /** @brief True when the file gave a password for scope. */
  [[nodiscard]] bool hasRole( ConsoleScope scope ) const noexcept;

  /**
   * @brief The scope whose password is password; ConsoleScope::None when none matches.
   *
   * **Every role compared, digest against digest, no early return**: how
   * long the answer takes says nothing about which role nearly matched.
   */
  [[nodiscard]] ConsoleScope scopeFor( const QString& password ) const;

private:
  std::array<QByteArray, static_cast<int>( ConsoleScope::NumConsoleScopes )> m_digests; /**< SHA-256 of each role's password, indexed by scope; empty: no such role. */
};

#endif // MM_CONSOLEPASSWORDFILE_H
