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

#include "SmartPasswordProtection.h"

#include <QRegularExpression>
#include <QSet>
#include <QStringList>

#include <algorithm>
#include <cmath>

namespace
{

/** Below this, weak. */
constexpr double c_mediumBits = 40.0;
/** From this, strong. */
constexpr double c_strongBits = 60.0;
/** A word of a phrase, as a dictionary guesser counts it. */
constexpr double c_wordBits = 11.0;
/** A common password or word, whatever its length. */
constexpr double c_commonTokenBits = 8.0;
/** A year 1950-2039: about 90 choices. */
constexpr double c_yearBits = 4.0;
/** A digit anywhere else. */
constexpr double c_digitBits = 3.32;

/** The passwords and words guessers try first, case-folded and with the usual swaps undone. */
const QSet<QString>& commonTokens()
{
  static const QSet<QString> tokens = {
    // The commonest passwords.
    QStringLiteral( "password" ), QStringLiteral( "passw" ), QStringLiteral( "pass" ), QStringLiteral( "qwerty" ), QStringLiteral( "qwertz" ),
    QStringLiteral( "azerty" ), QStringLiteral( "abc" ), QStringLiteral( "abcdef" ), QStringLiteral( "letmein" ), QStringLiteral( "welcome" ),
    QStringLiteral( "admin" ), QStringLiteral( "administrator" ), QStringLiteral( "root" ), QStringLiteral( "login" ), QStringLiteral( "master" ),
    QStringLiteral( "secret" ), QStringLiteral( "iloveyou" ), QStringLiteral( "love" ), QStringLiteral( "monkey" ), QStringLiteral( "dragon" ),
    QStringLiteral( "sunshine" ), QStringLiteral( "princess" ), QStringLiteral( "football" ), QStringLiteral( "baseball" ), QStringLiteral( "soccer" ),
    QStringLiteral( "shadow" ), QStringLiteral( "superman" ), QStringLiteral( "batman" ), QStringLiteral( "trustno" ), QStringLiteral( "starwars" ),
    QStringLiteral( "hello" ), QStringLiteral( "freedom" ), QStringLiteral( "whatever" ), QStringLiteral( "michael" ), QStringLiteral( "jordan" ),
    QStringLiteral( "charlie" ), QStringLiteral( "jennifer" ), QStringLiteral( "hunter" ), QStringLiteral( "ranger" ), QStringLiteral( "buster" ),
    QStringLiteral( "pepper" ), QStringLiteral( "ginger" ), QStringLiteral( "summer" ), QStringLiteral( "winter" ), QStringLiteral( "autumn" ),
    QStringLiteral( "spring" ), QStringLiteral( "changeme" ), QStringLiteral( "default" ), QStringLiteral( "guest" ), QStringLiteral( "test" ),
    QStringLiteral( "user" ), QStringLiteral( "temp" ), QStringLiteral( "office" ), QStringLiteral( "home" ), QStringLiteral( "family" ),
    QStringLiteral( "network" ), QStringLiteral( "wifi" ), QStringLiteral( "internet" ), QStringLiteral( "computer" ), QStringLiteral( "company" ),
    QStringLiteral( "work" ), QStringLiteral( "school" ), QStringLiteral( "chat" ), QStringLiteral( "beebeep" ), QStringLiteral( "bee" ),
    // The same in Italian, German, French, Spanish.
    QStringLiteral( "ciao" ), QStringLiteral( "casa" ), QStringLiteral( "famiglia" ), QStringLiteral( "ufficio" ), QStringLiteral( "lavoro" ),
    QStringLiteral( "scuola" ), QStringLiteral( "amore" ), QStringLiteral( "mamma" ), QStringLiteral( "papa" ), QStringLiteral( "nonno" ),
    QStringLiteral( "nonna" ), QStringLiteral( "juventus" ), QStringLiteral( "inter" ), QStringLiteral( "milan" ), QStringLiteral( "roma" ),
    QStringLiteral( "napoli" ), QStringLiteral( "italia" ), QStringLiteral( "segreto" ), QStringLiteral( "parola" ), QStringLiteral( "chiave" ),
    QStringLiteral( "rete" ), QStringLiteral( "azienda" ), QStringLiteral( "studio" ), QStringLiteral( "sole" ), QStringLiteral( "stella" ),
    QStringLiteral( "passwort" ), QStringLiteral( "hallo" ), QStringLiteral( "geheim" ), QStringLiteral( "schatz" ), QStringLiteral( "motdepasse" ),
    QStringLiteral( "soleil" ), QStringLiteral( "bonjour" ), QStringLiteral( "contrasena" ), QStringLiteral( "hola" ), QStringLiteral( "amor" ),
  };
  return tokens;
}

/** The usual swaps of letters for digits and symbols, undone; case folded. */
QString folded( const QString& token )
{
  QString result = token.toLower();
  for( QChar& c : result )
  {
    switch( c.unicode() )
    {
    case '0': c = QLatin1Char( 'o' ); break;
    case '1': c = QLatin1Char( 'i' ); break;
    case '3': c = QLatin1Char( 'e' ); break;
    case '4': c = QLatin1Char( 'a' ); break;
    case '5': c = QLatin1Char( 's' ); break;
    case '@': c = QLatin1Char( 'a' ); break;
    case '$': c = QLatin1Char( 's' ); break;
    default: break;
    }
  }
  return result;
}

bool isYear( const QString& digits )
{
  bool ok = false;
  const int year = digits.toInt( &ok );
  return ok && digits.size() == 4 && year >= 1950 && year <= 2039;
}

/** A trailing number's bits: a year, or each digit. */
double trailingDigitsBits( const QString& digits )
{
  if( digits.isEmpty() )
    return 0.0;
  return isYear( digits ) ? c_yearBits : c_digitBits * digits.size();
}

/** The length that counts: a run of three or more equal, consecutive or keyboard-row characters is one. */
int effectiveLength( const QString& token )
{
  static const QStringList rows = { QStringLiteral( "qwertyuiop" ), QStringLiteral( "asdfghjkl" ), QStringLiteral( "zxcvbnm" ), QStringLiteral( "1234567890" ) };
  const QString lower = token.toLower();
  int length = 0;
  qsizetype i = 0;
  while( i < lower.size() )
  {
    // Equal or consecutive codes, either way.
    qsizetype run = 1;
    if( i + 1 < lower.size() )
    {
      const int step = lower.at( i + 1 ).unicode() - lower.at( i ).unicode();
      if( step >= -1 && step <= 1 )
      {
        while( i + run < lower.size() && lower.at( i + run ).unicode() - lower.at( i + run - 1 ).unicode() == step )
          ++run;
      }
    }
    // The longest keyboard-row stretch from here.
    qsizetype row_run = 1;
    for( const QString& row : rows )
    {
      const qsizetype start = row.indexOf( lower.at( i ) );
      if( start < 0 )
        continue;
      qsizetype matched = 1;
      while( i + matched < lower.size() && start + matched < row.size() && lower.at( i + matched ) == row.at( start + matched ) )
        ++matched;
      row_run = std::max( row_run, matched );
    }
    const qsizetype longest = std::max( run, row_run );
    if( longest >= 3 )
    {
      length += 1;
      i += longest;
    }
    else
    {
      length += 1;
      i += 1;
    }
  }
  return length;
}

/** log2 of the characters a token draws from. */
double poolBits( const QString& token )
{
  bool lower = false, upper = false, digit = false, symbol = false, beyond_ascii = false;
  for( const QChar c : token )
  {
    if( c.unicode() > 127 )
      beyond_ascii = true;
    else if( c.isLower() )
      lower = true;
    else if( c.isUpper() )
      upper = true;
    else if( c.isDigit() )
      digit = true;
    else
      symbol = true;
  }
  const int pool = ( lower ? 26 : 0 ) + ( upper ? 26 : 0 ) + ( digit ? 10 : 0 ) + ( symbol ? 33 : 0 ) + ( beyond_ascii ? 100 : 0 );
  return pool > 1 ? std::log2( static_cast<double>( pool ) ) : 0.0;
}

/** One token's bits, as the character reading counts it. */
double tokenBits( const QString& token )
{
  static const QRegularExpression trailing_digits( QStringLiteral( "^(.*?)([0-9]*)$" ) );
  const QRegularExpressionMatch match = trailing_digits.match( token );
  const QString head = match.captured( 1 );
  const QString digits = match.captured( 2 );
  if( head.isEmpty() && isYear( digits ) )
    return c_yearBits;
  if( !head.isEmpty() && commonTokens().contains( folded( head ) ) )
    return c_commonTokenBits + trailingDigitsBits( digits );
  if( commonTokens().contains( folded( token ) ) )
    return c_commonTokenBits;
  return effectiveLength( token ) * poolBits( token );
}

bool isWord( const QString& token )
{
  return token.size() >= 3 && std::ranges::all_of( token, []( const QChar c ) { return c.isLetter(); } );
}

} // anonymous namespace

double SmartPasswordProtection::estimatedBits( const QString& password )
{
  static const QRegularExpression separators( QStringLiteral( "[\\s\\-_.]+" ) );
  const QStringList tokens = password.split( separators, Qt::SkipEmptyParts );

  double character_reading = 0.0;
  double other_tokens = 0.0;
  int words = 0;
  for( const QString& token : tokens )
  {
    const double bits = tokenBits( token );
    character_reading += bits;
    if( isWord( token ) )
      ++words;
    else
      other_tokens += bits;
  }
  if( words < 2 )
    return character_reading;
  return std::min( character_reading, words * c_wordBits + other_tokens );
}

SmartPasswordProtection::Level SmartPasswordProtection::assess( const QString& password )
{
  const double bits = estimatedBits( password );
  if( bits >= c_strongBits )
    return Level::Strong;
  return bits >= c_mediumBits ? Level::Medium : Level::Weak;
}

std::optional<SmartPasswordProtection::Level> SmartPasswordProtection::minimumFromName( const QString& name )
{
  const QString word = name.trimmed().toLower();
  if( word == QLatin1String( "medium" ) )
    return Level::Medium;
  if( word == QLatin1String( "strong" ) )
    return Level::Strong;
  return std::nullopt;
}
