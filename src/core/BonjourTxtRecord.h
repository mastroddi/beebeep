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

#ifndef MM_BONJOURTXTRECORD_H
#define MM_BONJOURTXTRECORD_H

#include <QByteArray>
#include <QtGlobal>

/**
 * @namespace BonjourTxtRecord
 * @brief The TXT record a new-generation peer publishes with its `_beebeep._tcp` Bonjour service.
 *
 * Old BeeBEEP 5.x registers the same service type with an empty TXT record,
 * so the one key carried here, `bv` (the NetworkDiscoveryProtocol version),
 * is what tells a new-generation peer from an old one before any dial.
 * **Deliberately nothing else**, no peer identifier in particular: any
 * passive listener on the LAN reads it, and the UDP announce is kept
 * minimal for the same reason.
 *
 * DNS-SD TXT format (RFC 6763 section 6): a sequence of strings, each
 * preceded by its one-byte length, each `key=value`, keys case-insensitive.
 */
namespace BonjourTxtRecord
{

/** @brief The TXT record announcing discovery_version. */
[[nodiscard]] QByteArray pack( quint8 discovery_version );

/**
 * @brief Reads the discovery protocol version out of a TXT record.
 * @param txt_record The raw record, as a resolve returns it.
 * @param discovery_version Set on success; left untouched otherwise.
 * @return True if a well-formed `bv` entry with a number from 1 to 255 is present; false for an empty record (an old peer), a malformed one, or one without it.
 */
[[nodiscard]] bool unpackDiscoveryVersion( const QByteArray& txt_record, quint8& discovery_version );

} // namespace BonjourTxtRecord

#endif // MM_BONJOURTXTRECORD_H
