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

#include "DefaultChatConfigStore.h"
#include "Log.h"

#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{

/** The settings group every scaling parameter lives in -- the same one the other three stores read. */
constexpr auto c_settingsGroup = "Scaling";

/**
 * @struct ParameterBinding
 * @brief One parameter's name, the field it writes, and the smallest value that still means something.
 */
struct ParameterBinding
{
  const char* name;
  int DefaultChatConfig::* field;
  int smallestUsable;
};

/** DefaultChatConfig's own declaration order, which is also the order network_stats prints them in. */
constexpr ParameterBinding c_bindings[] = {
  { "defaultChatMaxOnlineUsers",      &DefaultChatConfig::maxOnlineUsers,     1 },
  // Zero is a meaning here: enabled again only once nobody is left.
  { "defaultChatResumeOnlineUsers",   &DefaultChatConfig::resumeOnlineUsers,  0 },
  { "defaultChatPeakWindowMsecs",     &DefaultChatConfig::peakWindowMsecs,    1 },
  { "defaultChatCopyDeadlineMsecs",   &DefaultChatConfig::copyDeadlineMsecs,  1 },
  { "defaultChatPaceBurst",           &DefaultChatConfig::paceBurst,          1 },
  { "defaultChatPaceIntervalMsecs",   &DefaultChatConfig::paceIntervalMsecs,  1 },
  { "defaultChatLegacyPaceBurst",     &DefaultChatConfig::legacyPaceBurst,    1 },
  { "defaultChatLegacyPaceIntervalMsecs", &DefaultChatConfig::legacyPaceIntervalMsecs, 1 }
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
void setValueOf( DefaultChatConfig& default_chat_config, const ParameterBinding& binding, qint64 new_value )
{
  default_chat_config.*binding.field = static_cast<int>( std::clamp<qint64>( new_value, std::numeric_limits<int>::min(), std::numeric_limits<int>::max() ) );
}

/** @brief Clamps one field up to its own smallest usable value, warning by name when it actually had to. */
void clampUpTo( DefaultChatConfig& default_chat_config, const ParameterBinding& binding )
{
  if( default_chat_config.*binding.field >= binding.smallestUsable )
    return;

  qCWarning( lcCore ) << "DefaultChatConfigStore: parameter" << binding.name << "was" << default_chat_config.*binding.field
                      << "-- raised to its smallest usable value" << binding.smallestUsable;
  default_chat_config.*binding.field = binding.smallestUsable;
}

} // anonymous namespace

namespace DefaultChatConfigStore
{

QStringList parameterNames()
{
  QStringList names;
  names.reserve( static_cast<qsizetype>( std::size( c_bindings ) ) );
  for( const ParameterBinding& binding : c_bindings )
    names.append( QString::fromLatin1( binding.name ) );
  return names;
}

DefaultChatConfig load( const QSettings& settings )
{
  DefaultChatConfig default_chat_config;
  for( const ParameterBinding& binding : c_bindings )
  {
    const QVariant stored = settings.value( QLatin1String( c_settingsGroup ) + QLatin1Char( '/' ) + QLatin1String( binding.name ) );
    if( !stored.isValid() )
      continue;

    bool parsed_ok = false;
    const qint64 parsed = stored.toString().trimmed().toLongLong( &parsed_ok );
    if( !parsed_ok )
    {
      qCWarning( lcCore ) << "DefaultChatConfigStore:" << c_settingsGroup << "/" << binding.name << "is not a whole number ("
                          << qPrintable( stored.toString() ) << ") -- keeping the default" << default_chat_config.*binding.field;
      continue;
    }

    setValueOf( default_chat_config, binding, parsed );
  }

  clampAndWarn( default_chat_config );
  return default_chat_config;
}

bool applyNamedParameter( DefaultChatConfig& default_chat_config, const QString& name, const QString& value, QString* error )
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

  setValueOf( default_chat_config, *binding, parsed );
  clampAndWarn( default_chat_config );
  return true;
}

void clampAndWarn( DefaultChatConfig& default_chat_config )
{
  for( const ParameterBinding& binding : c_bindings )
    clampUpTo( default_chat_config, binding );

  // Kept as given: a measurement may want the state to follow the peak
  // with no hysteresis at all, and it is what a typo looks like too.
  if( default_chat_config.resumeOnlineUsers >= default_chat_config.maxOnlineUsers )
  {
    qCWarning( lcCore ) << "DefaultChatConfigStore: defaultChatResumeOnlineUsers (" << default_chat_config.resumeOnlineUsers
                        << ") is not below defaultChatMaxOnlineUsers (" << default_chat_config.maxOnlineUsers
                        << ") -- no hysteresis, sending may flicker around the cap";
  }
}

QJsonObject toJsonObject( const DefaultChatConfig& default_chat_config )
{
  QJsonObject object;
  for( const ParameterBinding& binding : c_bindings )
    object[ QLatin1String( binding.name ) ] = default_chat_config.*binding.field;
  return object;
}

} // namespace DefaultChatConfigStore
