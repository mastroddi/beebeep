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

#ifndef MM_DISCOVERYDATAGRAMREFUSAL_H
#define MM_DISCOVERYDATAGRAMREFUSAL_H

/**
 * @brief Why NetworkDiscoveryProtocol::unpackDatagram() did not open a datagram -- what tells another network password apart from noise.
 *
 * **Only two reasons speak of a BeeBEEP under another password**, both with
 * a version-2 datagram's whole outer shape: a seal that does not open under
 * our key, and the form our key does not take (Open while we have a
 * password, Sealed while we have none). A port scanner's bytes, a 5.x
 * datagram, another header version, an unknown form or kind and a short
 * datagram are NotOurs. A local answer, never on the wire.
 */
enum class DiscoveryDatagramRefusal
{
  None,          /**< Opened. */
  NotOurs,       /**< Not a version-2 datagram we could ever open: another magic or version, an unknown form or kind, too short. */
  SealNotOpened, /**< Sealed, our key valid, the tag does not hold: sealed under another password. */
  OtherForm      /**< The form our key does not take, with that form's full shape: one side has a password, the other none. */
};

#endif // MM_DISCOVERYDATAGRAMREFUSAL_H
