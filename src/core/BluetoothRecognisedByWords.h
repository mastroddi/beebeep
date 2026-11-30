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

#ifndef MM_BLUETOOTHRECOGNISEDBYWORDS_H
#define MM_BLUETOOTHRECOGNISEDBYWORDS_H

#include "BluetoothRecognisedBy.h"

#include <QString>

/**
 * @namespace BluetoothRecognisedByWords
 * @brief The words for BluetoothRecognisedBy, both ways: the rc key `[Privacy] RecogniseMeOverBluetooth` and the interface read them from here.
 *
 * **Words, never numbers, outside the process**: `"Nobody"`, `"Contacts"`,
 * `"ContactsAndGroupMembers"` -- the enum has no explicit values.
 */
namespace BluetoothRecognisedByWords
{

/** @brief "Nobody", "Contacts", "ContactsAndGroupMembers". */
[[nodiscard]] QString recognisedByWord( BluetoothRecognisedBy recognised_by );

/** @brief The choice a word names, exactly; false, with recognised_by untouched, when it names none. */
[[nodiscard]] bool recognisedByFromWord( const QString& word, BluetoothRecognisedBy* recognised_by );

} // namespace BluetoothRecognisedByWords

#endif // MM_BLUETOOTHRECOGNISEDBYWORDS_H
