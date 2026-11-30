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


#ifndef MM_MESSAGECHANGECONFIGSTORE_H
#define MM_MESSAGECHANGECONFIGSTORE_H

#include "MessageChangeConfig.h"

#include <QString>
#include <QStringList>

class QJsonObject;
class QSettings;

/**
 * @namespace MessageChangeConfigStore
 * @brief The one place a MessageChangeConfig parameter is named, read, validated and reported -- DefaultChatConfigStore's contract, for `[Messages]`.
 */
namespace MessageChangeConfigStore
{

/** @brief Every parameter name applyNamedParameter() understands, in MessageChangeConfig's own order. */
[[nodiscard]] QStringList parameterNames();

/** @brief Reads every parameter from settings' `[Messages]` section, falling back to MessageChangeConfig's own defaults, clamped. */
[[nodiscard]] MessageChangeConfig load( const QSettings& settings );

/**
 * @brief Applies one named parameter.
 * @param message_change_config Changed in place when the name is one of its own.
 * @param name One of parameterNames(), case-sensitive.
 * @param value The new value, as text.
 * @param error Optional; set to a human-readable reason when this returns false.
 * @return False for an unknown name or a value that is not a whole number.
 */
bool applyNamedParameter( MessageChangeConfig& message_change_config, const QString& name, const QString& value, QString* error = nullptr );

/** @brief Clamps every value to at least 0: a negative window means nothing (0 already turns the change off). */
void clampAndWarn( MessageChangeConfig& message_change_config );


/** @brief The values as a JSON object keyed by parameter name -- network_stats' own `parameters`. */
[[nodiscard]] QJsonObject toJsonObject( const MessageChangeConfig& message_change_config );

} // namespace MessageChangeConfigStore

#endif // MM_MESSAGECHANGECONFIGSTORE_H
