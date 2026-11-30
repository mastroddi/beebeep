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

#include "LegacyChatHtmlCleaner.h"
#include "ChatArchiveLink.h"
#include "ChatArchiveMarkup.h"

#include <QDir>
#include <QHash>
#include <QRegularExpression>
#include <QTime>

namespace
{

/** Tags kept as they are, with no attribute. */
const QStringList c_plainTags = { QStringLiteral( "b" ), QStringLiteral( "i" ), QStringLiteral( "u" ), QStringLiteral( "s" ),
                                  QStringLiteral( "code" ), QStringLiteral( "pre" ), QStringLiteral( "sub" ), QStringLiteral( "sup" ),
                                  QStringLiteral( "center" ) };

/** Tags dropped together with everything inside them. */
const QStringList c_droppedWithContentTags = { QStringLiteral( "script" ), QStringLiteral( "style" ), QStringLiteral( "head" ),
                                               QStringLiteral( "title" ), QStringLiteral( "iframe" ), QStringLiteral( "object" ),
                                               QStringLiteral( "embed" ), QStringLiteral( "svg" ), QStringLiteral( "math" ),
                                               QStringLiteral( "template" ), QStringLiteral( "textarea" ) };

const QStringList c_alignments = { QStringLiteral( "left" ), QStringLiteral( "right" ), QStringLiteral( "center" ), QStringLiteral( "justify" ) };

const QStringList c_externalSchemes = { QStringLiteral( "http" ), QStringLiteral( "https" ), QStringLiteral( "mailto" ), QStringLiteral( "ftp" ) };

/** The colour names the old client could have written (its important mark is "red"), as #rrggbb. */
const QHash<QString, QString> c_namedColors = {
  { QStringLiteral( "red" ), QStringLiteral( "ff0000" ) },    { QStringLiteral( "green" ), QStringLiteral( "008000" ) },
  { QStringLiteral( "blue" ), QStringLiteral( "0000ff" ) },   { QStringLiteral( "black" ), QStringLiteral( "000000" ) },
  { QStringLiteral( "white" ), QStringLiteral( "ffffff" ) },  { QStringLiteral( "gray" ), QStringLiteral( "808080" ) },
  { QStringLiteral( "grey" ), QStringLiteral( "808080" ) },   { QStringLiteral( "yellow" ), QStringLiteral( "ffff00" ) },
  { QStringLiteral( "orange" ), QStringLiteral( "ffa500" ) }, { QStringLiteral( "purple" ), QStringLiteral( "800080" ) },
  { QStringLiteral( "maroon" ), QStringLiteral( "800000" ) }, { QStringLiteral( "navy" ), QStringLiteral( "000080" ) },
  { QStringLiteral( "teal" ), QStringLiteral( "008080" ) },   { QStringLiteral( "olive" ), QStringLiteral( "808000" ) },
  { QStringLiteral( "fuchsia" ), QStringLiteral( "ff00ff" ) },{ QStringLiteral( "aqua" ), QStringLiteral( "00ffff" ) },
  { QStringLiteral( "lime" ), QStringLiteral( "00ff00" ) },   { QStringLiteral( "silver" ), QStringLiteral( "c0c0c0" ) } };

/** The old program's own pictures that have an icon of ours: the base name of `:/images/<name>.png` -> our icon. */
const QHash<QString, QString> c_oldIconToOurs = { { QStringLiteral( "upload" ), QStringLiteral( "arrow-up" ) },
                                                  { QStringLiteral( "download" ), QStringLiteral( "arrow-down" ) },
                                                  { QStringLiteral( "voice-message" ), QStringLiteral( "mic" ) } };

constexpr QLatin1StringView c_oldImagesPrefix( ":/images/" );
constexpr QLatin1StringView c_oldEmojisPrefix( ":/emojis/" );
constexpr QLatin1StringView c_oldEmoticonsPrefix( ":/emoticons/" );
constexpr int c_iconSize = 16;

/** An entry starts with "(" + an optional date + a time + an optional am/pm + ")", after an optional important mark "!!". */
const QRegularExpression c_datedStartPattern(
  QStringLiteral( "^\\s*(?:!!\\s*)?\\(([^()]{0,60}?)(\\d{1,2}):(\\d{2}):(\\d{2})\\s*([AaPp]\\.?\\s?[Mm]\\.?)?\\s*\\)" ) );

const QRegularExpression c_tagPattern( QStringLiteral( "<[^>]*>" ) );
const QRegularExpression c_breakPattern( QStringLiteral( "<br\\s*/?>" ), QRegularExpression::CaseInsensitiveOption );

/** @return The visible text of a piece of old HTML, enough to find its date: tags removed, the spaces the old client wrote as entities restored. */
QString visibleText( const QString& html )
{
  QString text = html;
  text.remove( c_tagPattern );
  text.replace( QLatin1StringView( "&nbsp;" ), QLatin1StringView( " " ) );
  return text;
}

/** @return The attributes of a tag's inside (after its name), lower-case names -> values with their quotes removed. */
QHash<QString, QString> parseAttributes( const QString& inside )
{
  QHash<QString, QString> attributes;
  qsizetype i = 0;
  const qsizetype n = inside.size();
  while( i < n )
  {
    while( i < n && ( inside.at( i ).isSpace() || inside.at( i ) == QLatin1Char( '/' ) ) )
      ++i;
    const qsizetype name_start = i;
    while( i < n && !inside.at( i ).isSpace() && inside.at( i ) != QLatin1Char( '=' ) && inside.at( i ) != QLatin1Char( '/' ) )
      ++i;
    const QString name = inside.mid( name_start, i - name_start ).toLower();
    while( i < n && inside.at( i ).isSpace() )
      ++i;
    QString value;
    if( i < n && inside.at( i ) == QLatin1Char( '=' ) )
    {
      ++i;
      while( i < n && inside.at( i ).isSpace() )
        ++i;
      if( i < n && ( inside.at( i ) == QLatin1Char( '"' ) || inside.at( i ) == QLatin1Char( '\'' ) ) )
      {
        const QChar quote = inside.at( i );
        const qsizetype value_start = ++i;
        while( i < n && inside.at( i ) != quote )
          ++i;
        value = inside.mid( value_start, i - value_start );
        if( i < n )
          ++i;
      }
      else
      {
        const qsizetype value_start = i;
        while( i < n && !inside.at( i ).isSpace() )
          ++i;
        value = inside.mid( value_start, i - value_start );
        // "src=x.png/" before "/>" with no space: the slash closes the tag.
        if( i >= n && value.endsWith( QLatin1Char( '/' ) ) )
          value.chop( 1 );
      }
    }
    if( !name.isEmpty() && !attributes.contains( name ) )
      attributes.insert( name, value );
  }
  return attributes;
}

/** @return value ready to sit between double quotes: no quote, no angle bracket, no brace of a placeholder. */
QString attributeValue( const QString& value )
{
  QString escaped = value;
  escaped.replace( QLatin1Char( '"' ), QLatin1StringView( "&quot;" ) );
  escaped.replace( QLatin1Char( '<' ), QLatin1StringView( "&lt;" ) );
  escaped.replace( QLatin1Char( '>' ), QLatin1StringView( "&gt;" ) );
  escaped.replace( QLatin1Char( '{' ), QLatin1StringView( "%7B" ) );
  escaped.replace( QLatin1Char( '}' ), QLatin1StringView( "%7D" ) );
  return escaped;
}

/** @return The six hex digits of a colour the old client wrote (#rgb, #rrggbb or a name), lower case; empty when it is none of those. */
QString colorHex( const QString& raw_color )
{
  QString color = raw_color.trimmed().toLower();
  if( c_namedColors.contains( color ) )
    return c_namedColors.value( color );
  static const QRegularExpression hex_pattern( QStringLiteral( "^#?([0-9a-f]{3}|[0-9a-f]{6})$" ) );
  const QRegularExpressionMatch match = hex_pattern.match( color );
  if( !match.hasMatch() )
    return QString();
  QString hex = match.captured( 1 );
  if( hex.size() == 3 )
    hex = QString( hex.at( 0 ) ) + hex.at( 0 ) + hex.at( 1 ) + hex.at( 1 ) + hex.at( 2 ) + hex.at( 2 );
  return hex;
}

/** @return The archive form of a link, or empty when it is not one the archive keeps. */
QString cleanHref( const QString& raw_href, const QHash<QString, QByteArray>& copied_media )
{
  const QString href = raw_href.trimmed();
  switch( ChatArchiveLink::classify( href ) )
  {
  case ChatArchiveLink::Kind::MissingVoice:
  {
    const QByteArray hash = copied_media.value( ChatArchiveLink::localPath( href ) );
    return hash.isEmpty() ? href : ChatArchiveLink::voiceLink( hash );
  }
  case ChatArchiveLink::Kind::NetworkPath:
  {
    // A 5.x data folder on a share wrote its recordings' links there: one the import copied is played from the archive.
    const QByteArray hash = href.startsWith( QLatin1StringView( "beevoicemessage:" ), Qt::CaseInsensitive ) ? copied_media.value( ChatArchiveLink::localPath( href ) ) : QByteArray();
    return hash.isEmpty() ? href : ChatArchiveLink::voiceLink( hash ); // kept: the viewer asks before it touches another computer
  }
  case ChatArchiveLink::Kind::External:
  case ChatArchiveLink::Kind::LocalFile:
  case ChatArchiveLink::Kind::Folder:
    return href;
  case ChatArchiveLink::Kind::Voice: // only the import writes these: one already in the old text is not ours
  case ChatArchiveLink::Kind::None:
    break;
  }
  return QString();
}

/** @return What an old `<img>` becomes: our icon, a text, an archived thumbnail, or nothing. */
QString cleanImage( const QHash<QString, QString>& attributes, const QHash<QString, QByteArray>& copied_media )
{
  const QString source = attributes.value( QStringLiteral( "src" ) ).trimmed();
  if( source.startsWith( c_oldImagesPrefix ) )
  {
    QString name = source.mid( c_oldImagesPrefix.size() );
    name = name.left( name.lastIndexOf( QLatin1Char( '.' ) ) );
    const QString icon = c_oldIconToOurs.value( name );
    if( !icon.isEmpty() )
      return QStringLiteral( "<img src=\"%1%2/%3\" width=\"%4\" height=\"%4\">" )
        .arg( ChatArchiveMarkup::c_iconUrlPrefix, icon, ChatArchiveMarkup::c_iconColor )
        .arg( c_iconSize );
    const QString alt = attributes.value( QStringLiteral( "alt" ) ).trimmed();
    return alt.toHtmlEscaped().replace( QLatin1Char( '{' ), QLatin1StringView( "&#123;" ) );
  }
  if( source.startsWith( c_oldEmojisPrefix ) || source.startsWith( c_oldEmoticonsPrefix ) )
    return LegacyChatHtmlCleaner::emoticonText( source );

  const ChatArchiveLink::Kind kind = ChatArchiveLink::classify( source );
  if( kind != ChatArchiveLink::Kind::LocalFile && kind != ChatArchiveLink::Kind::NetworkPath )
    return QString(); // a remote picture, data: or anything else never loads from an archive
  // A thumbnail is shown only as the import copied it (from the old data folder, a share's too): never read from where it was.
  const QByteArray hash = copied_media.value( ChatArchiveLink::localPath( source ) );
  if( hash.isEmpty() )
    return QString();
  return QStringLiteral( "<img src=\"%1%2\" height=\"%3\">" )
    .arg( ChatArchiveMarkup::c_imageUrlPrefix, QString::fromLatin1( hash.toHex() ), ChatArchiveMarkup::c_thumbnailHeight );
}

/**
 * @brief Gives a centred block holding only pictures (and their links) a no-break space on each side.
 *
 * **A Qt quirk, worked around**: in a Qt Quick `Text` in rich text a
 * block's alignment centres text, and a picture beside text, but not a
 * block holding only a picture; with a no-break space each side it centres.
 * A zero-width space does not do it.
 */
QString centreLonePictures( const QString& html )
{
  static const QRegularExpression centred_block(
    QStringLiteral( "(<(div|p) align=\"center\">|<(center)>)((?:\\s|<a href=\"[^\"]*\">|<a>|</a>|<img [^>]*>)*)(</(?:\\2|\\3)>)" ) );
  QString result;
  qsizetype last = 0;
  QRegularExpressionMatchIterator it = centred_block.globalMatch( html );
  while( it.hasNext() )
  {
    const QRegularExpressionMatch match = it.next();
    QString content = match.captured( 4 ).trimmed();
    if( !content.contains( QLatin1StringView( "<img " ) ) )
      continue;
    result += html.mid( last, match.capturedStart() - last );
    result += match.captured( 1 ) + QLatin1StringView( "&nbsp;" ) + content + QLatin1StringView( "&nbsp;" ) + match.captured( 5 );
    last = match.capturedEnd();
  }
  result += html.mid( last );
  return result;
}

} // namespace

QStringList LegacyChatHtmlCleaner::splitEntries( const QString& text )
{
  QStringList entries;
  bool dated_seen = false;
  const QStringList pieces = text.split( c_breakPattern );
  for( const QString& piece : pieces )
  {
    const bool is_start = startsEntry( piece );
    if( is_start )
      dated_seen = true;
    if( piece.trimmed().isEmpty() )
    {
      // An empty line inside a message stays; between entries it goes.
      if( dated_seen && !entries.isEmpty() )
        entries.last() += QLatin1StringView( "<br>" );
      continue;
    }
    if( is_start || !dated_seen || entries.isEmpty() )
      entries.append( piece );
    else
      entries.last() += QLatin1StringView( "<br>" ) + piece;
  }

  for( QString& entry : entries )
  {
    while( entry.endsWith( QLatin1StringView( "<br>" ) ) )
      entry.chop( 4 );
  }
  return entries;
}

bool LegacyChatHtmlCleaner::startsEntry( const QString& piece )
{
  return c_datedStartPattern.match( visibleText( piece ) ).hasMatch();
}

QDateTime LegacyChatHtmlCleaner::entryTime( const QString& raw_entry )
{
  const QRegularExpressionMatch match = c_datedStartPattern.match( visibleText( raw_entry ) );
  if( !match.hasMatch() )
    return QDateTime();

  // The date's numbers in the order written: year first when it has four
  // digits there, day first otherwise (no translation put the month first).
  static const QRegularExpression number_pattern( QStringLiteral( "\\d+" ) );
  QStringList numbers;
  QRegularExpressionMatchIterator it = number_pattern.globalMatch( match.captured( 1 ) );
  while( it.hasNext() )
    numbers.append( it.next().captured( 0 ) );
  if( numbers.size() < 3 )
    return QDateTime();

  QDate date;
  if( numbers.at( 0 ).size() == 4 )
    date = QDate( numbers.at( 0 ).toInt(), numbers.at( 1 ).toInt(), numbers.at( 2 ).toInt() );
  else if( numbers.at( 2 ).size() == 4 )
    date = QDate( numbers.at( 2 ).toInt(), numbers.at( 1 ).toInt(), numbers.at( 0 ).toInt() );

  int hour = match.captured( 2 ).toInt();
  const QString am_pm = match.captured( 5 ).toLower();
  if( !am_pm.isEmpty() )
  {
    const bool pm = am_pm.startsWith( QLatin1Char( 'p' ) );
    if( hour == 12 )
      hour = pm ? 12 : 0;
    else if( pm )
      hour += 12;
  }
  const QTime time( hour, match.captured( 3 ).toInt(), match.captured( 4 ).toInt() );
  if( !date.isValid() || !time.isValid() )
    return QDateTime();
  return QDateTime( date, time );
}

QString LegacyChatHtmlCleaner::systemColor( const QString& text )
{
  static const QRegularExpression dated_font( QStringLiteral( "<font color=[\"']?([#0-9A-Za-z]+)[\"']?>\\s*\\(" ), QRegularExpression::CaseInsensitiveOption );
  const QRegularExpressionMatch match = dated_font.match( text );
  return match.hasMatch() ? match.captured( 1 ) : QString( c_defaultSystemColor );
}

QStringList LegacyChatHtmlCleaner::referencedLocalFiles( const QString& raw_entry )
{
  QStringList paths;
  static const QRegularExpression image_source( QStringLiteral( "<img\\s[^>]*src\\s*=\\s*(\"[^\"]*\"|'[^']*'|[^\\s>]+)" ), QRegularExpression::CaseInsensitiveOption );
  static const QRegularExpression voice_link( QStringLiteral( "href\\s*=\\s*[\"']?(beevoicemessage:[^\"'>]+)" ), QRegularExpression::CaseInsensitiveOption );

  QRegularExpressionMatchIterator images = image_source.globalMatch( raw_entry );
  while( images.hasNext() )
  {
    QString source = images.next().captured( 1 );
    if( source.startsWith( QLatin1Char( '"' ) ) || source.startsWith( QLatin1Char( '\'' ) ) )
      source = source.mid( 1, source.size() - 2 );
    // A share's path too: the import reads only inside the old data folder, which may be on a share.
    const ChatArchiveLink::Kind kind = ChatArchiveLink::classify( source );
    if( kind != ChatArchiveLink::Kind::LocalFile && kind != ChatArchiveLink::Kind::NetworkPath )
      continue;
    const QString path = ChatArchiveLink::localPath( source );
    if( !path.isEmpty() && !paths.contains( path ) )
      paths.append( path );
  }

  QRegularExpressionMatchIterator voices = voice_link.globalMatch( raw_entry );
  while( voices.hasNext() )
  {
    const QString path = ChatArchiveLink::localPath( voices.next().captured( 1 ) );
    if( !path.isEmpty() && !paths.contains( path ) )
      paths.append( path );
  }
  return paths;
}

QString LegacyChatHtmlCleaner::clean( const QString& raw_entry, const QHash<QString, QByteArray>& copied_media, const QString& system_color )
{
  const QString system_hex = colorHex( system_color );
  QString out;
  QStringList open_tags;

  auto close_up_to = [ &out, &open_tags ]( const QString& name )
  {
    if( !open_tags.contains( name ) )
      return; // a stray close: the old text never opened it here
    while( !open_tags.isEmpty() )
    {
      const QString top = open_tags.takeLast();
      out += QLatin1StringView( "</" ) + top + QLatin1Char( '>' );
      if( top == name )
        break;
    }
  };

  const qsizetype n = raw_entry.size();
  qsizetype i = 0;
  while( i < n )
  {
    const QChar c = raw_entry.at( i );
    if( c == QLatin1Char( '<' ) )
    {
      if( raw_entry.mid( i, 4 ) == QLatin1StringView( "<!--" ) )
      {
        const qsizetype end = raw_entry.indexOf( QLatin1StringView( "-->" ), i + 4 );
        i = end < 0 ? n : end + 3;
        continue;
      }
      const QChar next = i + 1 < n ? raw_entry.at( i + 1 ) : QChar();
      if( !next.isLetter() && next != QLatin1Char( '/' ) && next != QLatin1Char( '!' ) )
      {
        out += QLatin1StringView( "&lt;" );
        ++i;
        continue;
      }

      // The tag's end, skipping a '>' inside a quoted value.
      qsizetype end = i + 1;
      QChar quote;
      while( end < n )
      {
        const QChar e = raw_entry.at( end );
        if( !quote.isNull() )
        {
          if( e == quote )
            quote = QChar();
        }
        else if( e == QLatin1Char( '"' ) || e == QLatin1Char( '\'' ) )
          quote = e;
        else if( e == QLatin1Char( '>' ) )
          break;
        ++end;
      }
      if( end >= n )
      {
        // An unfinished tag: what is left is text.
        out += QLatin1StringView( "&lt;" );
        ++i;
        continue;
      }

      QString inside = raw_entry.mid( i + 1, end - i - 1 );
      i = end + 1;
      if( inside.startsWith( QLatin1Char( '!' ) ) )
        continue; // a doctype or similar
      const bool closing = inside.startsWith( QLatin1Char( '/' ) );
      if( closing )
        inside.remove( 0, 1 );
      qsizetype name_end = 0;
      while( name_end < inside.size() && ( inside.at( name_end ).isLetterOrNumber() ) )
        ++name_end;
      const QString name = inside.left( name_end ).toLower();
      const QString rest = inside.mid( name_end );
      const bool self_closing = rest.trimmed().endsWith( QLatin1Char( '/' ) );

      if( c_droppedWithContentTags.contains( name ) )
      {
        if( !closing && !self_closing )
        {
          static const QRegularExpression any_close( QStringLiteral( "</\\s*([A-Za-z0-9]+)\\s*>" ) );
          QRegularExpressionMatchIterator closes = any_close.globalMatch( raw_entry, i );
          qsizetype after = n;
          while( closes.hasNext() )
          {
            const QRegularExpressionMatch close_match = closes.next();
            if( close_match.captured( 1 ).toLower() == name )
            {
              after = close_match.capturedEnd();
              break;
            }
          }
          i = after;
        }
        continue;
      }

      if( name == QLatin1StringView( "br" ) )
      {
        if( !closing )
          out += QLatin1StringView( "<br>" );
        continue;
      }
      if( name == QLatin1StringView( "img" ) )
      {
        if( !closing )
          out += cleanImage( parseAttributes( rest ), copied_media );
        continue;
      }

      if( closing )
      {
        close_up_to( name );
        continue;
      }

      QString opened;
      if( c_plainTags.contains( name ) )
        opened = QLatin1Char( '<' ) + name + QLatin1Char( '>' );
      else if( name == QLatin1StringView( "font" ) )
      {
        const QString hex = colorHex( parseAttributes( rest ).value( QStringLiteral( "color" ) ) );
        if( hex.isEmpty() )
          opened = QStringLiteral( "<font>" );
        else if( hex == system_hex )
          opened = QStringLiteral( "<font color=\"%1\">" ).arg( ChatArchiveMarkup::c_metaColor );
        else
          opened = QStringLiteral( "<font color=\"%1%2%3\">" ).arg( ChatArchiveMarkup::c_colorPrefix, hex, ChatArchiveMarkup::c_colorSuffix );
      }
      else if( name == QLatin1StringView( "div" ) || name == QLatin1StringView( "p" ) )
      {
        const QString align = parseAttributes( rest ).value( QStringLiteral( "align" ) ).trimmed().toLower();
        opened = c_alignments.contains( align ) ? QStringLiteral( "<%1 align=\"%2\">" ).arg( name, align ) : QLatin1Char( '<' ) + name + QLatin1Char( '>' );
      }
      else if( name == QLatin1StringView( "a" ) )
      {
        const QString href = cleanHref( parseAttributes( rest ).value( QStringLiteral( "href" ) ), copied_media );
        opened = href.isEmpty() ? QStringLiteral( "<a>" ) : QStringLiteral( "<a href=\"%1\">" ).arg( attributeValue( href ) );
      }
      else
        continue; // any other tag goes, its text stays

      if( self_closing )
        continue; // <b/> holds nothing
      out += opened;
      open_tags.append( name );
      continue;
    }

    if( c == QLatin1Char( '{' ) )
      out += QLatin1StringView( "&#123;" );
    else if( c == QLatin1Char( '>' ) )
      out += QLatin1StringView( "&gt;" );
    else
      out += c;
    ++i;
  }

  while( !open_tags.isEmpty() )
    out += QLatin1StringView( "</" ) + open_tags.takeLast() + QLatin1Char( '>' );

  return centreLonePictures( out );
}

QString LegacyChatHtmlCleaner::emoticonText( const QString& image_source )
{
  QString name = image_source.mid( image_source.lastIndexOf( QLatin1Char( '/' ) ) + 1 );
  const qsizetype dot = name.lastIndexOf( QLatin1Char( '.' ) );
  if( dot > 0 )
    name.truncate( dot );
  static const QRegularExpression separator( QStringLiteral( "[-_]" ) );
  const QStringList parts = name.split( separator );
  QList<char32_t> code_points;
  for( const QString& part : parts )
  {
    bool ok = false;
    const uint value = part.toUInt( &ok, 16 );
    if( !ok || part.size() > 6 || value == 0 || value > 0x10FFFF || ( value >= 0xD800 && value <= 0xDFFF ) )
      return QString();
    code_points.append( static_cast<char32_t>( value ) );
  }
  return code_points.isEmpty() ? QString() : QString::fromUcs4( code_points.constData(), code_points.size() );
}
