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


#ifndef MM_PLUGINCAPABILITY_H
#define MM_PLUGINCAPABILITY_H

#include <QMetaType>
#include <QString>

/**
 * @brief One plugin a peer has, as its UserPreferencesPayload announces it: the plugin's stable id and its version.
 *
 * The list of these travels appended to UserPreferencesPayload (format
 * 7), sent on every connect and on every change, so the participant
 * picker knows who can be invited before any button is shown -- the
 * only thing that can work once plugins are downloaded apart from
 * BeeBEEP, when a peer's appVersion says nothing about which plugins it
 * has. A plain data holder: bare fields.
 */
struct PluginCapability
{
  QString pluginId;          /**< The plugin's stable id, as its manifest declares it (e.g. "chess"). */
  quint32 pluginVersion{ 0 }; /**< The plugin's own version number, the plugin's to interpret. */

  [[nodiscard]] bool operator==( const PluginCapability& other ) const = default;
};

Q_DECLARE_METATYPE( PluginCapability )

#endif // MM_PLUGINCAPABILITY_H
