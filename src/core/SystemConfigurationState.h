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

#ifndef MM_SYSTEMCONFIGURATIONSTATE_H
#define MM_SYSTEMCONFIGURATIONSTATE_H

#include <QList>
#include <QVariantMap>

/**
 * @namespace SystemConfigurationState
 * @brief macOS only: the network services' IPv4 states as the system's configuration daemon publishes them, read through SCDynamicStore.
 *
 * The probe hands what this returns to RouterHardwareAddress, so the
 * matching is tested on plain maps and this stays a thin reader.
 */
namespace SystemConfigurationState
{

/**
 * @brief Returns every `State:/Network/Service/<id>/IPv4` value, its string entries as a map; empty when the store cannot be read.
 *
 * Only string values are kept (the interface's name, the router, the
 * resolved router's address and MAC, the network's signature): an array or
 * a number is left out.
 */
[[nodiscard]] QList<QVariantMap> serviceIPv4States();

} // namespace SystemConfigurationState

#endif // MM_SYSTEMCONFIGURATIONSTATE_H
