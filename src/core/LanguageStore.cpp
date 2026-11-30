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

#include "LanguageStore.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

namespace
{
constexpr auto c_localeKey = "Language/Locale";
constexpr auto c_translationsFolderKey = "Language/TranslationsFolder";
constexpr auto c_defaultFolderName = "translations";

/** @brief Stores value under key, or removes the key when value is empty, so the file never holds a meaningless empty entry. */
void saveOrRemove( QSettings& settings, const char* key, const QString& value )
{
  const QString trimmed_value = value.trimmed();
  if( trimmed_value.isEmpty() )
    settings.remove( QLatin1String( key ) );
  else
    settings.setValue( QLatin1String( key ), trimmed_value );
}
}

namespace LanguageStore
{

QString locale( const QSettings& settings )
{
  return settings.value( QLatin1String( c_localeKey ) ).toString().trimmed();
}

void saveLocale( QSettings& settings, const QString& locale )
{
  saveOrRemove( settings, c_localeKey, locale );
}

QString translationsFolder( const QSettings& settings )
{
  return settings.value( QLatin1String( c_translationsFolderKey ) ).toString().trimmed();
}

void saveTranslationsFolder( QSettings& settings, const QString& folder_path )
{
  saveOrRemove( settings, c_translationsFolderKey, folder_path );
}

QString effectiveTranslationsFolder( const QSettings& settings )
{
  const QDir data_folder = QFileInfo( settings.fileName() ).absoluteDir();
  const QString stored_folder = translationsFolder( settings );
  return QDir::cleanPath( data_folder.absoluteFilePath( stored_folder.isEmpty() ? QLatin1String( c_defaultFolderName ) : stored_folder ) );
}

} // namespace LanguageStore
