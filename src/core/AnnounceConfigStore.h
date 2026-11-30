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

#ifndef MM_ANNOUNCECONFIGSTORE_H
#define MM_ANNOUNCECONFIGSTORE_H

#include "AnnounceConfig.h"

#include <QString>
#include <QStringList>

class QJsonObject;
class QSettings;

/**
 * @namespace AnnounceConfigStore
 * @brief The one place an AnnounceConfig parameter is named, read, validated and reported.
 *
 * DialConfigStore's contract, for the lease's numbers: `beebeep.rc`'s
 * `[Scaling]` section, a repeatable `--param=<name>=<value>`, the console's
 * `set_parameter`, and `network_stats`' own `parameters` object, all
 * through one name-to-field table.
 *
 * **Nothing here refuses a coherent-looking value it merely dislikes**: an
 * out-of-range number is clamped and warned about, and two values that
 * work against each other are warned about and kept -- these are
 * measurement knobs.
 */
namespace AnnounceConfigStore
{

/** @brief Every parameter name applyNamedParameter() understands, in AnnounceConfig's own order. */
[[nodiscard]] QStringList parameterNames();

/**
 * @brief Reads every parameter from settings' `[Scaling]` section, falling back to AnnounceConfig's own defaults.
 * @param settings The application settings; a key that is absent, empty or unparsable leaves that field at its default.
 * @return The values in force, already clamped.
 */
[[nodiscard]] AnnounceConfig load( const QSettings& settings );

/**
 * @brief Applies one named parameter.
 * @param announce_config Changed in place when the name is one of its own.
 * @param name One of parameterNames(), case-sensitive.
 * @param value The new value, as text.
 * @param error Optional; set to a human-readable reason when this returns false.
 * @return False for an unknown name or a value that is not a whole number.
 */
bool applyNamedParameter( AnnounceConfig& announce_config, const QString& name, const QString& value, QString* error = nullptr );

/**
 * @brief Clamps every value into the range that still makes sense and warns about values that work against each other.
 *
 * Ranges: at least 1, except the three whose 0 is a meaning --
 * `announceImmediateCooldownMsecs` (no cooldown), `announceByeRepeatMsecs`
 * (one Bye) and the start offsets (a burst sent at once) -- and
 * `announceRenewalJitterMinPercent`, which is also at most 100;
 * `announceUnicastBurst` and `announceUnicastPerSecond` at most 50 (a
 * link's neighbour table, see the ceiling's own comment). Warned
 * about but kept: a validity factor below 3 (the sender no longer renews
 * twice inside the T it declares), a validity minimum above its maximum,
 * and a third start offset before the second.
 */
void clampAndWarn( AnnounceConfig& announce_config );

/** @brief Every parameter and its current value, for the console's `network_stats` reply. */
[[nodiscard]] QJsonObject toJsonObject( const AnnounceConfig& announce_config );

} // namespace AnnounceConfigStore

#endif // MM_ANNOUNCECONFIGSTORE_H
