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


#ifndef MM_HOSTENDPOINT_H
#define MM_HOSTENDPOINT_H

#include <QMetaType>
#include <QString>
#include <QStringView>

/**
 * @struct HostEndpoint
 * @brief A host as a person writes it -- an IPv4/IPv6 address or a host name -- with an optional port.
 *
 * What the "Connect to a known address" field, the console's
 * `connect_to_address` and a beehosts.ini line hold before anything is
 * resolved: `192.168.1.5`, `192.168.1.5:6475`, `fd7a::1`,
 * `[fd7a::1]:6475`, `office-pc`, `office-pc.example.com:6475` or a
 * Tailscale MagicDNS name such as `office-pc.tailnet-name.ts.net`.
 * NetworkAddress is what a host becomes once it is an address;
 * NetworkManager::connectToHost() turns one into the other.
 *
 * **Deliberately validated, not resolved, here**: fromString() checks the
 * spelling (an address, or labels of letters, digits, `-` and `_` joined
 * by dots), so a typo is refused while the person is still looking at the
 * field; whether the name exists is a lookup's to say, later and off this
 * thread. A dotted all-numeric string that is not a valid address
 * (`192.168.1.300`) is refused as a typo rather than looked up as a name:
 * no top-level domain is all digits.
 */
struct HostEndpoint
{
  QString host;    /**< An address in its textual form (no brackets) or a host name, trimmed; empty when invalid. */
  quint16 port{ 0 }; /**< The port written after the host; 0 when none was. */

  /** @brief True when host holds an address or a well-spelled host name. */
  [[nodiscard]] bool isValid() const;

  /** @brief True when host is a literal IPv4/IPv6 address, which needs no lookup. */
  [[nodiscard]] bool isLiteralAddress() const;

  /** @brief The host and, when given, the port: `name:6475`, `[fd7a::1]:6475`, or the host alone. */
  [[nodiscard]] QString toString() const;

  /**
   * @brief Parses `host`, `host:port`, a bare IPv6 address or `[IPv6]:port`.
   *
   * A bare IPv6 address takes no port (its colons would be ambiguous);
   * write it in brackets to give one. A port is 1 to 65535.
   * @param text What was written; surrounding spaces are ignored.
   * @param ok Set to whether text parsed, when non-null.
   * @return The endpoint, or an invalid one when text does not parse.
   */
  [[nodiscard]] static HostEndpoint fromString( QStringView text, bool* ok = nullptr );

  /**
   * @brief True when name is spelled as a host name: at most 253 characters, dot-separated labels of 1 to 63 letters, digits, `-` or `_`, none starting or ending with `-`, the last not all digits.
   *
   * An international name is checked in its ASCII (punycode) form; one
   * trailing dot (a fully qualified `name.`) is accepted.
   */
  [[nodiscard]] static bool isValidHostName( QStringView name );
};

Q_DECLARE_METATYPE( HostEndpoint )

#endif // MM_HOSTENDPOINT_H
