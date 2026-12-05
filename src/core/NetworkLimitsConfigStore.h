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

#ifndef MM_NETWORKLIMITSCONFIGSTORE_H
#define MM_NETWORKLIMITSCONFIGSTORE_H

#include "NetworkLimitsConfig.h"

#include <QString>
#include <QStringList>

class QJsonObject;
class QSettings;

/**
 * @namespace NetworkLimitsConfigStore
 * @brief The one place a NetworkLimitsConfig parameter is named, read, validated and reported.
 *
 * Exactly DialConfigStore's contract, for the limits on identified links
 * and new identities: `beebeep.rc`'s `[Scaling]` section, a repeatable
 * `--param=<name>=<value>`, the console's `set_parameter`, and
 * `network_stats`' own `parameters` object, all through one name-to-field
 * table.
 */
namespace NetworkLimitsConfigStore
{

/** @brief Every parameter name applyNamedParameter() understands, in NetworkLimitsConfig's own order. */
[[nodiscard]] QStringList parameterNames();

/**
 * @brief Reads every parameter from settings' `[Scaling]` section, falling back to NetworkLimitsConfig's own defaults.
 * @param settings The application settings; a key that is absent, empty or unparsable leaves that field at its default.
 * @return The values in force, already clamped.
 */
[[nodiscard]] NetworkLimitsConfig load( const QSettings& settings );

/**
 * @brief Applies one named parameter.
 * @param limits_config Changed in place when the name is one of its own.
 * @param name One of parameterNames(), case-sensitive.
 * @param value The new value, as text.
 * @param error Optional; set to a human-readable reason when this returns false.
 * @return False for an unknown name or a value that is not a whole number.
 */
bool applyNamedParameter( NetworkLimitsConfig& limits_config, const QString& name, const QString& value, QString* error = nullptr );

/**
 * @brief Clamps every value into the range that still makes sense.
 *
 * Every value is at least 1, except `maxIdentifiedLinks`, whose 0 is a
 * meaning (automatic, from the open-file limit).
 */
void clampAndWarn( NetworkLimitsConfig& limits_config );

/** @brief Every parameter and its current value, for the console's `network_stats` reply. */
[[nodiscard]] QJsonObject toJsonObject( const NetworkLimitsConfig& limits_config );

} // namespace NetworkLimitsConfigStore

#endif // MM_NETWORKLIMITSCONFIGSTORE_H
