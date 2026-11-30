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

#include "TranslationLoader.h"
#include "Log.h"
#include "LogText.h"

#include <QCoreApplication>
#include <QDir>

namespace
{
constexpr auto c_resourceFolder = ":/translations";
}

TranslationLoader::TranslationLoader( const QString& file_stem, QObject* parent )
 : QObject( parent ),
   m_fileStem( file_stem )
{
  setObjectName( "TranslationLoader" );
}

TranslationLoader::~TranslationLoader()
{
  uninstall();
}

void TranslationLoader::setSearchFolder( const QString& folder_path )
{
  m_searchFolder = folder_path;
}

bool TranslationLoader::setLanguage( const QString& locale )
{
  if( locale.isEmpty() )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "failed to load translation for empty locale";
    uninstall();
    return false;
  }

  uninstall();
  if( loadExactFile( locale ) )
    return installLoaded( QLocale( locale ) );
  return setLanguage( QLocale( locale ) );
}

bool TranslationLoader::loadExactFile( const QString& code )
{
  // Empty, not null, delimiters: that name alone, never QTranslator's own
  // shortening of it at "_" -- the chain below is the one fallback.
  const QString file_name = m_fileStem + QLatin1Char( '_' ) + code;
  const QString exact = QStringLiteral( "" );
  if( !m_searchFolder.isEmpty() && QDir( m_searchFolder ).exists() && m_translator.load( file_name, m_searchFolder, exact ) && !isUntranslated() )
    return true;
  return m_translator.load( file_name, QLatin1String( c_resourceFolder ), exact ) && !isUntranslated();
}

bool TranslationLoader::setLanguage( const QLocale& locale )
{
  uninstall();

  const QString prefix = QStringLiteral( "_" );
  bool loaded = false;
  if( !m_searchFolder.isEmpty() && QDir( m_searchFolder ).exists() )
    loaded = m_translator.load( locale, m_fileStem, prefix, m_searchFolder ) && !isUntranslated();
  if( !loaded )
    loaded = m_translator.load( locale, m_fileStem, prefix, QLatin1String( c_resourceFolder ) ) && !isUntranslated();

  if( !loaded )
  {
    const QString places = m_searchFolder.isEmpty() ? QLatin1String( c_resourceFolder )
                                                    : m_searchFolder + QStringLiteral( " or " ) + QLatin1String( c_resourceFolder );
    qCWarning( lcApp ) << qPrintable( objectName() ) << "failed to load translation for" << qPrintable( locale.uiLanguages().join( QLatin1Char( ',' ) ) )
                       << "from" << qPrintable( places );
    return false;
  }

  return installLoaded( locale );
}

bool TranslationLoader::installLoaded( const QLocale& locale )
{
  m_installed = QCoreApplication::installTranslator( &m_translator );
  if( !m_installed )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "failed to install translation" << qPrintable( LogText::ownPath( m_translator.filePath() ) );
    return false;
  }

  m_language = m_translator.language();
  m_source = m_translator.filePath();
  m_requestedLocale = locale;
  qCDebug( lcApp ) << qPrintable( objectName() ) << "set translation" << qPrintable( m_language ) << "for"
                   << qPrintable( locale.uiLanguages().join( QLatin1Char( ',' ) ) ) << "from" << qPrintable( m_source );
  return true;
}

bool TranslationLoader::isUntranslated() const
{
  if( !m_translator.isEmpty() )
    return false;

  qCDebug( lcApp ) << qPrintable( objectName() ) << "skips" << qPrintable( LogText::ownPath( m_translator.filePath() ) ) << "-- it has no translated string yet";
  return true;
}

QLocale TranslationLoader::locale() const
{
  // None installed: the screen is in the source's English, so are the months -- the system's own English if it is one (en_GB, en_IN).
  if( !m_installed )
    return QLocale::system().language() == QLocale::English ? QLocale::system() : QLocale( QLocale::English );
  if( m_language.isEmpty() )
    return m_requestedLocale; // a .qm that declares no language: the one it was loaded for
  const QLocale language_locale( m_language );
  if( language_locale.language() == QLocale::C )
    return QLocale(); // a name Qt has no data for: the system's
  // The region asked for, or the system's, when its language (and script) is the translation's: en_IN keeps
  // its day-month-year and it_CH its own format, where the bare "en" of beebeep_en.qm would read as en_US.
  for( const QLocale& candidate : { m_requestedLocale, QLocale::system() } )
  {
    if( candidate.language() == language_locale.language() && candidate.script() == language_locale.script() )
      return candidate;
  }
  return language_locale;
}

void TranslationLoader::uninstall()
{
  if( m_installed )
  {
    QCoreApplication::removeTranslator( &m_translator );
    m_installed = false;
  }
  m_language.clear();
  m_source.clear();
  m_requestedLocale = QLocale();
}
