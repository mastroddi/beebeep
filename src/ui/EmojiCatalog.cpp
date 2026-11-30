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

#include "EmojiCatalog.h"

#include "Log.h"
#include "LogText.h"

#include <QElapsedTimer>
#include <QFile>
#include <QStringList>
#include <QVariantMap>

namespace
{

constexpr auto c_commentPrefix = "//";
constexpr auto c_categoryPrefix = '@';
constexpr auto c_versionDirective = "!version ";
constexpr char16_t c_variationSelector16 = 0xFE0F;
constexpr char32_t c_firstSkinTone = 0x1F3FB;
constexpr char32_t c_lastSkinTone = 0x1F3FF;

/** text without its skin-tone modifiers (U+1F3FB to U+1F3FF). */
QString withoutSkinTones( QStringView text )
{
  QString result;
  result.reserve( text.size() );
  for( qsizetype i = 0; i < text.size(); ++i )
  {
    const QChar unit = text.at( i );
    if( unit.isHighSurrogate() && i + 1 < text.size() && text.at( i + 1 ).isLowSurrogate() )
    {
      const char32_t code_point = QChar::surrogateToUcs4( unit, text.at( i + 1 ) );
      if( code_point < c_firstSkinTone || code_point > c_lastSkinTone )
        result.append( unit ).append( text.at( i + 1 ) );
      ++i;
      continue;
    }
    result.append( unit );
  }
  return result;
}

/** How many code points text holds. */
qsizetype codePointCount( QStringView text )
{
  qsizetype count = 0;
  for( qsizetype i = 0; i < text.size(); ++i )
  {
    if( text.at( i ).isHighSurrogate() && i + 1 < text.size() && text.at( i + 1 ).isLowSurrogate() )
      ++i;
    ++count;
  }
  return count;
}

QString withoutVariationSelector( QString text )
{
  text.remove( QChar( c_variationSelector16 ) );
  return text;
}

} // anonymous namespace

EmojiCatalog::EmojiCatalog( const QString& catalog_file_path )
{
  load( catalog_file_path );
}

void EmojiCatalog::load( const QString& catalog_file_path )
{
  QElapsedTimer timer;
  timer.start();

  QFile file( catalog_file_path );
  if( !file.open( QIODevice::ReadOnly | QIODevice::Text ) )
  {
    qCWarning( lcUi ) << "EmojiCatalog is unable to open the emoji catalog" << qPrintable( LogText::ownPath( catalog_file_path ) ) << "--" << file.errorString();
    return;
  }

  QString current_key;
  QStringList current_emojis;
  const auto flush_category = [ this, &current_key, &current_emojis ]()
  {
    if( !current_key.isEmpty() && !current_emojis.isEmpty() )
      m_categories.append( QVariantMap{ { QStringLiteral( "key" ), current_key }, { QStringLiteral( "emojis" ), current_emojis } } );
    current_emojis.clear();
  };

  while( !file.atEnd() )
  {
    const QString line = QString::fromUtf8( file.readLine() ).trimmed();
    if( line.isEmpty() || line.startsWith( QLatin1String( c_commentPrefix ) ) )
      continue;

    if( line.startsWith( QLatin1String( c_versionDirective ) ) )
    {
      m_version = line.mid( static_cast<int>( qstrlen( c_versionDirective ) ) ).trimmed();
      continue;
    }

    if( line.startsWith( QLatin1Char( c_categoryPrefix ) ) )
    {
      flush_category();
      current_key = line.mid( 1 );
      continue;
    }

    if( current_key.isEmpty() )
    {
      qCWarning( lcUi ) << "EmojiCatalog skips emoji listed before any category in" << qPrintable( LogText::ownPath( catalog_file_path ) );
      continue;
    }

    const QStringList emojis = line.split( QLatin1Char( ' ' ), Qt::SkipEmptyParts );
    for( const QString& emoji : emojis )
    {
      if( m_emojis.contains( emoji ) )
        continue;
      m_emojis.insert( emoji );
      current_emojis.append( emoji );
      if( codePointCount( emoji ) > 1 )
        m_sequencesWithoutVariationSelector.insert( withoutVariationSelector( emoji ) );
    }
  }
  flush_category();

  qCDebug( lcUi ) << "EmojiCatalog loaded" << m_emojis.size() << "emoji in" << m_categories.size() << "categories (Unicode Emoji" << m_version
                  << ") from" << qPrintable( LogText::ownPath( catalog_file_path ) ) << "in" << timer.elapsed() << "ms";
}

const QVariantList& EmojiCatalog::categories() const noexcept
{
  return m_categories;
}

const QString& EmojiCatalog::version() const noexcept
{
  return m_version;
}

int EmojiCatalog::size() const noexcept
{
  return static_cast<int>( m_emojis.size() );
}

bool EmojiCatalog::contains( const QString& emoji ) const
{
  return m_emojis.contains( emoji );
}

bool EmojiCatalog::isEmojiCluster( QStringView cluster ) const
{
  const QString bare = withoutSkinTones( cluster );
  if( bare.isEmpty() )
    return false;
  if( m_emojis.contains( bare ) )
    return true;
  return codePointCount( bare ) > 1 && m_sequencesWithoutVariationSelector.contains( withoutVariationSelector( bare ) );
}
