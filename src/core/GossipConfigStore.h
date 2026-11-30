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

#ifndef MM_GOSSIPCONFIGSTORE_H
#define MM_GOSSIPCONFIGSTORE_H

#include "GossipConfig.h"

#include <QString>
#include <QStringList>

class QJsonObject;
class QSettings;

/**
 * @namespace GossipConfigStore
 * @brief The one place a GossipConfig parameter is named, read, validated and reported.
 *
 * Three callers set these numbers and one reads them back, and all four go
 * through the single name-to-field table here so a parameter can never be
 * spelled one way on the command line and another in the console:
 *
 * - beebeep6.ini's `[Scaling]` section -- load(), at startup, for a
 *   deployment and for the test harness; the administrator's beebeep.rc's
 *   -- applyNamedParameter(), after --param, the names it sets locked
 *   (RcParameterLayer);
 * - a repeatable `--param=<name>=<value>` -- applyNamedParameter(), so a
 *   whole mesh can be launched under different numbers;
 * - the console's `set_parameter` -- applyNamedParameter() again, for
 *   changing one at run time without restarting two hundred instances;
 * - `network_stats` -- toJsonObject(), so a measurement's CSV records the
 *   numbers it was taken under.
 *
 * **A namespace of free functions, like LocalUserStore**: there is no
 * state to own -- the values live in the Core that asked for them.
 *
 * **Nothing here ever refuses a coherent-looking value it merely dislikes**:
 * an out-of-range number is clamped and warned about, and two values that
 * work against each other are warned about and kept. These are measurement
 * knobs; a run that fails to start because a parameter was odd would waste
 * more than a bad number does.
 */
namespace GossipConfigStore
{

/** @brief Every parameter name applyNamedParameter() understands, in the order GossipConfig declares them. */
[[nodiscard]] QStringList parameterNames();

/**
 * @brief Reads every parameter from settings' `[Scaling]` section, falling back to GossipConfig's own defaults.
 * @param settings The application settings; a key that is absent, empty or unparsable leaves that field at its default.
 * @return The resulting configuration, already clamped and warned about.
 */
[[nodiscard]] GossipConfig load( const QSettings& settings );

/**
 * @brief Applies one named parameter to config, clamping and warning exactly as load() does.
 * @param config The configuration to change in place; untouched when this returns false.
 * @param name One of parameterNames(), case-sensitive.
 * @param value The new value, as text; a JSON number's own string form parses too.
 * @param error Optional; set to a human-readable reason when this returns false.
 * @return False for an unknown name or a value that is not a whole number.
 */
bool applyNamedParameter( GossipConfig& config, const QString& name, const QString& value, QString* error = nullptr );

/**
 * @brief Clamps every field into the range that still makes sense and warns about a pair of values that work against each other.
 *
 * Ranges: the tick counts and the per-tick caps are at least 1 (zero would
 * switch a mechanism off silently rather than visibly), the millisecond
 * values at least 0. Warned about but kept: minMsecsBetweenRequests below
 * minMsecsBetweenListAnswers (our requests would be dropped unanswered by
 * the other side's own limit), and quietMsecs above maxMismatchWaitMsecs
 * (the cap would always fire before the quiet rule could).
 * @param config The configuration to correct in place.
 */
void clampAndWarn( GossipConfig& config );

/** @brief Every parameter and its current value, for the console's `network_stats` reply. */
[[nodiscard]] QJsonObject toJsonObject( const GossipConfig& config );

} // namespace GossipConfigStore

#endif // MM_GOSSIPCONFIGSTORE_H
