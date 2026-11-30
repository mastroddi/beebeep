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

#include "DiagnosticsConfigStore.h"
#include "Log.h"

#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{

/** The settings group the health checks' parameters live in. */
constexpr auto c_settingsGroup = "Diagnostics";

/**
 * @struct ParameterBinding
 * @brief One parameter's name, the field it writes, and the range in which it still means something.
 */
struct ParameterBinding
{
  const char* name;
  int DiagnosticsConfig::* field;
  int smallestUsable;
  int largestUsable;
};

/** DiagnosticsConfig's own declaration order, which is also the order network_stats prints them in. */
constexpr ParameterBinding c_bindings[] = {
  // Below a tenth of a second the probes cost more than they tell; above a minute between two, a stall can hide inside one.
  { "guiStallProbeMsecs", &DiagnosticsConfig::guiStallProbeMsecs, 100, 60000 },
  // Ten minutes at most: a threshold beyond it would hide the very stall that stops the network.
  { "guiStallWarnMsecs",  &DiagnosticsConfig::guiStallWarnMsecs,  100, 600000 },
  // At least a millisecond: a busy Core still yields its turn. At most a second: an interface slower than that looks stuck.
  { "uiPublishMaxDelayMsecs", &DiagnosticsConfig::uiPublishMaxDelayMsecs, 1, 1000 },
  // Zero holds nothing. Two seconds at most: what Windows gives a program on its way to sleep.
  { "suspendByeBudgetMsecs", &DiagnosticsConfig::suspendByeBudgetMsecs, 0, 2000 },
  // A tenth of a second at least, to close a database. Five at most: Windows lists a program blocking its shutdown after about that.
  { "sessionEndBudgetMsecs", &DiagnosticsConfig::sessionEndBudgetMsecs, 100, 5000 },
  // A twentieth of a second at least, for Core's own turn. Five at most: about what a phone gives a program going to the background.
  { "corePauseBudgetMsecs", &DiagnosticsConfig::corePauseBudgetMsecs, 50, 5000 },
  // A second at least, for a database to open. Two minutes at most: a window that long without an answer looks broken.
  { "coreStartupBudgetMsecs", &DiagnosticsConfig::coreStartupBudgetMsecs, 1000, 120000 },
  // A second at least, for the Bye and the database's last write. A minute at most: a quit that long looks hung.
  { "coreShutdownBudgetMsecs", &DiagnosticsConfig::coreShutdownBudgetMsecs, 1000, 60000 },
  // A twentieth of a second at least, above a busy turn's own delay. Ten minutes at most: the test harness's, far above any test's wait.
  { "uiSilenceMsecs", &DiagnosticsConfig::uiSilenceMsecs, 50, 600000 }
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
void setValueOf( DiagnosticsConfig& diagnostics_config, const ParameterBinding& binding, qint64 new_value )
{
  diagnostics_config.*binding.field = static_cast<int>( std::clamp<qint64>( new_value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() ) );
}

/** @brief Clamps one field into its own usable range, warning by name when it actually had to. */
void clampInto( DiagnosticsConfig& diagnostics_config, const ParameterBinding& binding )
{
  const int clamped = std::clamp( diagnostics_config.*binding.field, binding.smallestUsable, binding.largestUsable );
  if( clamped == diagnostics_config.*binding.field )
    return;

  qCWarning( lcCore ) << "DiagnosticsConfigStore: parameter" << binding.name << "was" << diagnostics_config.*binding.field << "-- clamped to" << clamped;
  diagnostics_config.*binding.field = clamped;
}

} // anonymous namespace

namespace DiagnosticsConfigStore
{

QStringList parameterNames()
{
  QStringList names;
  names.reserve( static_cast<qsizetype>( std::size( c_bindings ) ) );
  for( const ParameterBinding& binding : c_bindings )
    names.append( QString::fromLatin1( binding.name ) );
  return names;
}

DiagnosticsConfig load( const QSettings& settings )
{
  DiagnosticsConfig diagnostics_config;
  for( const ParameterBinding& binding : c_bindings )
  {
    const QVariant stored = settings.value( QLatin1String( c_settingsGroup ) + QLatin1Char( '/' ) + QLatin1String( binding.name ) );
    if( !stored.isValid() )
      continue;

    bool parsed_ok = false;
    const qint64 parsed = stored.toString().trimmed().toLongLong( &parsed_ok );
    if( !parsed_ok )
    {
      qCWarning( lcCore ) << "DiagnosticsConfigStore:" << c_settingsGroup << "/" << binding.name << "is not a whole number ("
                          << qPrintable( stored.toString() ) << ") -- keeping the default" << diagnostics_config.*binding.field;
      continue;
    }

    setValueOf( diagnostics_config, binding, parsed );
  }

  clampAndWarn( diagnostics_config );
  return diagnostics_config;
}

bool applyNamedParameter( DiagnosticsConfig& diagnostics_config, const QString& name, const QString& value, QString* error )
{
  const ParameterBinding* binding = findBinding( name );
  if( binding == nullptr )
  {
    if( error != nullptr )
      *error = QStringLiteral( "unknown parameter \"%1\"" ).arg( name );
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

  setValueOf( diagnostics_config, *binding, parsed );
  clampAndWarn( diagnostics_config );
  return true;
}

void clampAndWarn( DiagnosticsConfig& diagnostics_config )
{
  for( const ParameterBinding& binding : c_bindings )
    clampInto( diagnostics_config, binding );
}

QJsonObject toJsonObject( const DiagnosticsConfig& diagnostics_config )
{
  QJsonObject object;
  for( const ParameterBinding& binding : c_bindings )
    object[ QLatin1String( binding.name ) ] = diagnostics_config.*binding.field;
  return object;
}

} // namespace DiagnosticsConfigStore
