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


#ifndef MM_WAKECONFIGSTORE_H
#define MM_WAKECONFIGSTORE_H

#include "WakeConfig.h"

#include <QString>
#include <QStringList>

class QJsonObject;
class QSettings;

/**
 * @namespace WakeConfigStore
 * @brief The one place a WakeConfig parameter is named, read, validated and reported.
 *
 * The `[Scaling]` stores' contract: the `[Scaling]` section, a repeatable
 * `--param=<name>=<value>`, the console's `set_parameter`, and
 * `network_stats`' `parameters` object, all through one name-to-field
 * table.
 *
 * **Every number bounded above as well as below**: a wake every few
 * seconds would keep a phone's CPU awake for good, a hold of minutes
 * would do the same; an out-of-range value is clamped and warned about,
 * never refused.
 */
namespace WakeConfigStore
{

/** @brief Every parameter name applyNamedParameter() understands, in WakeConfig's own order. */
[[nodiscard]] QStringList parameterNames();

/**
 * @brief Reads every parameter from settings' `[Scaling]` section, falling back to WakeConfig's own defaults.
 * @param settings The application settings; a key that is absent, empty or unparsable leaves that field at its default.
 * @return The values in force, already clamped.
 */
[[nodiscard]] WakeConfig load( const QSettings& settings );

/**
 * @brief Applies one named parameter.
 * @param wake_config Changed in place when the name is one of its own.
 * @param name One of parameterNames(), case-sensitive.
 * @param value The new value, as text.
 * @param error Optional; set to a human-readable reason when this returns false.
 * @return False for an unknown name or a value that is not a whole number.
 */
bool applyNamedParameter( WakeConfig& wake_config, const QString& name, const QString& value, QString* error = nullptr );

/** @brief Clamps every value into its usable range, warning by name when it had to; an interval other than 0 below a minute is raised to it. */
void clampAndWarn( WakeConfig& wake_config );

/** @brief Every parameter and its current value, for the console's `network_stats` reply. */
[[nodiscard]] QJsonObject toJsonObject( const WakeConfig& wake_config );

} // namespace WakeConfigStore

#endif // MM_WAKECONFIGSTORE_H
