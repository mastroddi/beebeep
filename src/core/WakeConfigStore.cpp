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


#include "WakeConfigStore.h"
#include "Log.h"

#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{

/** The settings group every scaling parameter lives in. */
constexpr auto c_settingsGroup = "Scaling";

/** The shortest interval between two wakes other than none: one a minute already wakes a phone more than Doze lets through. */
constexpr int c_shortestIntervalMsecs = 60000;

/**
 * @struct ParameterBinding
 * @brief One parameter's name, the field it writes, and the range in which it still means something.
 */
struct ParameterBinding
{
  const char* name;
  int WakeConfig::* field;
  int smallestUsable;
  int largestUsable;
};

/** WakeConfig's own declaration order, which is also the order network_stats prints them in. */
constexpr ParameterBinding c_bindings[] = {
  // 0 is a meaning: no wake. Below a minute other than 0 is raised to it (clampAndWarn()).
  { "backgroundWakeIntervalMsecs", &WakeConfig::backgroundWakeIntervalMsecs, 0,    86400000 },
  { "backgroundWakeProbeMsecs",    &WakeConfig::backgroundWakeProbeMsecs,    500,  60000 },
  { "backgroundWakeHoldMsecs",     &WakeConfig::backgroundWakeHoldMsecs,     1000, 120000 }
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
void setValueOf( WakeConfig& wake_config, const ParameterBinding& binding, qint64 new_value )
{
  wake_config.*binding.field = static_cast<int>( std::clamp<qint64>( new_value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() ) );
}

/** @brief Clamps one field into its own usable range, warning by name when it actually had to. */
void clampInto( WakeConfig& wake_config, const ParameterBinding& binding )
{
  const int clamped = std::clamp( wake_config.*binding.field, binding.smallestUsable, binding.largestUsable );
  if( clamped == wake_config.*binding.field )
    return;

  qCWarning( lcCore ) << "WakeConfigStore: parameter" << binding.name << "was" << wake_config.*binding.field << "-- clamped to" << clamped;
  wake_config.*binding.field = clamped;
}

} // anonymous namespace

namespace WakeConfigStore
{

QStringList parameterNames()
{
  QStringList names;
  names.reserve( static_cast<qsizetype>( std::size( c_bindings ) ) );
  for( const ParameterBinding& binding : c_bindings )
    names.append( QString::fromLatin1( binding.name ) );
  return names;
}

WakeConfig load( const QSettings& settings )
{
  WakeConfig wake_config;
  for( const ParameterBinding& binding : c_bindings )
  {
    const QVariant stored = settings.value( QLatin1String( c_settingsGroup ) + QLatin1Char( '/' ) + QLatin1String( binding.name ) );
    if( !stored.isValid() )
      continue;

    bool parsed_ok = false;
    const qint64 parsed = stored.toString().trimmed().toLongLong( &parsed_ok );
    if( !parsed_ok )
    {
      qCWarning( lcCore ) << "WakeConfigStore:" << c_settingsGroup << "/" << binding.name << "is not a whole number ("
                          << qPrintable( stored.toString() ) << ") -- keeping the default" << wake_config.*binding.field;
      continue;
    }

    setValueOf( wake_config, binding, parsed );
  }

  clampAndWarn( wake_config );
  return wake_config;
}

bool applyNamedParameter( WakeConfig& wake_config, const QString& name, const QString& value, QString* error )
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

  setValueOf( wake_config, *binding, parsed );
  clampAndWarn( wake_config );
  return true;
}

void clampAndWarn( WakeConfig& wake_config )
{
  for( const ParameterBinding& binding : c_bindings )
    clampInto( wake_config, binding );

  if( wake_config.backgroundWakeIntervalMsecs > 0 && wake_config.backgroundWakeIntervalMsecs < c_shortestIntervalMsecs )
  {
    qCWarning( lcCore ) << "WakeConfigStore: backgroundWakeIntervalMsecs was" << wake_config.backgroundWakeIntervalMsecs << "-- raised to"
                        << c_shortestIntervalMsecs << "(0 turns the wake off)";
    wake_config.backgroundWakeIntervalMsecs = c_shortestIntervalMsecs;
  }
}

QJsonObject toJsonObject( const WakeConfig& wake_config )
{
  QJsonObject object;
  for( const ParameterBinding& binding : c_bindings )
    object[ QLatin1String( binding.name ) ] = wake_config.*binding.field;
  return object;
}

} // namespace WakeConfigStore
