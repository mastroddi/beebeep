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
#ifndef MM_LANFROMBLUETOOTHOUTCOME_H
#define MM_LANFROMBLUETOOTHOUTCOME_H

#include <QMetaType>

/**
 * @brief What became of one LAN endpoint a Bluetooth peer sent: Core::lanFromBluetoothReported(), the console's `lanFromBluetooth` event.
 *
 * **Deliberately no explicit numeric values**: process-local, never
 * persisted, never sent.
 */
enum class LanFromBluetoothOutcome : quint8
{
  Dialed,              /**< On a network of ours: dialed. */
  Linked,              /**< A network link to the peer came up after the dial. */
  Unreachable,         /**< The dial ended without a handshake: isolation, remembered. */
  SkippedLinked,       /**< Not dialed: the peer has a network link already. */
  SkippedOtherNetwork, /**< Not dialed: in no network of ours. */
  SkippedPending,      /**< Not dialed: dialed lately, no end reported yet. */
  SkippedUnreachable   /**< Not dialed: it failed lately, until the retry time. */
};

Q_DECLARE_METATYPE( LanFromBluetoothOutcome )

#endif // MM_LANFROMBLUETOOTHOUTCOME_H
