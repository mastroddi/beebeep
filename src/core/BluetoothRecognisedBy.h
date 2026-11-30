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

#ifndef MM_BLUETOOTHRECOGNISEDBY_H
#define MM_BLUETOOTHRECOGNISEDBY_H

/**
 * @brief Who may recognise this device over Bluetooth: a slot in the presence it serves, and its Identity on a link no search opened.
 *
 * **Local-only, persisted as a word** (`[Privacy] RecogniseMeOverBluetooth`):
 * no explicit values. Nobody puts no beacon id and no presence on the air.
 */
enum class BluetoothRecognisedBy
{
  Nobody,
  Contacts,               /**< The default: a user whose effective relationship is Contact. */
  ContactsAndGroupMembers /**< And whoever shares a group of ours with this installation. */
};

#endif // MM_BLUETOOTHRECOGNISEDBY_H
