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

#include "CatalogueFile.h"
#include "Ed25519Utils.h"
#include "Log.h"
#include "ManifestFields.h"
#include "MiniAppManifest.h"
#include "PluginId.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <limits>

namespace
{

constexpr double c_largestExactInteger = 9007199254740991.0;
constexpr int c_sha256HexChars = 64;
constexpr int c_maxSdk = 1000000;

/** @brief True when \p value is a whole number from \p lowest to \p highest. */
[[nodiscard]] bool isWholeNumber( const QJsonValue& value, double lowest, double highest )
{
  if( !value.isDouble() )
    return false;
  const double number = value.toDouble();
  return number >= lowest && number <= highest && number == static_cast<double>( static_cast<qint64>( number ) );
}

/** @brief True when \p json has \p key with a value: `null` is an absent field. */
[[nodiscard]] bool has( const QJsonObject& json, const char* key )
{
  const QJsonValue value = json.value( QLatin1String( key ) );
  return !value.isUndefined() && !value.isNull();
}

/** @brief The raw bytes of 64 hex digits; empty for anything else. */
[[nodiscard]] QByteArray sha256Of( const QJsonValue& value )
{
  static const QRegularExpression hex_digest( QStringLiteral( "^[0-9a-fA-F]{%1}$" ).arg( c_sha256HexChars ) );
  if( !value.isString() || !hex_digest.match( value.toString() ).hasMatch() )
    return QByteArray();
  return QByteArray::fromHex( value.toString().toLatin1() );
}

/** @brief Reads a picture's `<key>File`, `<key>Size` and `<key>Sha256`, the file named exactly \p expected_name, within \p max_bytes. False on a bad one; absent is fine. */
[[nodiscard]] bool readPicture( const QJsonObject& json, const QString& key, const QString& expected_name, qint64 max_bytes, QString* file, qint64* size, QByteArray* sha256, QString* why )
{
  const QString file_key = key + QLatin1String( "File" );
  const QJsonValue file_value = json.value( file_key );
  if( file_value.isUndefined() || file_value.isNull() )
    return true;

  const QJsonValue size_value = json.value( key + QLatin1String( "Size" ) );
  *sha256 = sha256Of( json.value( key + QLatin1String( "Sha256" ) ) );
  if( file_value.toString() != expected_name )
    *why = QStringLiteral( "\"%1\" must be %2" ).arg( file_key, expected_name );
  else if( !isWholeNumber( size_value, 1, static_cast<double>( max_bytes ) ) )
    *why = QStringLiteral( "\"%1Size\" must be a whole number from 1 to %2" ).arg( key ).arg( max_bytes );
  else if( sha256->isEmpty() )
    *why = QStringLiteral( "\"%1Sha256\" must be 64 hex digits" ).arg( key );
  if( !why->isEmpty() )
    return false;
  *file = expected_name;
  *size = static_cast<qint64>( size_value.toDouble() );
  return true;
}

/** @brief Reads one entry. False with *why set for one to drop. */
[[nodiscard]] bool readEntry( const QJsonObject& json, qint64 max_bundle_bytes, CatalogueEntry* entry, QString* why )
{
  entry->id = json.value( QLatin1String( "id" ) ).toString();
  const QJsonValue version = json.value( QLatin1String( "version" ) );
  const QJsonValue size = json.value( QLatin1String( "size" ) );
  entry->sha256 = sha256Of( json.value( QLatin1String( "sha256" ) ) );

  if( !PluginId::isValid( entry->id ) )
  {
    *why = QStringLiteral( "\"id\" is not a reverse domain" );
    return false;
  }
  if( !ManifestFields::readNames( json.value( QLatin1String( "name" ) ), QStringLiteral( "\"name\"" ), &entry->names, why ) )
    return false;
  if( !isWholeNumber( version, 1, static_cast<double>( std::numeric_limits<quint32>::max() ) ) )
  {
    *why = QStringLiteral( "\"version\" must be a whole number from 1" );
    return false;
  }
  entry->version = static_cast<quint32>( version.toDouble() );

  // **Built from the id and the version, never taken from the file**: a
  // name with a path in it cannot be written down, whatever the file says.
  entry->file = QStringLiteral( "%1-%2.beebundle" ).arg( entry->id ).arg( entry->version );
  if( json.value( QLatin1String( "file" ) ).toString() != entry->file )
  {
    *why = QStringLiteral( "\"file\" must be %1" ).arg( entry->file );
    return false;
  }
  if( !isWholeNumber( size, 1, static_cast<double>( max_bundle_bytes ) ) )
  {
    *why = QStringLiteral( "\"size\" must be a whole number from 1 to %1" ).arg( max_bundle_bytes );
    return false;
  }
  entry->size = static_cast<qint64>( size.toDouble() );
  if( entry->sha256.isEmpty() )
  {
    *why = QStringLiteral( "\"sha256\" must be 64 hex digits" );
    return false;
  }

  if( has( json, "description" ) && !ManifestFields::readTexts( json.value( QLatin1String( "description" ) ), QStringLiteral( "\"description\"" ), MiniAppManifest::c_maxDescriptionChars, &entry->descriptions, why ) )
    return false;
  if( has( json, "author" ) && !ManifestFields::readAuthor( json.value( QLatin1String( "author" ) ), &entry->authorName, &entry->authorUrl, why ) )
    return false;
  if( has( json, "homepage" ) )
  {
    if( !ManifestFields::isHttpsAddress( json.value( QLatin1String( "homepage" ) ) ) )
    {
      *why = QStringLiteral( "\"homepage\" must be an https address" );
      return false;
    }
    entry->homepage = json.value( QLatin1String( "homepage" ) ).toString();
  }
  if( has( json, "license" ) )
  {
    if( !ManifestFields::isLicense( json.value( QLatin1String( "license" ) ) ) )
    {
      *why = QStringLiteral( "\"license\" must be an SPDX expression" );
      return false;
    }
    entry->license = json.value( QLatin1String( "license" ) ).toString();
  }
  if( has( json, "released" ) && !ManifestFields::readReleased( json.value( QLatin1String( "released" ) ), &entry->released ) )
  {
    *why = QStringLiteral( "\"released\" must be a date, YYYY-MM-DD" );
    return false;
  }
  if( has( json, "sdk" ) )
  {
    if( !isWholeNumber( json.value( QLatin1String( "sdk" ) ), 1, c_maxSdk ) )
    {
      *why = QStringLiteral( "\"sdk\" must be a whole number from 1" );
      return false;
    }
    entry->sdk = static_cast<int>( json.value( QLatin1String( "sdk" ) ).toDouble() );
  }

  if( !readPicture( json, QStringLiteral( "icon" ), entry->id + QLatin1String( ".png" ), MiniAppManifest::c_iconMaxBytes, &entry->iconFile, &entry->iconSize, &entry->iconSha256, why ) )
    return false;
  if( !readPicture( json, QStringLiteral( "screenshot" ), entry->id + QLatin1String( ".webp" ), MiniAppManifest::c_screenshotMaxBytes, &entry->screenshotFile, &entry->screenshotSize, &entry->screenshotSha256, why ) )
    return false;
  if( !entry->screenshotFile.isEmpty()
      && !ManifestFields::readTexts( json.value( QLatin1String( "screenshotCaption" ) ), QStringLiteral( "\"screenshotCaption\"" ), MiniAppManifest::c_maxDescriptionChars, &entry->screenshotCaptions, why ) )
    return false;
  return true;
}

} // namespace

CatalogueFile CatalogueFile::read( const QByteArray& bytes, const QByteArray& signature, const QByteArray& public_key, qint64 highest_serial, qint64 max_bundle_bytes, Refusal* refusal )
{
  const auto refuse = [ refusal ]( Refusal why ) -> CatalogueFile
  {
    if( refusal != nullptr )
      *refusal = why;
    return CatalogueFile();
  };
  if( refusal != nullptr )
    *refusal = Refusal::None;

  if( bytes.size() > c_maxBytes || signature.size() > c_maxSignatureBytes )
    return refuse( Refusal::TooLong );
  if( signature.size() != Ed25519Utils::c_signatureSize || !Ed25519Utils::verify( public_key, bytes, signature ) )
    return refuse( Refusal::BadSignature );

  const QJsonDocument document = QJsonDocument::fromJson( bytes );
  if( !document.isObject() )
    return refuse( Refusal::NotACatalogue );
  const QJsonObject root = document.object();
  if( root.value( QLatin1String( "kind" ) ).toString() != QLatin1String( c_kind ) )
    return refuse( Refusal::NotACatalogue );
  if( !isWholeNumber( root.value( QLatin1String( "format" ) ), 1, c_largestExactInteger ) )
    return refuse( Refusal::NotACatalogue );

  const QJsonValue serial_value = root.value( QLatin1String( "serial" ) );
  if( !isWholeNumber( serial_value, 1, c_largestExactInteger ) )
    return refuse( Refusal::BadSerial );
  const qint64 serial = static_cast<qint64>( serial_value.toDouble() );
  if( serial < highest_serial )
    return refuse( Refusal::OlderSerial );

  CatalogueFile file;
  file.m_serial = serial;
  const QJsonArray bundles = root.value( QLatin1String( "bundles" ) ).toArray();
  for( const QJsonValue& value : bundles )
  {
    if( file.m_entries.size() >= c_maxEntries )
    {
      qCDebug( lcCore ) << "CatalogueFile" << "more than" << c_maxEntries << "entries: the rest dropped";
      break;
    }
    CatalogueEntry entry;
    QString why;
    if( !value.isObject() || !readEntry( value.toObject(), max_bundle_bytes, &entry, &why ) )
    {
      qCDebug( lcCore ) << "CatalogueFile" << "an entry dropped:" << qPrintable( value.toObject().value( QLatin1String( "id" ) ).toString() ) << qPrintable( why );
      continue;
    }
    bool is_new = true;
    for( CatalogueEntry& kept : file.m_entries )
    {
      if( kept.id != entry.id )
        continue;
      is_new = false;
      if( entry.version > kept.version )
        kept = entry;
      break;
    }
    if( is_new )
      file.m_entries.append( entry );
  }
  return file;
}
