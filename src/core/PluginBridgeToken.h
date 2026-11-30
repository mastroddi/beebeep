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


#ifndef MM_PLUGINBRIDGETOKEN_H
#define MM_PLUGINBRIDGETOKEN_H

#include <QByteArray>

#include <functional>

/**
 * @class PluginBridgeToken
 * @brief The one-time token that lets one launched app connect to the plugin bridge: minted, digested, compared.
 *
 * 32 bytes from the system CSPRNG, printed as 64 lowercase hex characters
 * (the form the app receives in `BEEBEEP_PLUGIN_TOKEN` and sends back in
 * `auth`). **The bridge keeps only digest()**: the comparison is then over
 * two 32-byte digests, so its time never depends on what a client sent,
 * and nothing in BeeBEEP's memory, logs or `network_stats` is ever a
 * usable token -- the value lives just long enough to build the launch's
 * environment and is wiped by wipe(). Static functions, no state.
 */
class PluginBridgeToken
{
public:
  /** @brief Fills `size` bytes at out with random bytes; the system CSPRNG in production, a script in the tests. */
  using ByteSource = std::function<void( quint8* out, int size )>;

  /** @brief How many random bytes a token carries. */
  static constexpr int c_tokenBytes = 32;

  PluginBridgeToken() = delete;

  /** @brief The system CSPRNG (QRandomGenerator::system(), the source of every other key BeeBEEP mints). */
  [[nodiscard]] static ByteSource systemSource();

  /** @brief A new token: c_tokenBytes random bytes as lowercase hex (64 characters); the caller wipes it once handed on. */
  [[nodiscard]] static QByteArray mint( const ByteSource& source );

  /** @brief SHA-256 of the token as text: what the bridge keeps instead of the token. */
  [[nodiscard]] static QByteArray digest( const QByteArray& token_text );

  /** @brief Whether presented is the token whose digest is expected, compared in constant time over the two digests. */
  [[nodiscard]] static bool matches( const QByteArray& presented, const QByteArray& expected_digest );

  /** @brief Overwrites token's bytes (OPENSSL_cleanse) and empties it. */
  static void wipe( QByteArray& token );
};

#endif // MM_PLUGINBRIDGETOKEN_H
