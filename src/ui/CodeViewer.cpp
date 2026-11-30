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


#include "CodeViewer.h"
#include "ChatTextFormat.h"
#include "ChatTextSearch.h"
#include "Log.h"
#include "LogText.h"
#include "TextRules.h"

#include <QSaveFile>
#include <QSettings>

#include <algorithm>

namespace
{
const QString c_fontStepKey = QStringLiteral( "Chat/CodeViewerFontStep" );
const QString c_codeAsFileThresholdKey = QStringLiteral( "Chat/CodeAsFileThreshold" );
const QString c_recentLanguagesKey = QStringLiteral( "Chat/CodeRecentLanguages" );
/** The viewer's text from four points smaller than the body's to eight larger: small enough for a wide file, large enough to show it. */
constexpr int c_minFontStep = -4;
constexpr int c_maxFontStep = 8;
}

CodeViewer::CodeViewer( QSettings* settings, QObject* parent )
  : QObject( parent ),
    mp_settings( settings ),
    m_fontStep( 0 ),
    m_codeAsFileThreshold( c_defaultCodeAsFileThreshold )
{
  setObjectName( QStringLiteral( "CodeViewer" ) );
  if( mp_settings == nullptr )
    return;
  m_fontStep = std::clamp( mp_settings->value( c_fontStepKey, 0 ).toInt(), c_minFontStep, c_maxFontStep );
  bool ok = false;
  const int threshold = mp_settings->value( c_codeAsFileThresholdKey ).toInt( &ok );
  if( ok )
    m_codeAsFileThreshold = std::clamp( threshold, 1, TextRules::c_maxChatTextLength );
  // A hand-edited file may hold anything: only names of the list, once each, at most the few kept.
  for( const QString& stored : mp_settings->value( c_recentLanguagesKey ).toStringList() )
  {
    const QString name = ChatTextFormat::knownLanguageName( stored );
    if( !name.isEmpty() && !m_recentLanguages.contains( name ) && m_recentLanguages.size() < c_maxRecentLanguages )
      m_recentLanguages.append( name );
  }
}

int CodeViewer::minimumQueryLength() noexcept
{
  return static_cast<int>( ChatTextSearch::c_minimumLength );
}

void CodeViewer::setFontStep( int step )
{
  const int clamped = std::clamp( step, c_minFontStep, c_maxFontStep );
  if( clamped == m_fontStep )
    return;
  m_fontStep = clamped;
  if( mp_settings != nullptr )
    mp_settings->setValue( c_fontStepKey, m_fontStep );
  emit fontStepChanged();
}

int CodeViewer::minFontStep() noexcept
{
  return c_minFontStep;
}

int CodeViewer::maxFontStep() noexcept
{
  return c_maxFontStep;
}

int CodeViewer::languageMaxLength() noexcept
{
  return ChatTextFormat::c_maxLanguageLength;
}

QStringList CodeViewer::knownLanguages()
{
  return ChatTextFormat::knownLanguages();
}

void CodeViewer::noteLanguageUsed( const QString& language )
{
  const QString name = ChatTextFormat::knownLanguageName( language );
  if( name.isEmpty() || ( !m_recentLanguages.isEmpty() && m_recentLanguages.first() == name ) )
    return;
  m_recentLanguages.removeAll( name );
  m_recentLanguages.prepend( name );
  while( m_recentLanguages.size() > c_maxRecentLanguages )
    m_recentLanguages.removeLast();
  if( mp_settings )
    mp_settings->setValue( c_recentLanguagesKey, m_recentLanguages );
  emit recentLanguagesChanged();
}

int CodeViewer::matchCount( const QString& code, const QString& query ) const
{
  const ChatTextSearch search( query );
  if( !search.isValid() )
    return 0;

  // Line by line, as the viewer draws and tints them: a match never spans a line break there.
  qsizetype count = 0;
  for( const QStringView line : QStringView( code ).split( QLatin1Char( '\n' ) ) )
    count += search.ranges( line ).size();
  return static_cast<int>( count );
}

QString CodeViewer::richLine( const QString& line, const QString& query, const QColor& match_color ) const
{
  const ChatTextSearch search( query );
  const QList<ChatTextSearch::Range> ranges = search.isValid() ? search.ranges( line ) : QList<ChatTextSearch::Range>();

  // A tab drawn as four spaces, as the plain line draws it: a Text has no tab stop.
  const auto escaped = []( const QString& piece ) { return QString( piece ).replace( QLatin1Char( '\t' ), QStringLiteral( "    " ) ).toHtmlEscaped(); };
  QString html = QStringLiteral( "<span style=\"white-space:pre\">" );
  qsizetype last = 0;
  for( const ChatTextSearch::Range& range : ranges )
  {
    html += escaped( line.mid( last, range.first - last ) );
    html += QStringLiteral( "<span style=\"background-color:%1\">" ).arg( match_color.name() );
    html += escaped( line.mid( range.first, range.second ) );
    html += QStringLiteral( "</span>" );
    last = range.first + range.second;
  }
  html += escaped( line.mid( last ) );
  html += QStringLiteral( "</span>" );
  return html;
}

QString CodeViewer::fileNameFor( const QString& language ) const
{
  return QStringLiteral( "snippet." ) + ChatTextFormat::fileExtensionFor( language );
}

bool CodeViewer::saveTo( const QUrl& file_url, const QString& code )
{
  const QString path = file_url.isLocalFile() ? file_url.toLocalFile() : file_url.toString();
  if( path.isEmpty() )
    return false;

  QSaveFile file( path );
  if( !file.open( QIODevice::WriteOnly ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not open" << qPrintable( file_url.isLocalFile() ? LogText::path( path ) : file_url.scheme() ) << "to save a code:" << file.errorString();
    return false;
  }
  const QByteArray bytes = code.toUtf8();
  if( file.write( bytes ) != bytes.size() || !file.commit() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not write a code to" << qPrintable( file_url.isLocalFile() ? LogText::path( path ) : file_url.scheme() ) << ":" << file.errorString();
    return false;
  }
  return true;
}
