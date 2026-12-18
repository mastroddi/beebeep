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

#include "DatabaseConfigStore.h"
#include "Log.h"

#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{

/** The settings group every scaling parameter lives in -- the same one the other stores read. */
constexpr auto c_settingsGroup = "Scaling";

/** Whether this is a Debug build: the measurement switches are its only. */
#if defined( QT_NO_DEBUG )
constexpr bool c_debugBuild = false;
#else
constexpr bool c_debugBuild = true;
#endif

/**
 * @struct ParameterBinding
 * @brief One parameter's name, the field it writes, the range that still means something, and whether only a Debug build takes it.
 */
struct ParameterBinding
{
  const char* name;
  int DatabaseConfig::* field;
  int smallestUsable;
  int largestUsable;
  bool debugBuildOnly;
};

/** DatabaseConfig's own declaration order, which is also the order network_stats prints them in. */
constexpr ParameterBinding c_bindings[] = {
  // Zero is a meaning here: a copy waits for ever.
  { "queuedCopyMaxActiveDays", &DatabaseConfig::queuedCopyMaxActiveDays, 0, std::numeric_limits<int>::max(), false },
  // Zero is a meaning here too: kept for ever.
  { "deletedMessageMarkActiveDays", &DatabaseConfig::deletedMessageMarkActiveDays, 0, std::numeric_limits<int>::max(), false },
  { "keepMessagesBatchRows", &DatabaseConfig::keepMessagesBatchRows, 1, 100000, false },
  // Zero is a meaning here: all of it at the next start.
  { "keepMessagesAtQuitMsecs", &DatabaseConfig::keepMessagesAtQuitMsecs, 0, 60000, false },
  { "databaseBatchWrites", &DatabaseConfig::databaseBatchWrites, 0, 1, false },
  { "databaseBatchMaxWrites", &DatabaseConfig::databaseBatchMaxWrites, 1, std::numeric_limits<int>::max(), false },
  { "databaseSynchronousNormal", &DatabaseConfig::databaseSynchronousNormal, 0, 1, true },
  // Zero is a meaning here: every task is logged. A log level, so not a Debug build's only.
  { "databaseSlowTaskLogMsecs", &DatabaseConfig::databaseSlowTaskLogMsecs, 0, 600000, false },
  // Zero is a meaning here too: every delete is written. A log level, so not a Debug build's only.
  { "deleteLogMsecs", &DatabaseConfig::deleteLogMsecs, 0, 600000, false },
  { "lowDiskHoldOwnMax", &DatabaseConfig::lowDiskHoldOwnMax, 1, 100000, false },
  { "lowDiskHoldPerSender", &DatabaseConfig::lowDiskHoldPerSender, 1, 500, false }
};

/** @brief The binding named name, or nullptr. */
const ParameterBinding* findBinding( const QString& name )
{
  for( const ParameterBinding& binding : c_bindings )
  {
    if( name == QLatin1String( binding.name ) )
      return &binding;
  }
  return nullptr;
}

/** @brief Writes new_value into binding's field, narrowing from the parsed qint64. */
void setValueOf( DatabaseConfig& database_config, const ParameterBinding& binding, qint64 new_value )
{
  database_config.*binding.field = static_cast<int>( std::clamp<qint64>( new_value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() ) );
}

/** @brief Clamps one field into its own usable range, warning by name when it actually had to. */
void clampInto( DatabaseConfig& database_config, const ParameterBinding& binding )
{
  if( database_config.*binding.field < binding.smallestUsable )
  {
    qCWarning( lcCore ) << "DatabaseConfigStore: parameter" << binding.name << "was" << database_config.*binding.field
                        << "-- raised to its smallest usable value" << binding.smallestUsable;
    database_config.*binding.field = binding.smallestUsable;
  }
  else if( database_config.*binding.field > binding.largestUsable )
  {
    qCWarning( lcCore ) << "DatabaseConfigStore: parameter" << binding.name << "was" << database_config.*binding.field
                        << "-- lowered to its largest usable value" << binding.largestUsable;
    database_config.*binding.field = binding.largestUsable;
  }
}

} // anonymous namespace

namespace DatabaseConfigStore
{

QStringList parameterNames()
{
  QStringList names;
  names.reserve( static_cast<qsizetype>( std::size( c_bindings ) ) );
  for( const ParameterBinding& binding : c_bindings )
    names.append( QString::fromLatin1( binding.name ) );
  return names;
}

DatabaseConfig load( const QSettings& settings )
{
  DatabaseConfig database_config;
  for( const ParameterBinding& binding : c_bindings )
  {
    const QVariant stored = settings.value( QLatin1String( c_settingsGroup ) + QLatin1Char( '/' ) + QLatin1String( binding.name ) );
    if( !stored.isValid() )
      continue;
    if( binding.debugBuildOnly && !c_debugBuild )
    {
      qCWarning( lcCore ) << "DatabaseConfigStore:" << c_settingsGroup << "/" << binding.name << "is a Debug build's only -- ignored";
      continue;
    }

    bool parsed_ok = false;
    const qint64 parsed = stored.toString().trimmed().toLongLong( &parsed_ok );
    if( !parsed_ok )
    {
      qCWarning( lcCore ) << "DatabaseConfigStore:" << c_settingsGroup << "/" << binding.name << "is not a whole number ("
                          << qPrintable( stored.toString() ) << ") -- keeping the default" << database_config.*binding.field;
      continue;
    }

    setValueOf( database_config, binding, parsed );
  }

  clampAndWarn( database_config );
  return database_config;
}

bool applyNamedParameter( DatabaseConfig& database_config, const QString& name, const QString& value, QString* error )
{
  const ParameterBinding* binding = findBinding( name );
  if( binding == nullptr )
  {
    if( error != nullptr )
      *error = QStringLiteral( "unknown parameter \"%1\"" ).arg( name );
    return false;
  }

  // **Refused, not absent**: the name is known, a released build says why.
  if( binding->debugBuildOnly && !c_debugBuild )
  {
    if( error != nullptr )
      *error = QStringLiteral( "parameter \"%1\" is a Debug build's only: a released BeeBEEP keeps the database's own synchronous setting" ).arg( name );
    return false;
  }

  bool parsed_ok = false;
  const qint64 parsed = value.trimmed().toLongLong( &parsed_ok );
  if( !parsed_ok )
  {
    if( error != nullptr )
      *error = QStringLiteral( "parameter \"%1\" needs a whole number, not \"%2\"" ).arg( name, value );
    return false;
  }

  setValueOf( database_config, *binding, parsed );
  clampAndWarn( database_config );
  return true;
}

void clampAndWarn( DatabaseConfig& database_config )
{
  for( const ParameterBinding& binding : c_bindings )
    clampInto( database_config, binding );
}

QJsonObject toJsonObject( const DatabaseConfig& database_config )
{
  QJsonObject object;
  for( const ParameterBinding& binding : c_bindings )
    object[ QLatin1String( binding.name ) ] = database_config.*binding.field;
  return object;
}

} // namespace DatabaseConfigStore
