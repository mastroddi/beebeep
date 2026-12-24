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


#include "MiniAppManifest.h"
#include "ManifestFields.h"
#include "MiniAppBundle.h"
#include "PluginId.h"
#include "PluginManifestFile.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QUrl>

#include <limits>

namespace
{

constexpr int c_maxPlayers = 256;
constexpr int c_maxUrlChars = 512;

/** A mode's id travels in an invitation: letters, digits, `-` and `_`, up to 64. */
bool isModeWord( const QString& id )
{
  static const QRegularExpression pattern( QStringLiteral( "^[A-Za-z0-9][A-Za-z0-9_-]{0,63}$" ) );
  return pattern.match( id ).hasMatch();
}

/** A bundle path among files whose name ends with extension (".png"), as a manifest field names it. */
bool isListedFile( const QJsonValue& value, const QHash<QString, QByteArray>& files, QLatin1String extension )
{
  return value.isString() && files.contains( value.toString() ) && value.toString().endsWith( extension, Qt::CaseInsensitive );
}

/** True when json asks for something a page cannot have: the key is there and not false. */
bool asksFor( const QJsonObject& json, const char* key )
{
  const QJsonValue value = json.value( QLatin1String( key ) );
  return !value.isUndefined() && !( value.isBool() && !value.toBool() );
}

bool readModes( const QJsonValue& value, QList<MiniAppManifest::Mode>* modes, QString* error )
{
  if( !value.isArray() || value.toArray().isEmpty() || value.toArray().size() > MiniAppManifest::c_maxModes )
  {
    *error = QStringLiteral( "\"modes\" must be an array of 1 to %1 modes" ).arg( MiniAppManifest::c_maxModes );
    return false;
  }
  for( const QJsonValue& entry : value.toArray() )
  {
    if( !entry.isObject() )
    {
      *error = QStringLiteral( "every mode must be an object" );
      return false;
    }
    const QJsonObject json = entry.toObject();
    MiniAppManifest::Mode parsed;
    PluginMode& mode = parsed.mode;
    mode.id = json.value( QStringLiteral( "id" ) ).toString().trimmed();
    if( !isModeWord( mode.id ) )
    {
      *error = QStringLiteral( "every mode needs an \"id\" (letters, digits, - and _, at most 64)" );
      return false;
    }
    if( !ManifestFields::readNames( json.value( QStringLiteral( "name" ) ), QStringLiteral( "mode %1's name" ).arg( mode.id ), &parsed.names, error ) )
      return false;
    mode.name = parsed.names.value( QStringLiteral( "en" ) );

    const QJsonValue min_players = json.value( QStringLiteral( "minPlayers" ) );
    const QJsonValue max_players = json.value( QStringLiteral( "maxPlayers" ) );
    if( !PluginManifestFile::paceFromName( json.value( QStringLiteral( "pace" ) ).toString().trimmed(), &mode.pace ) )
      *error = QStringLiteral( "mode %1: \"pace\" must be \"correspondence\", \"liveTurnBased\" or \"realTime\"" ).arg( mode.id );
    else if( !PluginManifestFile::pathClassFromName( json.value( QStringLiteral( "requiredPath" ) ).toString( QStringLiteral( "bluetooth" ) ).trimmed(), &mode.requiredPath ) )
      *error = QStringLiteral( "mode %1: \"requiredPath\" must be \"direct\", \"relay\" or \"bluetooth\"" ).arg( mode.id );
    else if( !min_players.isDouble() || !max_players.isDouble() || min_players.toInteger() < 1 || max_players.toInteger() < min_players.toInteger()
             || max_players.toInteger() > c_maxPlayers )
      *error = QStringLiteral( "mode %1: \"minPlayers\" and \"maxPlayers\" must be whole numbers, 1 <= min <= max <= %2" ).arg( mode.id ).arg( c_maxPlayers );
    else if( asksFor( json, "needsLiveChannel" ) || asksFor( json, "rings" ) || asksFor( json, "needsMicrophone" ) || asksFor( json, "capturesScreen" ) )
      *error = QStringLiteral( "mode %1: a page has no live channel, no ring, no microphone and no screen capture" ).arg( mode.id );
    else if( asksFor( json, "resumable" ) && ( asksFor( json, "persistent" ) || max_players.toInteger() < 2 ) )
      *error = QStringLiteral( "mode %1: \"resumable\" is for a session with others that is not persistent" ).arg( mode.id );
    else
    {
      for( const MiniAppManifest::Mode& earlier : std::as_const( *modes ) )
      {
        if( earlier.mode.id == mode.id )
          *error = QStringLiteral( "mode %1 is declared twice" ).arg( mode.id );
      }
    }
    if( !error->isEmpty() )
      return false;
    mode.minPlayers = static_cast<int>( min_players.toInteger() );
    mode.maxPlayers = static_cast<int>( max_players.toInteger() );
    mode.persistent = json.value( QStringLiteral( "persistent" ) ).toBool( false );
    mode.resumable = json.value( QStringLiteral( "resumable" ) ).toBool( false );
    mode.headerAction = json.value( QStringLiteral( "headerAction" ) ).toBool( false );
    mode.inChatMenu = mode.maxPlayers == 1 && json.value( QStringLiteral( "inChatMenu" ) ).toBool( false );
    mode.iconName = json.value( QStringLiteral( "iconName" ) ).toString().trimmed();
    modes->append( parsed );
  }
  return true;
}

bool readFiles( const QJsonValue& value, QHash<QString, QByteArray>* files, QString* error )
{
  if( !value.isObject() || value.toObject().isEmpty() || value.toObject().size() > MiniAppBundle::c_maxFiles )
  {
    *error = QStringLiteral( "\"bundle.files\" must be an object of 1 to %1 files, path -> SHA-256" ).arg( MiniAppBundle::c_maxFiles );
    return false;
  }
  static const QRegularExpression hex_digest( QStringLiteral( "^[0-9a-fA-F]{64}$" ) );
  const QJsonObject object = value.toObject();
  for( auto it = object.constBegin(); it != object.constEnd(); ++it )
  {
    const QString path = it.key();
    if( MiniAppBundle::isBeeBeepsOwn( path ) )
    {
      *error = QStringLiteral( "%1 is BeeBEEP's own: a bundle may not ship it" ).arg( path );
      return false;
    }
    if( !MiniAppBundle::isBundlePath( path ) || MiniAppBundle::mimeTypeFor( path ).isEmpty() )
    {
      *error = QStringLiteral( "%1 is not a path or a type a bundle may carry" ).arg( path );
      return false;
    }
    if( !it.value().isString() || !hex_digest.match( it.value().toString() ).hasMatch() )
    {
      *error = QStringLiteral( "%1: the SHA-256 must be 64 hex digits" ).arg( path );
      return false;
    }
    files->insert( path, QByteArray::fromHex( it.value().toString().toLatin1() ) );
  }
  return true;
}

} // anonymous namespace

MiniAppManifest MiniAppManifest::fromJson( const QByteArray& bytes, QString* error )
{
  QString why;
  const auto fail = [ &why, error ]() -> MiniAppManifest
  {
    if( error )
      *error = why;
    return MiniAppManifest();
  };
  if( error )
    error->clear();

  QJsonParseError parse_error;
  const QJsonDocument document = QJsonDocument::fromJson( bytes, &parse_error );
  if( parse_error.error != QJsonParseError::NoError || !document.isObject() )
  {
    why = QStringLiteral( "not a JSON object: %1" ).arg( parse_error.errorString() );
    return fail();
  }
  const QJsonObject json = document.object();

  MiniAppManifest manifest;
  manifest.m_id = json.value( QStringLiteral( "id" ) ).toString().trimmed();
  const QJsonValue version = json.value( QStringLiteral( "version" ) );
  const QJsonValue sdk = json.value( QStringLiteral( "sdk" ) );
  const QString category = json.value( QStringLiteral( "category" ) ).toString().trimmed();
  const QJsonValue bundle_value = json.value( QStringLiteral( "bundle" ) );
  manifest.m_storeUrl = json.value( QStringLiteral( "storeUrl" ) ).toString().trimmed();

  if( !PluginId::isValid( manifest.m_id ) )
    why = QStringLiteral( "\"id\" must be a reverse domain: three or more lower-case components separated by dots (net.beebeep.chess)" );
  else if( !ManifestFields::readNames( json.value( QStringLiteral( "name" ) ), QStringLiteral( "\"name\"" ), &manifest.m_names, &why ) )
    ; // why says it
  else if( !version.isDouble() || version.toInteger() < 1 || version.toInteger() > std::numeric_limits<quint32>::max() )
    why = QStringLiteral( "\"version\" must be a whole number from 1" );
  else if( !sdk.isDouble() || sdk.toInteger() < 1 || sdk.toInteger() > 1000000 )
    why = QStringLiteral( "\"sdk\" must be a whole number from 1" );
  else if( sdk.toInteger() > c_supportedSdk )
  {
    // **A newer command set is read no further**: its category, modes,
    // files and face may use names this build has never heard of, and the
    // reader's answer must be "update BeeBEEP", never "malformed".
    manifest.m_version = static_cast<quint32>( version.toInteger() );
    manifest.m_sdk = static_cast<int>( sdk.toInteger() );
    return manifest;
  }
  else if( !PluginManifestFile::categoryFromName( category, &manifest.m_category ) )
    why = QStringLiteral( "\"category\" must be \"game\", \"utility\" or \"communication\", not \"%1\"" ).arg( category );
  else if( manifest.m_storeUrl.size() > c_maxUrlChars )
    why = QStringLiteral( "\"storeUrl\" is too long" );
  else if( !bundle_value.isObject() )
    why = QStringLiteral( "no \"bundle\" object" );
  else if( !readModes( json.value( QStringLiteral( "modes" ) ), &manifest.m_modes, &why ) )
    ;
  else if( !readFiles( bundle_value.toObject().value( QStringLiteral( "files" ) ), &manifest.m_files, &why ) )
    ;
  else
  {
    manifest.m_entry = bundle_value.toObject().value( QStringLiteral( "entry" ) ).toString().trimmed();
    if( !manifest.m_files.contains( manifest.m_entry ) || !manifest.m_entry.endsWith( QLatin1String( ".html" ), Qt::CaseInsensitive ) )
      why = QStringLiteral( "\"bundle.entry\" must be an .html file among \"bundle.files\"" );
    else
      (void)readFace( json, &manifest, &why );
  }
  if( !why.isEmpty() )
    return fail();

  manifest.m_version = static_cast<quint32>( version.toInteger() );
  manifest.m_sdk = static_cast<int>( sdk.toInteger() );
  return manifest;
}

int MiniAppManifest::sdkOf( const QByteArray& bytes )
{
  const QJsonDocument document = QJsonDocument::fromJson( bytes );
  const QJsonValue sdk = document.isObject() ? document.object().value( QStringLiteral( "sdk" ) ) : QJsonValue();
  return sdk.isDouble() && sdk.toInteger() >= 1 && sdk.toInteger() <= 1000000 ? static_cast<int>( sdk.toInteger() ) : 0;
}

QString MiniAppManifest::pickName( const QMap<QString, QString>& names, const QString& language )
{
  if( language.isEmpty() )
    return names.value( QStringLiteral( "en" ) );
  if( names.contains( language ) )
    return names.value( language );
  const qsizetype cut = language.indexOf( QRegularExpression( QStringLiteral( "[_-]" ) ) );
  if( cut > 0 && names.contains( language.left( cut ) ) )
    return names.value( language.left( cut ) );
  return names.value( QStringLiteral( "en" ) );
}

QString MiniAppManifest::nameFor( const QString& language ) const
{
  return pickName( m_names, language );
}

bool MiniAppManifest::readFace( const QJsonObject& json, MiniAppManifest* manifest, QString* why )
{
  const auto has = [ &json ]( const char* key ) { return json.contains( QLatin1String( key ) ); };
  const auto value = [ &json ]( const char* key ) { return json.value( QLatin1String( key ) ); };

  if( has( "icon" ) )
  {
    if( !isListedFile( value( "icon" ), manifest->m_files, QLatin1String( ".png" ) ) )
    {
      *why = QStringLiteral( "\"icon\" must be a .png among \"bundle.files\"" );
      return false;
    }
    manifest->m_iconPath = value( "icon" ).toString();
  }
  if( has( "author" ) && !ManifestFields::readAuthor( value( "author" ), &manifest->m_authorName, &manifest->m_authorUrl, why ) )
    return false;
  if( has( "description" ) && !ManifestFields::readTexts( value( "description" ), QStringLiteral( "\"description\"" ), c_maxDescriptionChars, &manifest->m_descriptions, why ) )
    return false;
  if( has( "homepage" ) )
  {
    if( !ManifestFields::isHttpsAddress( value( "homepage" ) ) )
    {
      *why = QStringLiteral( "\"homepage\" must be an https address" );
      return false;
    }
    manifest->m_homepage = value( "homepage" ).toString();
  }
  if( has( "license" ) )
  {
    if( !ManifestFields::isLicense( value( "license" ) ) )
    {
      *why = QStringLiteral( "\"license\" must be an SPDX expression (GPL-3.0-only)" );
      return false;
    }
    manifest->m_license = value( "license" ).toString();
  }
  if( has( "released" ) )
  {
    // Its form alone, never against this computer's clock: a wrong clock decides nothing.
    if( !ManifestFields::readReleased( value( "released" ), &manifest->m_released ) )
    {
      *why = QStringLiteral( "\"released\" must be a date, YYYY-MM-DD" );
      return false;
    }
  }
  if( has( "screenshot" ) )
  {
    if( !value( "screenshot" ).isObject() )
    {
      *why = QStringLiteral( "\"screenshot\" must be an object { \"file\", \"caption\" }" );
      return false;
    }
    const QJsonObject screenshot = value( "screenshot" ).toObject();
    if( !isListedFile( screenshot.value( QStringLiteral( "file" ) ), manifest->m_files, QLatin1String( ".webp" ) ) )
    {
      *why = QStringLiteral( "\"screenshot.file\" must be a .webp among \"bundle.files\"" );
      return false;
    }
    if( !ManifestFields::readTexts( screenshot.value( QStringLiteral( "caption" ) ), QStringLiteral( "\"screenshot.caption\"" ), c_maxDescriptionChars, &manifest->m_screenshotCaptions, why ) )
      return false;
    manifest->m_screenshotPath = screenshot.value( QStringLiteral( "file" ) ).toString();
  }
  return true;
}

MiniAppInfo MiniAppManifest::info( const QString& language ) const
{
  MiniAppInfo info;
  info.description = pickName( m_descriptions, language );
  info.authorName = m_authorName;
  info.authorUrl = m_authorUrl;
  info.homepage = m_homepage;
  info.license = m_license;
  info.released = m_released;
  info.screenshotPath = m_screenshotPath;
  info.screenshotCaption = pickName( m_screenshotCaptions, language );
  info.screenshotSha256 = m_files.value( m_screenshotPath );
  info.sdk = m_sdk;
  return info;
}

PluginManifest MiniAppManifest::toPluginManifest( const QString& language ) const
{
  PluginManifest manifest;
  manifest.id = m_id;
  manifest.version = m_version;
  manifest.name = nameFor( language );
  manifest.storeUrl = m_storeUrl;
  manifest.category = m_category;
  for( const Mode& declared : m_modes )
  {
    PluginMode mode = declared.mode;
    mode.name = pickName( declared.names, language );
    manifest.modes.append( mode );
  }
  return manifest;
}
