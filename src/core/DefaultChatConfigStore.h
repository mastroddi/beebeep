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

#ifndef MM_DEFAULTCHATCONFIGSTORE_H
#define MM_DEFAULTCHATCONFIGSTORE_H

#include "DefaultChatConfig.h"

#include <QString>
#include <QStringList>

class QJsonObject;
class QSettings;

/**
 * @namespace DefaultChatConfigStore
 * @brief The one place a DefaultChatConfig parameter is named, read, validated and reported.
 *
 * Exactly DialConfigStore's contract, for the room of whoever is online now:
 * `beebeep.rc`'s `[Scaling]` section, a repeatable `--param=<name>=<value>`,
 * the console's `set_parameter`, and `network_stats`' own `parameters`
 * object, all through one name-to-field table.
 *
 * **Nothing here refuses a coherent-looking value it merely dislikes**: an
 * out-of-range number is clamped and warned about, and a resume threshold
 * at or above the cap is warned about and kept -- these are measurement
 * knobs.
 */
namespace DefaultChatConfigStore
{

/** @brief Every parameter name applyNamedParameter() understands, in DefaultChatConfig's own order. */
[[nodiscard]] QStringList parameterNames();

/**
 * @brief Reads every parameter from settings' `[Scaling]` section, falling back to DefaultChatConfig's own defaults.
 * @param settings The application settings; a key that is absent, empty or unparsable leaves that field at its default.
 * @return The values in force, already clamped.
 */
[[nodiscard]] DefaultChatConfig load( const QSettings& settings );

/**
 * @brief Applies one named parameter.
 * @param default_chat_config Changed in place when the name is one of its own.
 * @param name One of parameterNames(), case-sensitive.
 * @param value The new value, as text.
 * @param error Optional; set to a human-readable reason when this returns false.
 * @return False for an unknown name or a value that is not a whole number.
 */
bool applyNamedParameter( DefaultChatConfig& default_chat_config, const QString& name, const QString& value, QString* error = nullptr );

/**
 * @brief Clamps every value into the range that still makes sense and warns about values that work against each other.
 *
 * Ranges: every value is at least 1 -- a cap of 0 would silence the room
 * for good, a zero window or deadline would forget at once, a burst of 0
 * would refuse every message -- except
 * `defaultChatResumeOnlineUsers`, whose 0 is a meaning (enabled again
 * only once nobody is left). Warned about but kept: a resume threshold at
 * or above the cap (no hysteresis: the state follows the peak both ways).
 */
void clampAndWarn( DefaultChatConfig& default_chat_config );

/** @brief Every parameter and its current value, for the console's `network_stats` reply. */
[[nodiscard]] QJsonObject toJsonObject( const DefaultChatConfig& default_chat_config );

} // namespace DefaultChatConfigStore

#endif // MM_DEFAULTCHATCONFIGSTORE_H
