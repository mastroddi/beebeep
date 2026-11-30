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

#ifndef MM_DATABASECONFIGSTORE_H
#define MM_DATABASECONFIGSTORE_H

#include "DatabaseConfig.h"

#include <QString>
#include <QStringList>

class QJsonObject;
class QSettings;

/**
 * @namespace DatabaseConfigStore
 * @brief Reads DatabaseConfig from the `[Scaling]` section and applies one named parameter (`--param=`, `set_parameter`).
 *
 * The same shape as the other `[Scaling]` stores: an absent or unreadable
 * key keeps the default, a value outside what still means something is
 * brought back into it with a warning, never refused. A measurement's
 * switch (databaseSynchronousNormal) is a Debug build's only: a Release
 * build ignores it in `[Scaling]` and refuses it by name.
 */
namespace DatabaseConfigStore
{

/** @brief Every parameter name this store answers to, in DatabaseConfig's order. */
[[nodiscard]] QStringList parameterNames();

/** @brief DatabaseConfig as `[Scaling]` sets it over the defaults. */
[[nodiscard]] DatabaseConfig load( const QSettings& settings );

/**
 * @brief Applies one named parameter to database_config.
 * @return False, with error set, for a name not of this store, a value that is no whole number, or a Debug build's only switch in a Release build.
 */
bool applyNamedParameter( DatabaseConfig& database_config, const QString& name, const QString& value, QString* error = nullptr );

/** @brief Brings every field into the range that still means something, warning by name. */
void clampAndWarn( DatabaseConfig& database_config );

/** @brief Every parameter and its current value, for the console's `network_stats` reply. */
[[nodiscard]] QJsonObject toJsonObject( const DatabaseConfig& database_config );

} // namespace DatabaseConfigStore

#endif // MM_DATABASECONFIGSTORE_H
