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

#ifndef MM_DEVICENAME_H
#define MM_DEVICENAME_H

#include <QString>

/**
 * @namespace DeviceName
 * @brief The name of the device BeeBEEP runs on, told beside the person's own: "PC-CONTAB-03", "Galaxy A56".
 *
 * A computer's is its host name, an Android device's the one its owner gave
 * it in the system's settings. **Empty on iOS**: an app is told only
 * "iPhone" or "iPad", which tells nobody apart, so nothing is announced and
 * no row is shown.
 */
namespace DeviceName
{

/** @brief The most visible characters kept, ours or a peer's. */
constexpr int c_maxLength = 64;

/** @brief This device's name, asked of the system; empty when it has none worth telling. */
[[nodiscard]] QString detect();

/**
 * @brief The name in a host name: its first label, without the network's suffix ("Mac-mini.local", "pc-03.office.lan").
 *
 * Empty for "localhost" and for an address: neither names a device.
 */
[[nodiscard]] QString fromHostName( const QString& host_name );

/** @brief A name as received, made safe for one line of text and cut to c_maxLength. */
[[nodiscard]] QString cleaned( const QString& name );

} // namespace DeviceName

#endif // MM_DEVICENAME_H
