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


#ifndef MM_KEEPALIVECONFIGSTORE_H
#define MM_KEEPALIVECONFIGSTORE_H

#include "BuildKind.h"
#include "KeepaliveConfig.h"
#include "OutboxConfig.h"

#include <QString>
#include <QStringList>

class QJsonObject;
class QSettings;

/**
 * @namespace KeepaliveConfigStore
 * @brief The one place a KeepaliveConfig or OutboxConfig parameter is named, read, validated and reported.
 *
 * Exactly GossipConfigStore's contract, for its own two families of
 * numbers: `beebeep.rc`'s `[Scaling]` section, a repeatable
 * `--param=<name>=<value>`, the console's `set_parameter`, and
 * `network_stats`' own `parameters` object, all through one name-to-field
 * table so a parameter can never be spelled one way on the command line
 * and another in the console.
 *
 * **Two structs, one store**: they are set and reported through the same
 * four paths and share every line of the machinery, while staying apart
 * where it matters -- the drain cap is not a keepalive number and must
 * not live in a struct called one.
 *
 * **Nothing here refuses a coherent-looking value it merely dislikes**: an
 * out-of-range number is clamped and warned about, and two values that
 * work against each other are warned about and kept -- these are
 * measurement knobs.
 */
namespace KeepaliveConfigStore
{

/** @brief Every parameter name applyNamedParameter() understands, keepalive first, then the outbox. */
[[nodiscard]] QStringList parameterNames();

/**
 * @brief Reads every parameter from settings' `[Scaling]` section, falling back to the structs' own defaults.
 * @param settings The application settings; a key that is absent, empty or unparsable leaves that field at its default.
 * @param keepalive_config Filled in place.
 * @param outbox_config Filled in place.
 * @param is_debug_build The build's kind; outside a Debug build a Debug-only parameter is ignored with one warning. A parameter only so a Debug runner can prove the Release side.
 */
void load( const QSettings& settings, KeepaliveConfig& keepalive_config, OutboxConfig& outbox_config, bool is_debug_build = BuildKind::c_isDebug );

/**
 * @brief Applies one named parameter to whichever of the two configurations owns it.
 * @param keepalive_config Changed in place when the name is one of its own.
 * @param outbox_config Changed in place when the name is one of its own.
 * @param name One of parameterNames(), case-sensitive.
 * @param value The new value, as text.
 * @param error Optional; set to a human-readable reason when this returns false.
 * @param is_debug_build The build's kind, as load()'s.
 * @return False for an unknown name, a value that is not a whole number, or a Debug-only parameter outside a Debug build (kept, refused).
 */
bool applyNamedParameter( KeepaliveConfig& keepalive_config, OutboxConfig& outbox_config,
                           const QString& name, const QString& value, QString* error = nullptr, bool is_debug_build = BuildKind::c_isDebug );

/**
 * @brief Clamps both configurations into the range that still makes sense and warns about values that work against each other.
 *
 * Ranges: every value is at least its own smallest usable one -- 1 for a
 * cap or an interval that would otherwise switch its mechanism off
 * silently, 0 for `keepaliveProbeSilenceMsecs`, whose zero is a meaning
 * ("no probe on send", which is how its worth gets measured). Warned
 * about but kept: a probe that cannot report before the link dies
 * anyway (twice the probe silence at or beyond the dead silence).
 */
void clampAndWarn( KeepaliveConfig& keepalive_config, OutboxConfig& outbox_config );

/**
 * @brief Sets the effort level and re-fills the two budgets it presets (EffortLevels::keepaliveBudgetFor(), connectionBudgetFor()).
 *
 * What `--param=effortLevel=` and `set_parameter effortLevel` do, and what
 * load() does with `[Network] EffortLevel` before reading `[Scaling]`: an
 * explicit budget set *after* the level wins, one set before it does not.
 */
void setEffortLevel( KeepaliveConfig& keepalive_config, EffortLevel level );

/** @brief Every parameter and its current value, for the console's `network_stats` reply -- `effortLevel` as its name, the only one that is not a number. */
[[nodiscard]] QJsonObject toJsonObject( const KeepaliveConfig& keepalive_config, const OutboxConfig& outbox_config );

} // namespace KeepaliveConfigStore

#endif // MM_KEEPALIVECONFIGSTORE_H
