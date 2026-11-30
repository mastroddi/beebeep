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


#include "PluginManifestFile.h"
#include "TextRules.h"
#include "PluginId.h"
#include "MiniAppManifest.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

namespace
{

// The one placeholder a launch may never carry: the token goes in the environment.
constexpr auto c_tokenPlaceholder = "%TOKEN%";
// A decode bound, not a policy: a manifest is a small file written by hand.
constexpr int c_maxModes = 32;
constexpr int c_maxLaunchArguments = 64;
constexpr int c_maxPlayers = 256;

} // anonymous namespace

const QString PluginManifestFile::c_fileName = QStringLiteral( "manifest.json" );

PluginManifestFile PluginManifestFile::read( const QString& path, QString* error )
{
  Q_ASSERT( error );
  error->clear();

  QFile file( path );
  if( !file.open( QIODevice::ReadOnly ) )
  {
    *error = QStringLiteral( "cannot read %1: %2" ).arg( path, file.errorString() );
    return PluginManifestFile();
  }

  QJsonParseError parse_error;
  const QJsonDocument document = QJsonDocument::fromJson( file.readAll(), &parse_error );
  if( parse_error.error != QJsonParseError::NoError || !document.isObject() )
  {
    *error = QStringLiteral( "%1 is not a JSON object: %2" ).arg( path, parse_error.errorString() );
    return PluginManifestFile();
  }
  return fromJsonObject( document.object(), error );
}

PluginManifestFile PluginManifestFile::fromJsonObject( const QJsonObject& json, QString* error )
{
  Q_ASSERT( error );
  error->clear();

  PluginManifestFile manifest;
  manifest.m_id = json.value( QStringLiteral( "id" ) ).toString().trimmed();
  const bool is_bundle = json.contains( QStringLiteral( "bundle" ) );
  // A bundle's name is an object of languages (MiniAppManifest reads it whole); here the English one is enough for the loader's own words.
  const QJsonValue name_value = json.value( QStringLiteral( "name" ) );
  manifest.m_name = ( is_bundle && name_value.isObject() ? name_value.toObject().value( QStringLiteral( "en" ) ) : name_value ).toString().trimmed();
  manifest.m_library = json.value( QStringLiteral( "library" ) ).toString().trimmed();
  manifest.m_icon = json.value( QStringLiteral( "icon" ) ).toString().trimmed();
  manifest.m_storeUrl = json.value( QStringLiteral( "storeUrl" ) ).toString().trimmed();
  const bool is_external = json.contains( QStringLiteral( "launch" ) );
  const QJsonValue version_value = json.value( QStringLiteral( "version" ) );
  const QString category_name = json.value( QStringLiteral( "category" ) ).toString().trimmed();
  // A bundle of a later command set may name a category this build does not know: its answer is "update BeeBEEP".
  const QJsonValue sdk_value = json.value( QStringLiteral( "sdk" ) );
  const bool is_newer_sdk = is_bundle && sdk_value.isDouble() && sdk_value.toInteger() > MiniAppManifest::c_supportedSdk;

  if( manifest.m_id.isEmpty() )
    *error = QStringLiteral( "no \"id\"" );
  else if( !PluginId::isValid( manifest.m_id ) )
    *error = QStringLiteral( "\"id\" must be a reverse domain: three or more lower-case components separated by dots (net.beebeep.chess)" );
  else if( manifest.m_name.isEmpty() )
    *error = QStringLiteral( "no \"name\"" );
  else if( TextRules::hasMarkupBrackets( manifest.m_name ) )
    *error = QStringLiteral( "\"name\" may not contain '<' or '>'" );
  else if( !version_value.isDouble() || version_value.toInteger() < 1 )
    *error = QStringLiteral( "\"version\" must be a whole number from 1" );
  else if( !categoryFromName( category_name, &manifest.m_category ) )
  {
    if( is_newer_sdk )
      manifest.m_isCategoryUnknown = true;
    else
      *error = QStringLiteral( "\"category\" must be \"game\" or \"utility\", not \"%1\"" ).arg( category_name );
  }
  else if( manifest.m_library.contains( QLatin1Char( '/' ) ) || manifest.m_library.contains( QLatin1Char( '\\' ) ) )
    *error = QStringLiteral( "\"library\" must be a file name beside the manifest" );
  else if( is_external && json.contains( QStringLiteral( "library" ) ) )
    *error = QStringLiteral( "\"launch\" and \"library\" exclude each other" );
  else if( is_bundle && ( is_external || json.contains( QStringLiteral( "library" ) ) ) )
    *error = QStringLiteral( "\"bundle\" excludes \"launch\" and \"library\"" );
  else if( !isInsideFolder( manifest.m_icon ) )
    *error = QStringLiteral( "\"icon\" must be a path inside the plugin's folder" );

  // The external form's own two (each sets *error when it refuses).
  if( error->isEmpty() && is_external
      && readLaunch( json.value( QStringLiteral( "launch" ) ), &manifest.m_launch, error ) )
    (void)readModes( json.value( QStringLiteral( "modes" ) ), &manifest.m_modes, error );

  if( !error->isEmpty() )
    return PluginManifestFile();
  manifest.m_version = static_cast<quint32>( version_value.toInteger() );
  manifest.m_isBundle = is_bundle;
  return manifest;
}

bool PluginManifestFile::isInsideFolder( const QString& relative_path )
{
  if( relative_path.isEmpty() )
    return true;
  // Absolute in any platform's spelling (`/x`, `C:/x`, `C:\\x`, `\\\\server\\share`), or climbing out: refused -- the icon is the plugin's own file.
  if( QDir::isAbsolutePath( relative_path ) || relative_path.startsWith( QLatin1Char( '/' ) ) || relative_path.startsWith( QLatin1Char( '\\' ) )
      || relative_path.contains( QLatin1Char( ':' ) ) )
    return false;
  const QStringList parts = QString( relative_path ).replace( QLatin1Char( '\\' ), QLatin1Char( '/' ) ).split( QLatin1Char( '/' ) );
  return !parts.contains( QStringLiteral( ".." ) );
}

bool PluginManifestFile::readLaunch( const QJsonValue& value, QStringList* launch, QString* error )
{
  if( !value.isArray() || value.toArray().isEmpty() || value.toArray().size() > c_maxLaunchArguments )
  {
    *error = QStringLiteral( "\"launch\" must be an array of 1 to %1 strings, the program first" ).arg( c_maxLaunchArguments );
    return false;
  }
  for( const QJsonValue& argument : value.toArray() )
  {
    if( !argument.isString() )
    {
      *error = QStringLiteral( "\"launch\" must hold strings only" );
      return false;
    }
    if( argument.toString().contains( QLatin1String( c_tokenPlaceholder ), Qt::CaseInsensitive ) )
    {
      *error = QStringLiteral( "\"launch\" must not carry %1: the token is given in the environment (BEEBEEP_PLUGIN_TOKEN)" ).arg( QLatin1String( c_tokenPlaceholder ) );
      return false;
    }
    launch->append( argument.toString() );
  }
  if( launch->first().trimmed().isEmpty() )
  {
    *error = QStringLiteral( "\"launch\" names no program" );
    return false;
  }
  return true;
}

bool PluginManifestFile::readModes( const QJsonValue& value, QList<PluginMode>* modes, QString* error )
{
  if( !value.isArray() || value.toArray().isEmpty() || value.toArray().size() > c_maxModes )
  {
    *error = QStringLiteral( "\"modes\" must be an array of 1 to %1 modes" ).arg( c_maxModes );
    return false;
  }
  for( const QJsonValue& entry : value.toArray() )
  {
    const QJsonObject json = entry.toObject();
    PluginMode mode;
    mode.id = json.value( QStringLiteral( "id" ) ).toString().trimmed();
    mode.name = json.value( QStringLiteral( "name" ) ).toString().trimmed();
    const QString pace = json.value( QStringLiteral( "pace" ) ).toString().trimmed();
    const QString path = json.value( QStringLiteral( "requiredPath" ) ).toString( QStringLiteral( "bluetooth" ) ).trimmed();
    const QJsonValue min_players = json.value( QStringLiteral( "minPlayers" ) );
    const QJsonValue max_players = json.value( QStringLiteral( "maxPlayers" ) );
    mode.persistent = json.value( QStringLiteral( "persistent" ) ).toBool( false );
    mode.resumable = json.value( QStringLiteral( "resumable" ) ).toBool( false );
    mode.relayAllowed = json.value( QStringLiteral( "relayAllowed" ) ).toBool( true );
    const bool pace_known = paceFromName( pace, &mode.pace );
    const bool path_known = pathClassFromName( path, &mode.requiredPath );

    if( !entry.isObject() || mode.id.isEmpty() || mode.name.isEmpty() )
      *error = QStringLiteral( "every mode needs an \"id\" and a \"name\"" );
    else if( TextRules::hasMarkupBrackets( mode.name ) )
      *error = QStringLiteral( "mode %1: \"name\" may not contain '<' or '>'" ).arg( mode.id );
    else if( !pace_known )
      *error = QStringLiteral( "mode %1: \"pace\" must be \"correspondence\", \"liveTurnBased\" or \"realTime\"" ).arg( mode.id );
    else if( !path_known )
      *error = QStringLiteral( "mode %1: \"requiredPath\" must be \"direct\", \"relay\" or \"bluetooth\"" ).arg( mode.id );
    else if( !min_players.isDouble() || !max_players.isDouble() || min_players.toInteger() < 1 || max_players.toInteger() < min_players.toInteger()
             || max_players.toInteger() > c_maxPlayers )
      *error = QStringLiteral( "mode %1: \"minPlayers\" and \"maxPlayers\" must be whole numbers, 1 <= min <= max <= %2" ).arg( mode.id ).arg( c_maxPlayers );
    else if( json.value( QStringLiteral( "needsLiveChannel" ) ).toBool( false ) )
      *error = QStringLiteral( "mode %1: the live channel is not available to an external plugin" ).arg( mode.id );
    else if( mode.resumable && ( mode.persistent || max_players.toInteger() < 2 ) )
      *error = QStringLiteral( "mode %1: \"resumable\" is for a session with others that is not persistent" ).arg( mode.id );
    else
    {
      for( const PluginMode& earlier : std::as_const( *modes ) )
      {
        if( earlier.id == mode.id )
          *error = QStringLiteral( "mode %1 is declared twice" ).arg( mode.id );
      }
    }
    if( !error->isEmpty() )
      return false;
    mode.minPlayers = static_cast<int>( min_players.toInteger() );
    mode.maxPlayers = static_cast<int>( max_players.toInteger() );
    modes->append( mode );
  }
  return true;
}

PluginManifest PluginManifestFile::toPluginManifest( const QString& folder_path ) const
{
  PluginManifest manifest;
  manifest.id = m_id;
  manifest.version = m_version;
  manifest.name = m_name;
  manifest.iconPath = m_icon.isEmpty() ? QString() : QDir( folder_path ).filePath( m_icon );
  manifest.storeUrl = m_storeUrl;
  manifest.category = m_category;
  manifest.modes = m_modes;
  return manifest;
}

QString PluginManifestFile::library() const
{
  return m_library.isEmpty() ? defaultLibraryName( m_id ) : m_library;
}

QString PluginManifestFile::defaultLibraryName( const QString& plugin_id )
{
#if defined( Q_OS_WIN )
  return QStringLiteral( "beebeep-plugin-%1.dll" ).arg( PluginId::lastComponent( plugin_id ) );
#elif defined( Q_OS_DARWIN )
  return QStringLiteral( "libbeebeep-plugin-%1.dylib" ).arg( PluginId::lastComponent( plugin_id ) );
#else
  return QStringLiteral( "libbeebeep-plugin-%1.so" ).arg( PluginId::lastComponent( plugin_id ) );
#endif
}

bool PluginManifestFile::matches( const PluginManifest& manifest ) const noexcept
{
  return isValid() && manifest.id == m_id && manifest.version == m_version && manifest.category == m_category;
}

bool PluginManifestFile::matches( const PluginManifestFile& other ) const noexcept
{
  return isValid() && other.isValid() && other.m_id == m_id && other.m_version == m_version && other.m_category == m_category;
}

QString PluginManifestFile::categoryName( PluginManifest::Category category )
{
  switch( category )
  {
  case PluginManifest::Category::Game: return QStringLiteral( "game" );
  case PluginManifest::Category::Utility: return QStringLiteral( "utility" );
  case PluginManifest::Category::Communication: return QStringLiteral( "communication" );
  case PluginManifest::Category::NumCategories: break;
  }
  return QStringLiteral( "unknown" );
}

bool PluginManifestFile::categoryFromName( const QString& name, PluginManifest::Category* category )
{
  Q_ASSERT( category );
  for( quint8 value = 0; value < static_cast<quint8>( PluginManifest::Category::NumCategories ); ++value )
  {
    const auto candidate = static_cast<PluginManifest::Category>( value );
    if( name.compare( categoryName( candidate ), Qt::CaseInsensitive ) == 0 )
    {
      *category = candidate;
      return true;
    }
  }
  return false;
}

QString PluginManifestFile::paceName( PluginMode::Pace pace )
{
  switch( pace )
  {
  case PluginMode::Pace::Correspondence: return QStringLiteral( "correspondence" );
  case PluginMode::Pace::LiveTurnBased: return QStringLiteral( "liveTurnBased" );
  case PluginMode::Pace::RealTime: return QStringLiteral( "realTime" );
  case PluginMode::Pace::NumPaces: break;
  }
  return QStringLiteral( "unknown" );
}

bool PluginManifestFile::paceFromName( const QString& name, PluginMode::Pace* pace )
{
  Q_ASSERT( pace );
  for( quint8 index = 0; index < static_cast<quint8>( PluginMode::Pace::NumPaces ); ++index )
  {
    const auto candidate = static_cast<PluginMode::Pace>( index );
    if( name.compare( paceName( candidate ), Qt::CaseInsensitive ) == 0 )
    {
      *pace = candidate;
      return true;
    }
  }
  return false;
}

bool PluginManifestFile::pathClassFromName( const QString& name, PluginMode::PathClass* path_class )
{
  Q_ASSERT( path_class );
  for( quint8 index = 0; index < static_cast<quint8>( PluginMode::PathClass::NumPathClasses ); ++index )
  {
    const auto candidate = static_cast<PluginMode::PathClass>( index );
    if( name.compare( pathClassName( candidate ), Qt::CaseInsensitive ) == 0 )
    {
      *path_class = candidate;
      return true;
    }
  }
  return false;
}

QString PluginManifestFile::pathClassName( PluginMode::PathClass path_class )
{
  switch( path_class )
  {
  case PluginMode::PathClass::Direct: return QStringLiteral( "direct" );
  case PluginMode::PathClass::Relay: return QStringLiteral( "relay" );
  case PluginMode::PathClass::Bluetooth: return QStringLiteral( "bluetooth" );
  case PluginMode::PathClass::NumPathClasses: break;
  }
  return QStringLiteral( "unknown" );
}
