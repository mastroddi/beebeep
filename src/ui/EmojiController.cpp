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

#include "EmojiController.h"

#include "Log.h"

#include <QSettings>

namespace
{

constexpr auto c_recentEmojisSettingsKey = "Emoji/Recent";
constexpr auto c_largeEmojiSettingsKey = "Emoji/Large";

} // anonymous namespace

EmojiController::EmojiController( QSettings& settings, const QString& catalog_file_path, QObject* parent )
 : QObject( parent )
 , m_settings( settings )
 , m_catalog( catalog_file_path )
{
  setObjectName( QStringLiteral( "EmojiController" ) );
  loadRecentEmojis();
  m_largeEmoji = m_settings.value( QLatin1String( c_largeEmojiSettingsKey ), true ).toBool();
}

void EmojiController::loadRecentEmojis()
{
  const QStringList stored = m_settings.value( QLatin1String( c_recentEmojisSettingsKey ) ).toStringList();
  for( const QString& emoji : stored )
  {
    if( m_recentEmojis.size() >= c_maxRecentEmojis )
      break;
    if( m_catalog.contains( emoji ) && !m_recentEmojis.contains( emoji ) )
      m_recentEmojis.append( emoji );
  }
}

QVariantList EmojiController::categories() const
{
  return m_catalog.categories();
}

QString EmojiController::catalogVersion() const
{
  return m_catalog.version();
}

int EmojiController::emojiCount() const noexcept
{
  return m_catalog.size();
}

const EmojiCatalog& EmojiController::catalog() const noexcept
{
  return m_catalog;
}

bool EmojiController::containsEmoji( const QString& emoji ) const
{
  return m_catalog.contains( emoji );
}

QStringList EmojiController::recentEmojis() const
{
  return m_recentEmojis;
}

void EmojiController::recordRecentEmoji( const QString& emoji )
{
  if( !m_catalog.contains( emoji ) )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "does not record a recent emoji outside its catalog:" << emoji;
    return;
  }

  if( !m_recentEmojis.isEmpty() && m_recentEmojis.first() == emoji )
    return;

  m_recentEmojis.removeOne( emoji );
  m_recentEmojis.prepend( emoji );
  while( m_recentEmojis.size() > c_maxRecentEmojis )
    m_recentEmojis.removeLast();

  m_settings.setValue( QLatin1String( c_recentEmojisSettingsKey ), m_recentEmojis );
  emit recentEmojisChanged();
}

bool EmojiController::largeEmoji() const noexcept
{
  return m_largeEmoji;
}

void EmojiController::setLargeEmoji( bool large )
{
  if( large == m_largeEmoji )
    return;

  m_largeEmoji = large;
  m_settings.setValue( QLatin1String( c_largeEmojiSettingsKey ), large );
  emit largeEmojiChanged( large );
}
