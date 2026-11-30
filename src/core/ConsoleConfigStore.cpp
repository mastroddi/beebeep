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

#include "ConsoleConfigStore.h"
#include "Log.h"

#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{

/** The settings group the console's parameters live in. */
constexpr auto c_settingsGroup = "Console";

/**
 * @struct ParameterBinding
 * @brief One parameter's name, the field it writes, and the range in which it still means something.
 */
struct ParameterBinding
{
  const char* name;
  int ConsoleConfig::* field;
  int smallestUsable;
  int largestUsable;
};

/** ConsoleConfig's own declaration order, which is also the order network_stats prints them in. */
constexpr ParameterBinding c_bindings[] = {
  // 0 is a meaning: no wait at all. The top stays far below the five seconds after which Windows calls a program hung.
  { "consoleFarewellBudgetMsecs", &ConsoleConfig::farewellBudgetMsecs, 0, 2000 },
  // Never 0: a window answers in a turn of its event loop. The top stays below a minute, for a debugger's pause.
  { "consoleGuiTimeoutMsecs", &ConsoleConfig::guiTimeoutMsecs, 100, 60000 }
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
void setValueOf( ConsoleConfig& console_config, const ParameterBinding& binding, qint64 new_value )
{
  console_config.*binding.field = static_cast<int>( std::clamp<qint64>( new_value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() ) );
}

/** @brief Clamps one field into its own usable range, warning by name when it actually had to. */
void clampInto( ConsoleConfig& console_config, const ParameterBinding& binding )
{
  const int clamped = std::clamp( console_config.*binding.field, binding.smallestUsable, binding.largestUsable );
  if( clamped == console_config.*binding.field )
    return;

  qCWarning( lcCore ) << "ConsoleConfigStore: parameter" << binding.name << "was" << console_config.*binding.field << "-- clamped to" << clamped;
  console_config.*binding.field = clamped;
}

} // anonymous namespace

namespace ConsoleConfigStore
{

QStringList parameterNames()
{
  QStringList names;
  names.reserve( static_cast<qsizetype>( std::size( c_bindings ) ) );
  for( const ParameterBinding& binding : c_bindings )
    names.append( QString::fromLatin1( binding.name ) );
  return names;
}

ConsoleConfig load( const QSettings& settings )
{
  ConsoleConfig console_config;
  for( const ParameterBinding& binding : c_bindings )
  {
    const QVariant stored = settings.value( QLatin1String( c_settingsGroup ) + QLatin1Char( '/' ) + QLatin1String( binding.name ) );
    if( !stored.isValid() )
      continue;

    bool parsed_ok = false;
    const qint64 parsed = stored.toString().trimmed().toLongLong( &parsed_ok );
    if( !parsed_ok )
    {
      qCWarning( lcCore ) << "ConsoleConfigStore:" << c_settingsGroup << "/" << binding.name << "is not a whole number ("
                          << qPrintable( stored.toString() ) << ") -- keeping the default" << console_config.*binding.field;
      continue;
    }

    setValueOf( console_config, binding, parsed );
  }

  clampAndWarn( console_config );
  return console_config;
}

bool applyNamedParameter( ConsoleConfig& console_config, const QString& name, const QString& value, QString* error )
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

  setValueOf( console_config, *binding, parsed );
  clampAndWarn( console_config );
  return true;
}

void clampAndWarn( ConsoleConfig& console_config )
{
  for( const ParameterBinding& binding : c_bindings )
    clampInto( console_config, binding );
}

QJsonObject toJsonObject( const ConsoleConfig& console_config )
{
  QJsonObject object;
  for( const ParameterBinding& binding : c_bindings )
    object[ QLatin1String( binding.name ) ] = console_config.*binding.field;
  return object;
}

} // namespace ConsoleConfigStore
