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

#include "CjkFallbackFonts.h"
#include "Log.h"

#include <QFontDatabase>

namespace
{

/** The family a CJK language reads Han in; empty for any other language. */
QString familyFor( const QLocale& locale )
{
  switch( locale.language() )
  {
  case QLocale::Chinese:
  {
    const bool traditional = locale.script() == QLocale::TraditionalHanScript
                          || ( locale.script() != QLocale::SimplifiedHanScript
                               && ( locale.territory() == QLocale::Taiwan || locale.territory() == QLocale::HongKong || locale.territory() == QLocale::Macao ) );
    return QString::fromLatin1( traditional ? CjkFallbackFonts::c_traditionalChinese : CjkFallbackFonts::c_simplifiedChinese );
  }
  case QLocale::Japanese:
    return QString::fromLatin1( CjkFallbackFonts::c_japanese );
  case QLocale::Korean:
    return QString::fromLatin1( CjkFallbackFonts::c_korean );
  default:
    return QString();
  }
}

} // anonymous namespace

namespace CjkFallbackFonts
{

QString hanFamily( const QLocale& shown, const QStringList& system_ui_languages )
{
  if( const QString family = familyFor( shown ); !family.isEmpty() )
    return family;
  for( const QString& language : system_ui_languages )
  {
    // A tag the system gives ("zh-Hant-TW", "ja-JP"): QLocale reads it with either separator.
    if( const QString family = familyFor( QLocale( language ) ); !family.isEmpty() )
      return family;
  }
  return QString::fromLatin1( c_simplifiedChinese );
}

void install( const QString& family )
{
  // Replaced, never added to: the one fallback the application gives Han is the one decided.
  QFontDatabase::setApplicationFallbackFontFamilies( QChar::Script_Han, { family } );
  qCDebug( lcUi ) << "CjkFallbackFonts: Han characters the interface's font lacks are drawn with" << family;
}

}
