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


#include "ChatTextFormat.h"
#include "WireString.h"
#include "TextRules.h"

#include <QDataStream>
#include <QIODevice>
#include <QList>
#include <QStringList>

#include <algorithm>
#include <utility>

namespace
{

/** One language the code screen offers: the name shown, every name it is known by (lower case), its file extension. */
struct KnownLanguage
{
  QString name;
  QStringList names;
  QString extension;
};

/** The common languages, and every one BeeBEEP itself is written or packaged in (Qt's own files, macOS and iOS, Android, the installers); the code screen lists them by name. */
const QList<KnownLanguage> c_knownLanguages{
  { QStringLiteral( "Python" ), { QStringLiteral( "python" ), QStringLiteral( "py" ) }, QStringLiteral( "py" ) },
  { QStringLiteral( "C" ), { QStringLiteral( "c" ) }, QStringLiteral( "c" ) },
  { QStringLiteral( "C++" ), { QStringLiteral( "c++" ), QStringLiteral( "cpp" ), QStringLiteral( "cxx" ), QStringLiteral( "hpp" ), QStringLiteral( "hxx" ) }, QStringLiteral( "cpp" ) },
  { QStringLiteral( "C#" ), { QStringLiteral( "c#" ), QStringLiteral( "csharp" ), QStringLiteral( "cs" ) }, QStringLiteral( "cs" ) },
  { QStringLiteral( "Java" ), { QStringLiteral( "java" ) }, QStringLiteral( "java" ) },
  { QStringLiteral( "JavaScript" ), { QStringLiteral( "javascript" ), QStringLiteral( "js" ), QStringLiteral( "mjs" ) }, QStringLiteral( "js" ) },
  { QStringLiteral( "TypeScript" ), { QStringLiteral( "typescript" ), QStringLiteral( "ts" ) }, QStringLiteral( "ts" ) },
  { QStringLiteral( "JSON" ), { QStringLiteral( "json" ) }, QStringLiteral( "json" ) },
  { QStringLiteral( "XML" ), { QStringLiteral( "xml" ) }, QStringLiteral( "xml" ) },
  { QStringLiteral( "HTML" ), { QStringLiteral( "html" ), QStringLiteral( "htm" ) }, QStringLiteral( "html" ) },
  { QStringLiteral( "CSS" ), { QStringLiteral( "css" ) }, QStringLiteral( "css" ) },
  { QStringLiteral( "SQL" ), { QStringLiteral( "sql" ) }, QStringLiteral( "sql" ) },
  { QStringLiteral( "Bash" ), { QStringLiteral( "bash" ), QStringLiteral( "sh" ), QStringLiteral( "shell" ), QStringLiteral( "zsh" ) }, QStringLiteral( "sh" ) },
  { QStringLiteral( "PowerShell" ), { QStringLiteral( "powershell" ), QStringLiteral( "ps1" ) }, QStringLiteral( "ps1" ) },
  { QStringLiteral( "Batch" ), { QStringLiteral( "batch" ), QStringLiteral( "bat" ), QStringLiteral( "cmd" ) }, QStringLiteral( "bat" ) },
  { QStringLiteral( "Go" ), { QStringLiteral( "go" ), QStringLiteral( "golang" ) }, QStringLiteral( "go" ) },
  { QStringLiteral( "Rust" ), { QStringLiteral( "rust" ), QStringLiteral( "rs" ) }, QStringLiteral( "rs" ) },
  { QStringLiteral( "Kotlin" ), { QStringLiteral( "kotlin" ), QStringLiteral( "kt" ) }, QStringLiteral( "kt" ) },
  { QStringLiteral( "Swift" ), { QStringLiteral( "swift" ) }, QStringLiteral( "swift" ) },
  { QStringLiteral( "PHP" ), { QStringLiteral( "php" ) }, QStringLiteral( "php" ) },
  { QStringLiteral( "Ruby" ), { QStringLiteral( "ruby" ), QStringLiteral( "rb" ) }, QStringLiteral( "rb" ) },
  { QStringLiteral( "Perl" ), { QStringLiteral( "perl" ), QStringLiteral( "pl" ) }, QStringLiteral( "pl" ) },
  { QStringLiteral( "YAML" ), { QStringLiteral( "yaml" ), QStringLiteral( "yml" ) }, QStringLiteral( "yaml" ) },
  { QStringLiteral( "INI" ), { QStringLiteral( "ini" ) }, QStringLiteral( "ini" ) },
  { QStringLiteral( "Markdown" ), { QStringLiteral( "markdown" ), QStringLiteral( "md" ) }, QStringLiteral( "md" ) },
  { QStringLiteral( "QML" ), { QStringLiteral( "qml" ) }, QStringLiteral( "qml" ) },
  { QStringLiteral( "CMake" ), { QStringLiteral( "cmake" ) }, QStringLiteral( "cmake" ) },
  { QStringLiteral( "Lua" ), { QStringLiteral( "lua" ) }, QStringLiteral( "lua" ) },
  { QStringLiteral( "Objective-C" ), { QStringLiteral( "objective-c" ), QStringLiteral( "objectivec" ), QStringLiteral( "objc" ), QStringLiteral( "m" ) }, QStringLiteral( "m" ) },
  { QStringLiteral( "Objective-C++" ), { QStringLiteral( "objective-c++" ), QStringLiteral( "objectivec++" ), QStringLiteral( "objc++" ), QStringLiteral( "mm" ) }, QStringLiteral( "mm" ) },
  { QStringLiteral( "Property list" ), { QStringLiteral( "property list" ), QStringLiteral( "plist" ) }, QStringLiteral( "plist" ) },
  { QStringLiteral( "Qt UI" ), { QStringLiteral( "qt ui" ), QStringLiteral( "ui" ), QStringLiteral( "qt designer" ) }, QStringLiteral( "ui" ) },
  { QStringLiteral( "qmake" ), { QStringLiteral( "qmake" ), QStringLiteral( "pro" ), QStringLiteral( "pri" ) }, QStringLiteral( "pro" ) },
  { QStringLiteral( "Qt resource" ), { QStringLiteral( "qt resource" ), QStringLiteral( "qrc" ) }, QStringLiteral( "qrc" ) },
  { QStringLiteral( "Qt Linguist" ), { QStringLiteral( "qt linguist" ), QStringLiteral( "linguist" ) }, QStringLiteral( "ts" ) },
  { QStringLiteral( "SVG" ), { QStringLiteral( "svg" ) }, QStringLiteral( "svg" ) },
  { QStringLiteral( "Gradle" ), { QStringLiteral( "gradle" ) }, QStringLiteral( "gradle" ) },
  { QStringLiteral( "WiX" ), { QStringLiteral( "wix" ), QStringLiteral( "wxs" ) }, QStringLiteral( "wxs" ) },
  { QStringLiteral( "Inno Setup" ), { QStringLiteral( "inno setup" ), QStringLiteral( "inno" ), QStringLiteral( "iss" ) }, QStringLiteral( "iss" ) },
  { QStringLiteral( "Windows resource" ), { QStringLiteral( "windows resource" ), QStringLiteral( "rc" ) }, QStringLiteral( "rc" ) },
  { QStringLiteral( "Desktop entry" ), { QStringLiteral( "desktop entry" ), QStringLiteral( "desktop" ) }, QStringLiteral( "desktop" ) },
  { QStringLiteral( "systemd" ), { QStringLiteral( "systemd" ), QStringLiteral( "service" ) }, QStringLiteral( "service" ) },
  { QStringLiteral( "Diff" ), { QStringLiteral( "diff" ), QStringLiteral( "patch" ) }, QStringLiteral( "diff" ) },
  { QStringLiteral( "Log" ), { QStringLiteral( "log" ) }, QStringLiteral( "log" ) },
};

/** The block's own format. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;
}

ChatTextFormat ChatTextFormat::code( const QString& language )
{
  ChatTextFormat format;
  format.kind = Kind::Code;
  format.language = cleanLanguage( language );
  return format;
}

QByteArray ChatTextFormat::toByteArray() const
{
  if( !isCode() )
    return QByteArray();

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << c_formatVersion << static_cast<quint8>( kind );
  WireString::writeId( stream, language );
  return bytes;
}

ChatTextFormat ChatTextFormat::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < 1 )
    return ChatTextFormat();

  quint8 kind_byte = 0;
  stream >> kind_byte;
  const QString language = WireString::readId( stream );
  if( stream.status() != QDataStream::Ok )
    return ChatTextFormat();

  ChatTextFormat format;
  if( kind_byte < static_cast<quint8>( Kind::NumKinds ) )
    format.kind = static_cast<Kind>( kind_byte );
  if( format.isCode() )
    format.language = cleanLanguage( language );

  if( ok != nullptr )
    *ok = true;
  return format;
}

QString ChatTextFormat::kindName( Kind kind )
{
  switch( kind )
  {
  case Kind::Text:
    return QStringLiteral( "text" );
  case Kind::Code:
    return QStringLiteral( "code" );
  case Kind::NumKinds:
    break;
  }
  return QStringLiteral( "text" );
}

std::optional<ChatTextFormat::Kind> ChatTextFormat::kindFromName( const QString& name )
{
  for( quint8 value = 0; value < static_cast<quint8>( Kind::NumKinds ); ++value )
  {
    if( name == kindName( static_cast<Kind>( value ) ) )
      return static_cast<Kind>( value );
  }
  return std::nullopt;
}

QString ChatTextFormat::cleanLanguage( const QString& language )
{
  return TextRules::cleanSingleLine( language, c_maxLanguageLength );
}

QStringList ChatTextFormat::knownLanguages()
{
  QStringList names;
  for( const KnownLanguage& known : c_knownLanguages )
    names.append( known.name );
  // By name, whatever the table's order: a long list is scanned alphabetically.
  std::sort( names.begin(), names.end(), []( const QString& a, const QString& b ) { return a.compare( b, Qt::CaseInsensitive ) < 0; } );
  return names;
}

QString ChatTextFormat::knownLanguageName( const QString& language )
{
  const QString name = language.trimmed().toLower();
  for( const KnownLanguage& known : c_knownLanguages )
  {
    if( known.names.contains( name ) )
      return known.name;
  }
  return QString();
}

QString ChatTextFormat::fileExtensionFor( const QString& language )
{
  const QString name = language.trimmed().toLower();
  for( const KnownLanguage& known : c_knownLanguages )
  {
    if( known.names.contains( name ) )
      return known.extension;
  }
  return QStringLiteral( "txt" );
}

QString ChatTextFormat::normalizedCode( const QString& text )
{
  QString normalized = text;
  normalized.replace( QStringLiteral( "\r\n" ), QStringLiteral( "\n" ) );
  normalized.replace( QLatin1Char( '\r' ), QLatin1Char( '\n' ) );
  return normalized;
}
