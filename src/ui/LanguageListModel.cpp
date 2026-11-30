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

#include "LanguageListModel.h"
#include "LanguageStore.h"
#include "Log.h"
#include "LogText.h"
#include "TranslationLoader.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

namespace
{
/** The source language: what the UI shows when no translation is installed. */
constexpr auto c_sourceLocale = "en";
}

LanguageListModel::LanguageListModel( QSettings& settings, const TranslationLoader& translation_loader, const QString& languages_file_path,
                                      QObject* parent )
 : QAbstractListModel( parent ),
   m_settings( settings ),
   m_currentLocale( translation_loader.language().isEmpty() ? QLatin1String( c_sourceLocale ) : translation_loader.language() ),
   m_translationSource( translation_loader.source() ),
   m_startupSelectedLocale( LanguageStore::locale( settings ) ),
   m_startupTranslationsFolder( LanguageStore::effectiveTranslationsFolder( settings ) )
{
  setObjectName( "LanguageListModel" );
  load( languages_file_path );
}

int LanguageListModel::rowCount( const QModelIndex& parent ) const
{
  return parent.isValid() ? 0 : static_cast<int>( m_languages.size() );
}

QVariant LanguageListModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= m_languages.size() )
    return QVariant();

  const Language& language = m_languages.at( index.row() );
  switch( role )
  {
  case Qt::DisplayRole:
  case NativeNameRole:
    return language.nativeName;
  case LocaleRole:
    return language.locale;
  case EnglishNameRole:
    return language.englishName;
  case StatusRole:
    return language.status;
  case CreditsRole:
    return language.credits;
  case IsCurrentRole:
    return language.locale == m_currentLocale;
  default:
    return QVariant();
  }
}

QHash<int, QByteArray> LanguageListModel::roleNames() const
{
  return {
    { LocaleRole, "locale" },
    { EnglishNameRole, "englishName" },
    { NativeNameRole, "nativeName" },
    { StatusRole, "status" },
    { CreditsRole, "credits" },
    { IsCurrentRole, "isCurrent" }
  };
}

QString LanguageListModel::currentLocale() const
{
  return m_currentLocale;
}

QString LanguageListModel::currentNativeName() const
{
  for( const Language& language : m_languages )
  {
    if( language.locale == m_currentLocale )
      return language.nativeName;
  }
  return m_currentLocale;
}

QString LanguageListModel::selectedLocale() const
{
  return LanguageStore::locale( m_settings );
}

void LanguageListModel::setSelectedLocale( const QString& locale )
{
  if( locale.trimmed() == selectedLocale() )
    return;

  const bool was_required = restartRequired();
  LanguageStore::saveLocale( m_settings, locale );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "set the language of the next start to"
                  << qPrintable( locale.trimmed().isEmpty() ? QStringLiteral( "the system's" ) : locale.trimmed() );
  emit selectedLocaleChanged();
  emitRestartRequiredIfChanged( was_required );
}

QString LanguageListModel::translationsFolder() const
{
  return LanguageStore::effectiveTranslationsFolder( m_settings );
}

QUrl LanguageListModel::translationsFolderUrl() const
{
  return QUrl::fromLocalFile( translationsFolder() );
}

bool LanguageListModel::translationsFolderIsDefault() const
{
  return LanguageStore::translationsFolder( m_settings ).isEmpty();
}

void LanguageListModel::setTranslationsFolder( const QUrl& folder_url )
{
  if( !folder_url.isLocalFile() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "ignores a translations folder that is not a local folder:" << qPrintable( folder_url.scheme() );
    return;
  }
  saveTranslationsFolder( QDir::cleanPath( folder_url.toLocalFile() ) );
}

void LanguageListModel::resetTranslationsFolder()
{
  saveTranslationsFolder( QString() );
}

bool LanguageListModel::openTranslationsFolder()
{
  const QString folder_path = translationsFolder();
  if( !QDir().mkpath( folder_path ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "failed to create the translations folder" << qPrintable( LogText::ownPath( folder_path ) );
    return false;
  }
  return QDesktopServices::openUrl( QUrl::fromLocalFile( folder_path ) );
}

QString LanguageListModel::translationSource() const
{
  return m_translationSource;
}

bool LanguageListModel::restartRequired() const
{
  return selectedLocale() != m_startupSelectedLocale || translationsFolder() != m_startupTranslationsFolder;
}

void LanguageListModel::load( const QString& languages_file_path )
{
  QFile file( languages_file_path );
  if( !file.open( QIODevice::ReadOnly ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "failed to open the language list" << qPrintable( LogText::ownPath( languages_file_path ) );
    return;
  }

  QJsonParseError parse_error;
  const QJsonDocument document = QJsonDocument::fromJson( file.readAll(), &parse_error );
  if( !document.isArray() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "failed to read the language list" << qPrintable( LogText::ownPath( languages_file_path ) ) << "--"
                      << qPrintable( parse_error.errorString() );
    return;
  }

  const QJsonArray rows = document.array();
  for( const QJsonValue& row : rows )
  {
    const QJsonObject object = row.toObject();
    Language language;
    language.locale = object.value( QLatin1String( "locale" ) ).toString();
    language.englishName = object.value( QLatin1String( "englishName" ) ).toString();
    language.nativeName = object.value( QLatin1String( "nativeName" ) ).toString();
    language.status = object.value( QLatin1String( "status" ) ).toString();
    for( const QJsonValue& name : object.value( QLatin1String( "credits" ) ).toArray() )
      language.credits.append( name.toString() );

    if( language.locale.isEmpty() || language.nativeName.isEmpty() )
    {
      qCWarning( lcUi ) << qPrintable( objectName() ) << "skips a language list row with no locale or native name:"
                        << qPrintable( QString::fromUtf8( QJsonDocument( object ).toJson( QJsonDocument::Compact ) ) );
      continue;
    }
    m_languages.append( language );
  }
}

void LanguageListModel::saveTranslationsFolder( const QString& folder_path )
{
  const QString previous_folder = translationsFolder();
  const bool was_default = translationsFolderIsDefault();
  const bool was_required = restartRequired();
  LanguageStore::saveTranslationsFolder( m_settings, folder_path );
  if( translationsFolder() == previous_folder && translationsFolderIsDefault() == was_default )
    return;

  qCDebug( lcUi ) << qPrintable( objectName() ) << "set the translations folder of the next start to" << qPrintable( LogText::ownPath( translationsFolder() ) );
  emit translationsFolderChanged();
  emitRestartRequiredIfChanged( was_required );
}

void LanguageListModel::emitRestartRequiredIfChanged( bool was_required )
{
  if( restartRequired() != was_required )
    emit restartRequiredChanged();
}
