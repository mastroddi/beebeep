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


#ifndef MM_CONNECTIONTESTCONFIGSTORE_H
#define MM_CONNECTIONTESTCONFIGSTORE_H

#include "ConnectionTestConfig.h"

#include <QString>
#include <QStringList>

class QJsonObject;
class QSettings;

/**
 * @namespace ConnectionTestConfigStore
 * @brief The one place a ConnectionTestConfig parameter is named, read, validated and reported -- DefaultChatConfigStore's contract, for `[ConnectionTest]`.
 */
namespace ConnectionTestConfigStore
{

/** @brief Every parameter name applyNamedParameter() understands, in ConnectionTestConfig's own order. */
[[nodiscard]] QStringList parameterNames();

/** @brief Reads every parameter from settings' `[ConnectionTest]` section, falling back to ConnectionTestConfig's own defaults, clamped. */
[[nodiscard]] ConnectionTestConfig load( const QSettings& settings );

/**
 * @brief Applies one named parameter.
 * @param connection_test_config Changed in place when the name is one of its own.
 * @param name One of parameterNames(), case-sensitive.
 * @param value The new value, as text.
 * @param error Optional; set to a human-readable reason when this returns false.
 * @return False for an unknown name or a value that is not a whole number.
 */
bool applyNamedParameter( ConnectionTestConfig& connection_test_config, const QString& name, const QString& value, QString* error = nullptr );

/** @brief Clamps every value to its smallest usable one: a wait of 0 would end every test as it starts, a burst of 0 refuse every dial back. */
void clampAndWarn( ConnectionTestConfig& connection_test_config );

/** @brief The values as a JSON object keyed by parameter name -- network_stats' own `parameters`. */
[[nodiscard]] QJsonObject toJsonObject( const ConnectionTestConfig& connection_test_config );

} // namespace ConnectionTestConfigStore

#endif // MM_CONNECTIONTESTCONFIGSTORE_H
