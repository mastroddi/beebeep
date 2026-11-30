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



#include "StrangerChatConfigStore.h"
#include "Log.h"

#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{

/** The settings group every scaling parameter lives in. */
constexpr auto c_settingsGroup = "Scaling";

/**
 * @struct ParameterBinding
 * @brief One parameter's name, the field it writes, and the smallest value that still means something.
 */
struct ParameterBinding
{
  const char* name;
  int StrangerChatConfig::* field;
  int smallestUsable;
};

/** StrangerChatConfig's own declaration order, which is also the order network_stats prints them in. */
constexpr ParameterBinding c_bindings[] = {
  { "strangerChatPacePerMinute", &StrangerChatConfig::pacePerMinute, 1 },
  { "strangerChatPaceBurst",     &StrangerChatConfig::paceBurst,     1 }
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
void setValueOf( StrangerChatConfig& stranger_chat_config, const ParameterBinding& binding, qint64 new_value )
{
  stranger_chat_config.*binding.field = static_cast<int>( std::clamp<qint64>( new_value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() ) );
}

/** @brief Clamps one field up to its own smallest usable value, warning by name when it actually had to. */
void clampUpTo( StrangerChatConfig& stranger_chat_config, const ParameterBinding& binding )
{
  if( stranger_chat_config.*binding.field >= binding.smallestUsable )
    return;

  qCWarning( lcCore ) << "StrangerChatConfigStore: parameter" << binding.name << "was" << stranger_chat_config.*binding.field
                      << "-- raised to its smallest usable value" << binding.smallestUsable;
  stranger_chat_config.*binding.field = binding.smallestUsable;
}

} // anonymous namespace

namespace StrangerChatConfigStore
{

QStringList parameterNames()
{
  QStringList names;
  names.reserve( static_cast<qsizetype>( std::size( c_bindings ) ) );
  for( const ParameterBinding& binding : c_bindings )
    names.append( QString::fromLatin1( binding.name ) );
  return names;
}

StrangerChatConfig load( const QSettings& settings )
{
  StrangerChatConfig stranger_chat_config;
  for( const ParameterBinding& binding : c_bindings )
  {
    const QVariant stored = settings.value( QLatin1String( c_settingsGroup ) + QLatin1Char( '/' ) + QLatin1String( binding.name ) );
    if( !stored.isValid() )
      continue;

    bool parsed_ok = false;
    const qint64 parsed = stored.toString().trimmed().toLongLong( &parsed_ok );
    if( !parsed_ok )
    {
      qCWarning( lcCore ) << "StrangerChatConfigStore:" << c_settingsGroup << "/" << binding.name << "is not a whole number ("
                          << qPrintable( stored.toString() ) << ") -- keeping the default" << stranger_chat_config.*binding.field;
      continue;
    }

    setValueOf( stranger_chat_config, binding, parsed );
  }

  clampAndWarn( stranger_chat_config );
  return stranger_chat_config;
}

bool applyNamedParameter( StrangerChatConfig& stranger_chat_config, const QString& name, const QString& value, QString* error )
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

  setValueOf( stranger_chat_config, *binding, parsed );
  clampAndWarn( stranger_chat_config );
  return true;
}

void clampAndWarn( StrangerChatConfig& stranger_chat_config )
{
  for( const ParameterBinding& binding : c_bindings )
    clampUpTo( stranger_chat_config, binding );
}

QJsonObject toJsonObject( const StrangerChatConfig& stranger_chat_config )
{
  QJsonObject object;
  for( const ParameterBinding& binding : c_bindings )
    object[ QLatin1String( binding.name ) ] = stranger_chat_config.*binding.field;
  return object;
}

} // namespace StrangerChatConfigStore
