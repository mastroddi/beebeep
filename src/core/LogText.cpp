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


#include "LogText.h"

#include <QDir>
#include <QReadLocker>
#include <QReadWriteLock>
#include <QWriteLocker>

#include <algorithm>
#include <array>

namespace
{

/** True for what escaped() writes as an escape: C0, DEL, C1, the line and paragraph separators, the bidirectional controls. */
[[nodiscard]] bool isControl( char16_t unit ) noexcept
{
  return unit < 0x20 || ( unit >= 0x7F && unit <= 0x9F ) || unit == 0x061C || unit == 0x200E || unit == 0x200F || unit == 0x2028 || unit == 0x2029
    || ( unit >= 0x202A && unit <= 0x202E ) || ( unit >= 0x2066 && unit <= 0x2069 );
}

void appendEscaped( QString& out, char16_t unit )
{
  switch( unit )
  {
  case u'\n': out += QLatin1String( "\\n" ); return;
  case u'\r': out += QLatin1String( "\\r" ); return;
  case u'\t': out += QLatin1String( "\\t" ); return;
  default: break;
  }
  if( unit <= 0xFF )
    out += QStringLiteral( "\\x%1" ).arg( static_cast<uint>( unit ), 2, 16, QLatin1Char( '0' ) );
  else
    out += QStringLiteral( "\\u%1" ).arg( static_cast<uint>( unit ), 4, 16, QLatin1Char( '0' ) );
}

/** The longest extension a log keeps, in characters. */
constexpr qsizetype c_maxExtensionCharacters = 8;

/** How a path is compared with a root: the file systems of Windows and macOS ignore case by default. */
#if defined( Q_OS_WIN ) || defined( Q_OS_MACOS ) || defined( Q_OS_IOS )
constexpr Qt::CaseSensitivity c_pathCase = Qt::CaseInsensitive;
#else
constexpr Qt::CaseSensitivity c_pathCase = Qt::CaseSensitive;
#endif

/** The registered folders, read by every thread that logs. */
struct RegisteredFolders
{
  QReadWriteLock lock;
  QString data;
  QString downloads;
};

[[nodiscard]] RegisteredFolders& registeredFolders()
{
  static RegisteredFolders folders;
  return folders;
}

/** path with '/' for every separator and no trailing one (a root "/" or "C:/" stays): both forms of Windows read alike on every system. */
[[nodiscard]] QString normalized( const QString& path )
{
  QString out = path;
  out.replace( QLatin1Char( '\\' ), QLatin1Char( '/' ) );
  while( out.size() > 1 && out.endsWith( QLatin1Char( '/' ) ) && !out.endsWith( QLatin1String( ":/" ) ) )
    out.chop( 1 );
  return out;
}

/** The length of root when it holds path (path is root, or below it), 0 when it does not; both normalized(). */
[[nodiscard]] qsizetype rootLength( const QString& path, const QString& root )
{
  if( root.isEmpty() || !path.startsWith( root, c_pathCase ) )
    return 0;
  if( path.size() == root.size() || root.endsWith( QLatin1Char( '/' ) ) || path.at( root.size() ) == QLatin1Char( '/' ) )
    return root.size();
  return 0;
}

/** True for the characters an extension may keep: ASCII letters and digits. */
[[nodiscard]] bool isPlainExtension( QStringView extension ) noexcept
{
  return !extension.isEmpty() && extension.size() <= c_maxExtensionCharacters
    && std::all_of( extension.cbegin(), extension.cend(), []( QChar ch ) { return ch.unicode() < 0x80 && ch.isLetterOrNumber(); } );
}

/**
 * @brief The addresses that carry a person's data, each by its beginning: the one list of them.
 *
 * **Deliberately not the other image providers**: an attachment's and an
 * archive's address is a hash, a screenshot's is a token or a message's id,
 * a Mini App's is its id and version. Nor `file://`: QML is handed none,
 * and in the log it names a program's file, its home folder hidden already.
 */
constexpr std::array c_personalAddresses{
  QLatin1StringView( "image://localpicture/" ), // the path of a picture on this device
  QLatin1StringView( "image://useravatar/" ),   // a person's name
  QLatin1StringView( "content://" )             // Android's address of a chosen document, often with its name
};

/** The text of LogText::addressesHidden(): a QString, or a log's line as its UTF-8 bytes. */
template<typename Text>
[[nodiscard]] Text withoutPersonalAddresses( const Text& text )
{
  if( text.indexOf( QLatin1StringView( "://" ) ) < 0 )
    return text; // nearly every line
  Text out = text;
  qsizetype from = 0;
  for( ;; )
  {
    qsizetype cut_at = -1;
    for( const QLatin1StringView address : c_personalAddresses )
    {
      const qsizetype at = out.indexOf( address, from );
      if( at >= 0 && ( cut_at < 0 || at + address.size() < cut_at ) )
        cut_at = at + address.size();
    }
    if( cut_at < 0 )
      return out;
    qsizetype line_end = out.indexOf( '\n', cut_at );
    if( line_end < 0 )
      line_end = out.size();
    else if( line_end > cut_at && out.at( line_end - 1 ) == '\r' )
      --line_end;
    if( line_end > cut_at )
      out.replace( cut_at, line_end - cut_at, "<hidden>" );
    from = cut_at;
  }
}

} // anonymous namespace

QString LogText::escaped( const QString& text )
{
  // The common case, a line with nothing to escape, costs one pass and no copy.
  if( std::none_of( text.cbegin(), text.cend(), []( QChar ch ) { return isControl( ch.unicode() ); } ) )
    return text;
  QString out;
  out.reserve( text.size() + 8 );
  for( const QChar ch : text )
  {
    if( isControl( ch.unicode() ) )
      appendEscaped( out, ch.unicode() );
    else
      out += ch;
  }
  return out;
}

QString LogText::quoted( const QString& text )
{
  const bool is_cut = text.size() > c_maxQuotedCharacters;
  QStringView kept( text );
  if( is_cut )
  {
    kept = kept.left( c_maxQuotedCharacters );
    if( kept.back().isHighSurrogate() )
      kept.chop( 1 ); // never half a character
  }
  QString out;
  out.reserve( kept.size() + 2 );
  out += QLatin1Char( '"' );
  for( const QChar ch : kept )
  {
    if( ch == QLatin1Char( '"' ) || ch == QLatin1Char( '\\' ) )
      out += QLatin1Char( '\\' );
    if( isControl( ch.unicode() ) )
      appendEscaped( out, ch.unicode() );
    else
      out += ch;
  }
  out += QLatin1Char( '"' );
  if( is_cut )
    out += QStringLiteral( "... (%1 characters)" ).arg( text.size() );
  return out;
}

void LogText::setFolder( Folder folder, const QString& folder_path )
{
  RegisteredFolders& folders = registeredFolders();
  const QWriteLocker locker( &folders.lock );
  ( folder == Folder::Data ? folders.data : folders.downloads ) = folder_path.isEmpty() ? QString() : normalized( folder_path );
}

QString LogText::extension( const QString& file_name )
{
  const QString name = normalized( file_name ).section( QLatin1Char( '/' ), -1 );
  const qsizetype dot = name.lastIndexOf( QLatin1Char( '.' ) );
  if( dot < 0 || dot == name.size() - 1 )
    return QStringLiteral( "no extension" );
  const QStringView extension = QStringView( name ).mid( dot + 1 );
  if( !isPlainExtension( extension ) )
    return QStringLiteral( ".?" );
  return QLatin1Char( '.' ) + extension.toString().toLower();
}

QString LogText::file( const QUuid& transfer_id, const QString& file_name, qint64 size )
{
  const QString id = transfer_id.isNull() ? QStringLiteral( "-" ) : transfer_id.toString( QUuid::WithoutBraces ).left( 8 );
  QString out = QStringLiteral( "file %1 (%2" ).arg( id, extension( file_name ) );
  if( size >= 0 )
    out += QStringLiteral( ", %1 bytes" ).arg( size );
  out += QLatin1Char( ')' );
  return out;
}

QString LogText::path( const QString& file_path )
{
  if( file_path.isEmpty() )
    return QStringLiteral( "<none>" );
  const QString path = normalized( file_path );
  QString kind = QStringLiteral( "<elsewhere>" );
  qsizetype longest = 0;
  const auto consider = [&]( const QString& root, const char* root_kind )
  {
    const qsizetype length = rootLength( path, root );
    if( length > longest )
    {
      longest = length;
      kind = QLatin1String( root_kind );
    }
  };
  consider( normalized( QDir::homePath() ), "<home>" );
  consider( normalized( QDir::tempPath() ), "<temp>" );
  {
    RegisteredFolders& folders = registeredFolders();
    const QReadLocker locker( &folders.lock );
    consider( folders.data, "<data>" );
    consider( folders.downloads, "<downloads>" );
  }
  if( longest > 0 && longest == path.size() )
    return kind;
  const QString ext = extension( path );
  return kind + QStringLiteral( "/*" ) + ( ext.startsWith( QLatin1Char( '.' ) ) ? ext : QString() );
}

QString LogText::ownPath( const QString& file_path )
{
  const QString path = normalized( file_path );
  const qsizetype length = rootLength( path, normalized( QDir::homePath() ) );
  if( length == 0 )
    return file_path;
  return QStringLiteral( "<home>" ) + path.mid( length );
}

QString LogText::homeHidden( const QString& text )
{
  static const QString home = normalized( QDir::homePath() );
  // Three forms of one folder: as Qt writes it ('/'), as Windows writes it
  // ('\\'), and as QDebug writes a QString streamed without qPrintable() --
  // quoted, each backslash doubled. A line that forgot ownPath() may well
  // have forgotten qPrintable() too.
  static const QString native_home = QString( home ).replace( QLatin1Char( '/' ), QLatin1Char( '\\' ) );
  static const QString doubled_home = QString( home ).replace( QLatin1Char( '/' ), QStringLiteral( "\\\\" ) );
  if( home.size() < 3 || home.endsWith( QLatin1Char( '/' ) ) )
    return text; // "/", "C:/": hiding it would hide every path
  QString out = text;
  for( const QString& form : { home, native_home, doubled_home } )
  {
    qsizetype from = 0;
    while( ( from = out.indexOf( form, from, c_pathCase ) ) >= 0 )
    {
      const qsizetype end = from + form.size();
      const bool is_whole = end == out.size() || !( out.at( end ).isLetterOrNumber() || out.at( end ) == QLatin1Char( '_' ) || out.at( end ) == QLatin1Char( '-' ) || out.at( end ) == QLatin1Char( '.' ) );
      if( is_whole )
      {
        out.replace( from, form.size(), QStringLiteral( "<home>" ) );
        from += 6;
      }
      else
        from = end;
    }
  }
  return out;
}

QString LogText::addressesHidden( const QString& text )
{
  return withoutPersonalAddresses( text );
}

QByteArray LogText::addressesHidden( const QByteArray& line )
{
  return withoutPersonalAddresses( line );
}
