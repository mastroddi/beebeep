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

#include "ManifestFields.h"
#include "HttpsAddress.h"
#include "MiniAppManifest.h"
#include "TextRules.h"

#include <QJsonObject>
#include <QRegularExpression>

namespace
{

// A decode bound, not a policy: a person's name for a language is a few words.
constexpr int c_maxNameChars = 128;
constexpr int c_maxLanguageChars = 16;

} // namespace

bool ManifestFields::readNames( const QJsonValue& value, const QString& what, QMap<QString, QString>* names, QString* error )
{
  if( !value.isObject() )
  {
    *error = QStringLiteral( "%1 must be an object of languages, {\"en\": ...}" ).arg( what );
    return false;
  }
  const QJsonObject object = value.toObject();
  for( auto it = object.constBegin(); it != object.constEnd(); ++it )
  {
    const QString name = it.value().toString().trimmed();
    if( !it.value().isString() || name.isEmpty() || name.size() > c_maxNameChars || it.key().isEmpty() || it.key().size() > c_maxLanguageChars )
    {
      *error = QStringLiteral( "%1: the name for \"%2\" must be a short, non-empty string" ).arg( what, it.key() );
      return false;
    }
    if( TextRules::hasMarkupBrackets( name ) )
    {
      *error = QStringLiteral( "%1: the name for \"%2\" may not contain '<' or '>'" ).arg( what, it.key() );
      return false;
    }
    names->insert( it.key(), name );
  }
  if( !names->contains( QStringLiteral( "en" ) ) )
  {
    *error = QStringLiteral( "%1 needs an \"en\" name" ).arg( what );
    return false;
  }
  return true;
}

bool ManifestFields::readTexts( const QJsonValue& value, const QString& what, int max_chars, QMap<QString, QString>* texts, QString* error )
{
  if( !value.isObject() )
  {
    *error = QStringLiteral( "%1 must be an object of languages, {\"en\": ...}" ).arg( what );
    return false;
  }
  const QJsonObject object = value.toObject();
  for( auto it = object.constBegin(); it != object.constEnd(); ++it )
  {
    const QString text = it.value().toString().trimmed();
    if( !it.value().isString() || text.isEmpty() || characterCount( text ) > max_chars || it.key().isEmpty() || it.key().size() > c_maxLanguageChars )
    {
      *error = QStringLiteral( "%1 in \"%2\" must be a non-empty text of at most %3 characters" ).arg( what, it.key() ).arg( max_chars );
      return false;
    }
    if( TextRules::hasMarkupBrackets( text ) )
    {
      *error = QStringLiteral( "%1 in \"%2\" may not contain '<' or '>'" ).arg( what, it.key() );
      return false;
    }
    texts->insert( it.key(), text );
  }
  if( !texts->contains( QStringLiteral( "en" ) ) )
  {
    *error = QStringLiteral( "%1 needs an \"en\" text" ).arg( what );
    return false;
  }
  return true;
}

qsizetype ManifestFields::characterCount( const QString& text )
{
  return text.toUcs4().size();
}

bool ManifestFields::isHttpsAddress( const QJsonValue& value )
{
  return value.isString() && HttpsAddress::isValid( value.toString() );
}

bool ManifestFields::readAuthor( const QJsonValue& value, QString* name, QString* url, QString* error )
{
  if( !value.isObject() )
  {
    *error = QStringLiteral( "\"author\" must be an object { \"name\", \"url\" }" );
    return false;
  }
  const QJsonObject author = value.toObject();
  const QJsonValue name_value = author.value( QStringLiteral( "name" ) );
  const QString trimmed_name = name_value.toString().trimmed();
  if( !name_value.isString() || trimmed_name.isEmpty() || characterCount( trimmed_name ) > MiniAppManifest::c_maxAuthorNameChars || TextRules::hasMarkupBrackets( trimmed_name ) )
  {
    *error = QStringLiteral( "\"author.name\" must be a non-empty text of at most %1 characters, with no '<' or '>'" ).arg( MiniAppManifest::c_maxAuthorNameChars );
    return false;
  }
  if( author.contains( QStringLiteral( "url" ) ) && !isHttpsAddress( author.value( QStringLiteral( "url" ) ) ) )
  {
    *error = QStringLiteral( "\"author.url\" must be an https address" );
    return false;
  }
  *name = trimmed_name;
  *url = author.value( QStringLiteral( "url" ) ).toString();
  return true;
}

bool ManifestFields::isLicense( const QJsonValue& value )
{
  static const QRegularExpression spdx( QStringLiteral( "^[A-Za-z0-9.+\\-() ]{1,64}$" ) );
  return value.isString() && spdx.match( value.toString() ).hasMatch();
}

bool ManifestFields::readReleased( const QJsonValue& value, QDate* released )
{
  static const QRegularExpression iso_date( QStringLiteral( "^\\d{4}-\\d{2}-\\d{2}$" ) );
  const QDate date = QDate::fromString( value.toString(), Qt::ISODate );
  if( !value.isString() || !iso_date.match( value.toString() ).hasMatch() || !date.isValid() )
    return false;
  *released = date;
  return true;
}
