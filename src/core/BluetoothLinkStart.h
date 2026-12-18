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

#ifndef MM_BLUETOOTHLINKSTART_H
#define MM_BLUETOOTHLINKSTART_H

/**
 * @enum BluetoothLinkStart
 * @brief Who started the Message connection whose peer asks to be recognised -- what BluetoothManager::recognitionRequested() tells Core, which applies a rule to each.
 *
 * **Deliberately not a bool**: the three are put to three different rules,
 * and a link of ours taken for a stranger's, or the reverse, is a name given
 * or a message kept back. Local to this installation, never on the wire.
 */
enum class BluetoothLinkStart
{
  Peer,     /**< The peer dialed whom it knows (IK): the person's choice of who may recognise this device decides. */
  Stranger, /**< The peer's own XX, a search's: as Peer, unless the choice is Everyone. */
  Us        /**< This side dialed a person it knows, or started on the link they claim: it has said who it is, so only their pinned key and a block decide. */
};

#endif // MM_BLUETOOTHLINKSTART_H
