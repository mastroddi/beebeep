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

#ifndef MM_DIALCONFIGSTORE_H
#define MM_DIALCONFIGSTORE_H

#include "DialConfig.h"

#include <QString>
#include <QStringList>

class QJsonObject;
class QSettings;

/**
 * @namespace DialConfigStore
 * @brief The one place a DialConfig parameter is named, read, validated and reported.
 *
 * Exactly KeepaliveConfigStore's contract, for the dial discipline's
 * numbers: `beebeep.rc`'s `[Scaling]` section, a repeatable
 * `--param=<name>=<value>`, the console's `set_parameter`, and
 * `network_stats`' own `parameters` object, all through one
 * name-to-field table so a parameter can never be spelled one way on the
 * command line and another in the console.
 *
 * **Nothing here refuses a coherent-looking value it merely dislikes**: an
 * out-of-range number is clamped and warned about, and two values that
 * work against each other are warned about and kept -- these are
 * measurement knobs.
 */
namespace DialConfigStore
{

/** @brief Every parameter name applyNamedParameter() understands, in DialConfig's own order. */
[[nodiscard]] QStringList parameterNames();

/**
 * @brief Reads every parameter from settings' `[Scaling]` section, falling back to DialConfig's own defaults.
 * @param settings The application settings; a key that is absent, empty or unparsable leaves that field at its default.
 * @return The values in force, already clamped.
 */
[[nodiscard]] DialConfig load( const QSettings& settings );

/**
 * @brief Applies one named parameter.
 * @param dial_config Changed in place when the name is one of its own.
 * @param name One of parameterNames(), case-sensitive.
 * @param value The new value, as text.
 * @param error Optional; set to a human-readable reason when this returns false.
 * @return False for an unknown name or a value that is not a whole number.
 */
bool applyNamedParameter( DialConfig& dial_config, const QString& name, const QString& value, QString* error = nullptr );

/**
 * @brief Clamps every value into the range that still makes sense and warns about values that work against each other.
 *
 * Ranges: every value is at least 1 -- a zero would switch a mechanism off
 * silently (an empty bucket dials nothing ever, a zero age forgets at
 * once) -- except `discoveryJitterAbovePeers`, whose 0 is a meaning
 * (jitter from the first peer on). Warned about but kept: a busy window
 * whose minimum exceeds its maximum, a cap below the first backoff, and a
 * `dialMaxInFlight` below `dialBurst` (it would throttle the burst that
 * keeps a LAN of 100 fast).
 */
void clampAndWarn( DialConfig& dial_config );

/** @brief Every parameter and its current value, for the console's `network_stats` reply. */
[[nodiscard]] QJsonObject toJsonObject( const DialConfig& dial_config );

} // namespace DialConfigStore

#endif // MM_DIALCONFIGSTORE_H
