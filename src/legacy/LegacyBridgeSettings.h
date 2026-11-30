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

#ifndef MM_LEGACYBRIDGESETTINGS_H
#define MM_LEGACYBRIDGESETTINGS_H

class QSettings;

/**
 * @namespace LegacyBridgeSettings
 * @brief The `[Network] LegacyBridgeEnabled` setting: whether this installation talks to old BeeBEEP 5.x peers at all.
 *
 * **Default on, on every platform, until the bridge's sunset**. Read once
 * when the network thread starts: turning it off stops emitting and parsing
 * the old discovery datagram and hands every inbound connection to the native
 * path, so an old peer's HELLO is refused there as a malformed frame.
 */
namespace LegacyBridgeSettings
{

[[nodiscard]] bool isEnabled( QSettings& settings );
void setEnabled( QSettings& settings, bool enabled );

} // namespace LegacyBridgeSettings

#endif // MM_LEGACYBRIDGESETTINGS_H
