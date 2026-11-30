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



#ifndef MM_COMMANDVALUESHAPE_H
#define MM_COMMANDVALUESHAPE_H

#include "CommandArgumentType.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QStringList>
#include <QUuid>

#include <optional>

/**
 * @brief What one command argument takes: its JSON type and the bounds within it.
 *
 * Born for `set`'s `value`, whose shape depends on `param` (valuesBy); every
 * CommandArgument has one since (CommandArgument::shape()). **JSON Schema's
 * own key names** (`type`, `enum`, `minimum`, `maximum`, `maxLength`,
 * `minItems`, `format`, `pattern`), `type` in the words `help` prints for an
 * argument: a generator of tool schemas copies an entry without a table of
 * its own.
 *
 * **Enforced, one declaration**: CommandManager::dispatch() admits a value
 * through takesTypeOf() and admit() before the handler, and the handler gets
 * the canonical form -- `help`, a generated schema and the check cannot
 * drift, there being only this. **A loose spelling is declared, not
 * tolerated in a handler**: `caseInsensitive` matches the enum without case
 * and hands on the canonical spelling; an `int` takes its text form too (a
 * shell client sends text) and hands on the number.
 *
 * **An int's text form is decimal digits only**: no space, no plus, no
 * fraction, a leading minus only where the minimum is negative -- a space or
 * a plus comes from a bug upstream, never from a person typing an id. **An
 * int is never negative unless its minimum says so**: every int a command
 * takes today is an id, a count, a port or a duration, so the default
 * minimum is 0 and `help` prints it.
 */
struct CommandValueShape
{
  CommandArgumentType type = CommandArgumentType::Unspecified;
  QStringList enumValues;           /**< The canonical spellings; empty when open. */
  std::optional<qint64> minimum;    /**< An int's lowest value; 0 when not given (see the struct's comment). */
  std::optional<qint64> maximum;
  bool caseInsensitive = false;     /**< The enum matched without case; the canonical spelling is handed on. */
  QString description;              /**< What a value means where the bounds do not say it ("0 for no limit"); empty when they do. */
  std::optional<int> maxLength;     /**< A string's longest length, in QString (UTF-16) units as TextRules counts them. */
  std::optional<int> minItems;      /**< An array's fewest items. */
  QString format;                   /**< A string's format: "uuid" (a non-null QUuid, handed on without braces), or empty. */
  QString pattern;                  /**< A regular expression the string must match, searched as JSON Schema's `pattern` is (^ and $ for the whole string), or empty. */

  /** @brief True when value's JSON type is one this shape takes: a string for an enum, a number or its text for an int; anything for `Any` and `Unspecified`. */
  [[nodiscard]] bool takesTypeOf( const QJsonValue& value ) const
  {
    if( !enumValues.isEmpty() )
      return value.isString();

    switch( type )
    {
    case CommandArgumentType::Int:
      return value.isDouble() || value.isString();
    case CommandArgumentType::String:
      return value.isString();
    case CommandArgumentType::Bool:
      return value.isBool();
    case CommandArgumentType::Array:
      return value.isArray();
    case CommandArgumentType::Object:
      return value.isObject();
    case CommandArgumentType::Any:
    case CommandArgumentType::Unspecified:
      break;
    }
    return true;
  }

  /** @brief value in its canonical form (the enum's own spelling, an int as a JSON number, a uuid without braces); nullopt when the shape refuses it, the type included. `Any` and `Unspecified` check nothing. */
  [[nodiscard]] std::optional<QJsonValue> admit( const QJsonValue& value ) const
  {
    if( !takesTypeOf( value ) )
      return std::nullopt;

    if( !enumValues.isEmpty() )
    {
      const QString text = value.toString();
      const Qt::CaseSensitivity sensitivity = caseInsensitive ? Qt::CaseInsensitive : Qt::CaseSensitive;
      for( const QString& canonical : enumValues )
      {
        if( text.compare( canonical, sensitivity ) == 0 )
          return QJsonValue( canonical );
      }
      return std::nullopt;
    }

    switch( type )
    {
    case CommandArgumentType::Int:
      return admitInt( value );
    case CommandArgumentType::String:
      return admitString( value.toString() );
    case CommandArgumentType::Array:
      if( minItems && value.toArray().size() < *minItems )
        return std::nullopt;
      break;
    case CommandArgumentType::Bool:
    case CommandArgumentType::Object:
    case CommandArgumentType::Any:
    case CommandArgumentType::Unspecified:
      break;
    }
    return value;
  }

  /** @brief The JSON type the shape takes, in words for a refusal's text: "a string", "a whole number", "true or false". */
  [[nodiscard]] QString typeInWords() const
  {
    if( !enumValues.isEmpty() )
      return QStringLiteral( "a string" );

    switch( type )
    {
    case CommandArgumentType::Int:
      return QStringLiteral( "a whole number" );
    case CommandArgumentType::String:
      return QStringLiteral( "a string" );
    case CommandArgumentType::Bool:
      return QStringLiteral( "true or false" );
    case CommandArgumentType::Array:
      return QStringLiteral( "an array" );
    case CommandArgumentType::Object:
      return QStringLiteral( "an object" );
    case CommandArgumentType::Any:
    case CommandArgumentType::Unspecified:
      break;
    }
    return QStringLiteral( "anything" );
  }

  /** @brief What the shape takes, in words for a refusal's text: "on or off", "a whole number from 0 to 1048576 (0 for no limit)". */
  [[nodiscard]] QString expectation() const
  {
    const QString words = boundsInWords();
    return description.isEmpty() ? words : QStringLiteral( "%1 (%2)" ).arg( words, description );
  }

  /** @brief The bounds alone as `help` prints them beside an argument's own type and enum: only the keys that say something, an int's minimum always. */
  [[nodiscard]] QJsonObject boundsToJson() const
  {
    QJsonObject bounds;
    if( type == CommandArgumentType::Int && enumValues.isEmpty() )
      bounds["minimum"] = effectiveMinimum();
    if( maximum )
      bounds["maximum"] = *maximum;
    if( caseInsensitive )
      bounds["caseInsensitive"] = true;
    if( maxLength )
      bounds["maxLength"] = *maxLength;
    if( minItems )
      bounds["minItems"] = *minItems;
    if( !format.isEmpty() )
      bounds["format"] = format;
    if( !pattern.isEmpty() )
      bounds["pattern"] = pattern;
    return bounds;
  }

  /** @brief The entry as `help` prints it in valuesBy: only the keys that say something. */
  [[nodiscard]] QJsonObject toJson() const
  {
    QJsonObject shape = boundsToJson();
    const QString type_word = commandArgumentTypeWord( type );
    if( !type_word.isEmpty() )
      shape["type"] = type_word;
    if( !enumValues.isEmpty() )
      shape["enum"] = QJsonArray::fromStringList( enumValues );
    if( !description.isEmpty() )
      shape["description"] = description;
    return shape;
  }

private:
  [[nodiscard]] qint64 effectiveMinimum() const noexcept { return minimum.value_or( 0 ); }

  [[nodiscard]] std::optional<QJsonValue> admitInt( const QJsonValue& value ) const
  {
    bool ok = false;
    qint64 number = 0;
    if( value.isDouble() )
    {
      // Two defaults tell "not a whole number within qint64" apart from a real value equal to either.
      number = value.toInteger( 0 );
      ok = number == value.toInteger( 1 );
    }
    else
    {
      // Anchored with \A and \z: `$` would also match before a trailing newline, which toLongLong() then trims.
      static const QRegularExpression signed_digits( QRegularExpression::anchoredPattern( QStringLiteral( "-?[0-9]+" ) ) );
      static const QRegularExpression digits( QRegularExpression::anchoredPattern( QStringLiteral( "[0-9]+" ) ) );
      const QString text = value.toString();
      if( ( effectiveMinimum() < 0 ? signed_digits : digits ).match( text ).hasMatch() )
        number = text.toLongLong( &ok ); // refuses a text past qint64, never wraps it
    }
    if( !ok || number < effectiveMinimum() || ( maximum && number > *maximum ) )
      return std::nullopt;
    return QJsonValue( number );
  }

  [[nodiscard]] std::optional<QJsonValue> admitString( const QString& text ) const
  {
    if( maxLength && text.size() > *maxLength )
      return std::nullopt;
    if( !pattern.isEmpty() )
    {
      // Searched, as JSON Schema does (a whole-string pattern anchors itself with ^ and $). Its `$` is
      // ECMA-262's, the very end; PCRE's also matches before a final newline, so a match ending short of
      // the text is not one there.
      const QRegularExpressionMatch match = QRegularExpression( pattern ).match( text );
      if( !match.hasMatch() || ( pattern.endsWith( QLatin1Char( '$' ) ) && match.capturedEnd() != text.size() ) )
        return std::nullopt;
    }
    if( format == QLatin1String( "uuid" ) )
    {
      const QUuid uuid = QUuid::fromString( text );
      if( uuid.isNull() )
        return std::nullopt;
      return QJsonValue( uuid.toString( QUuid::WithoutBraces ) );
    }
    return QJsonValue( text );
  }

  [[nodiscard]] QString boundsInWords() const
  {
    if( !enumValues.isEmpty() )
    {
      if( enumValues.size() == 1 )
        return enumValues.first();
      return QStringLiteral( "%1 or %2" ).arg( enumValues.mid( 0, enumValues.size() - 1 ).join( QStringLiteral( ", " ) ), enumValues.last() );
    }

    switch( type )
    {
    case CommandArgumentType::Int:
      if( maximum )
        return QStringLiteral( "a whole number from %1 to %2" ).arg( effectiveMinimum() ).arg( *maximum );
      return QStringLiteral( "a whole number from %1" ).arg( effectiveMinimum() );
    case CommandArgumentType::String:
      if( format == QLatin1String( "uuid" ) )
        return QStringLiteral( "a uuid" );
      if( !pattern.isEmpty() )
        return QStringLiteral( "a string matching %1" ).arg( pattern );
      if( maxLength )
        return QStringLiteral( "a string of at most %1 characters" ).arg( *maxLength );
      break;
    case CommandArgumentType::Array:
      if( minItems )
        return QStringLiteral( "an array of at least %1 item(s)" ).arg( *minItems );
      break;
    case CommandArgumentType::Bool:
    case CommandArgumentType::Object:
    case CommandArgumentType::Any:
    case CommandArgumentType::Unspecified:
      break;
    }
    return typeInWords();
  }
};

#endif // MM_COMMANDVALUESHAPE_H
