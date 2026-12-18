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


#include "SupportRedaction.h"

#include <QRegularExpression>
#include <QSettings>
#include <QStringList>
#include <QVariant>

#include <algorithm>
#include <array>

namespace
{
// A later key named so (a ...Hash, ...Seed, ...Salt) is removed by the rule too, never by a list.
constexpr std::array<const char*, 8> c_secretWords = { "password", "secret", "private", "key", "token", "hash", "seed", "salt" };
// The profile's own fields, as the settings spell them without their "Local" prefix and as JSON spells them.
constexpr std::array<const char*, 10> c_personalFields = { "firstname", "lastname", "email", "phonenumber", "phone", "birthdate", "location", "info",
                                                           "uuidaccount", "uuiddomain" }; // the account and domain the uuid came from: who this is
// A path names the person's account (/home/<account>, C:\Users\<account>): said only filled or empty, whatever its key.
constexpr std::array<const char*, 2> c_pathWords = { "folder", "path" };

QString valueText( const QVariant& value )
{
  if( value.typeId() == QMetaType::QStringList )
    return value.toStringList().join( QStringLiteral( ", " ) );
  if( value.typeId() == QMetaType::QByteArray )
    return QStringLiteral( "<%1 bytes>" ).arg( value.toByteArray().size() );
  if( value.canConvert<QString>() )
    return value.toString();
  return QStringLiteral( "<%1>" ).arg( QString::fromLatin1( value.typeName() ) );
}

/** @brief "https://host:port/<removed>" for text that is an address with more than its host; an empty string for text that is no address. */
QString addressText( const QString& text )
{
  static const QRegularExpression address( QStringLiteral( "^\\s*([A-Za-z][A-Za-z0-9+.-]*://)([^/?#\\\\\\s]*)(.*)$" ), QRegularExpression::DotMatchesEverythingOption );
  const QRegularExpressionMatch match = address.match( text );
  if( !match.hasMatch() )
    return QString();
  const QString authority = match.captured( 2 );
  const QString host = authority.mid( authority.lastIndexOf( QLatin1Char( '@' ) ) + 1 ); // a user and its password are no host
  const QString rest = match.captured( 3 ).trimmed();
  const bool host_alone = host == authority && ( rest.isEmpty() || rest == QLatin1String( "/" ) );
  return match.captured( 1 ) + host + ( host_alone ? rest : QLatin1Char( '/' ) + QLatin1String( SupportRedaction::c_removed ) );
}

bool isFilled( const QVariant& value )
{
  return !value.isNull() && !value.toString().trimmed().isEmpty();
}

QJsonValue cleanedValue( const QJsonValue& value )
{
  if( value.isObject() )
    return SupportRedaction::cleanedJson( value.toObject() );
  if( value.isArray() )
    return SupportRedaction::cleanedJson( value.toArray() );
  return value;
}
}

SupportRedaction::Rule SupportRedaction::ruleFor( const QString& key )
{
  QString name = key.section( QLatin1Char( '/' ), -1 ).toLower();
  if( std::any_of( c_secretWords.cbegin(), c_secretWords.cend(), [ &name ]( const char* word ) { return name.contains( QLatin1String( word ) ); } ) )
    return Rule::Remove;
  if( name.startsWith( QLatin1String( "local" ) ) )
    name = name.mid( 5 );
  if( std::any_of( c_personalFields.cbegin(), c_personalFields.cend(), [ &name ]( const char* field ) { return name == QLatin1String( field ); } ) )
    return Rule::SayIfFilled;
  if( std::any_of( c_pathWords.cbegin(), c_pathWords.cend(), [ &name ]( const char* word ) { return name.contains( QLatin1String( word ) ); } ) )
    return Rule::SayIfFilled;
  return Rule::Keep;
}

QString SupportRedaction::shownValue( const QString& key, const QVariant& value )
{
  QString shown;
  switch( ruleFor( key ) )
  {
    case Rule::Remove: shown = QLatin1String( c_removed ); break;
    case Rule::SayIfFilled: shown = QLatin1String( isFilled( value ) ? c_set : c_empty ); break;
    case Rule::Keep:
      shown = valueText( value );
      if( const QString address = addressText( shown ); !address.isEmpty() )
        shown = address;
      else if( key.endsWith( QLatin1String( "/source" ), Qt::CaseInsensitive ) )
        shown = QLatin1String( isFilled( value ) ? c_set : c_empty ); // an address written without its scheme
      break;
  }
  // One line per key: a value's own line breaks would read as other keys.
  shown.replace( QLatin1Char( '\n' ), QLatin1String( "\\n" ) ).replace( QLatin1Char( '\r' ), QLatin1String( "\\r" ) );
  return shown;
}

QByteArray SupportRedaction::cleanedSettings( const QString& file_path )
{
  // Read only: a QSettings that never sets a value never writes the file, even one another instance has open.
  const QSettings settings( file_path, QSettings::IniFormat );
  if( settings.status() != QSettings::NoError )
    return QByteArray();

  QByteArray text;
  for( const QString& key : settings.allKeys() )
  {
    text += ( key + QLatin1String( " = " ) + shownValue( key, settings.value( key ) ) ).toUtf8() + '\n';
  }
  return text;
}

QJsonObject SupportRedaction::cleanedJson( const QJsonObject& object )
{
  QJsonObject cleaned;
  for( auto it = object.constBegin(); it != object.constEnd(); ++it )
  {
    switch( ruleFor( it.key() ) )
    {
      case Rule::Remove:
        if( it.value().isDouble() || it.value().isBool() )
          cleaned.insert( it.key(), it.value() );
        else
          cleaned.insert( it.key(), QLatin1String( c_removed ) );
        break;
      case Rule::SayIfFilled: cleaned.insert( it.key(), QLatin1String( isFilled( it.value().toVariant() ) ? c_set : c_empty ) ); break;
      case Rule::Keep: cleaned.insert( it.key(), cleanedValue( it.value() ) ); break;
    }
  }
  return cleaned;
}

QJsonArray SupportRedaction::cleanedJson( const QJsonArray& array )
{
  QJsonArray cleaned;
  for( const QJsonValue& value : array )
    cleaned.append( cleanedValue( value ) );
  return cleaned;
}
