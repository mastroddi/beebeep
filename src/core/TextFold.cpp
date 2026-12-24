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

#include "TextFold.h"

#include <QChar>

namespace
{

/** The sharp s, which full case folding writes as "ss". */
constexpr char16_t c_sharpS = 0x00DF;

} // namespace

void TextFold::append( QStringView text, QString& folded, QList<Origin>* origins )
{
  folded.reserve( folded.size() + text.size() );
  qsizetype index = 0;
  while( index < text.size() )
  {
    const qsizetype start = index;
    char32_t code_point = text.at( index ).unicode();
    if( QChar::isHighSurrogate( code_point ) && index + 1 < text.size() && text.at( index + 1 ).isLowSurrogate() )
    {
      code_point = QChar::surrogateToUcs4( text.at( index ), text.at( index + 1 ) );
      ++index;
    }
    ++index;

    const qsizetype before = folded.size();
    if( code_point < 0x80 )
    {
      // The common case without a QString of its own: ASCII folds by its case alone.
      folded += QChar( static_cast<char16_t>( code_point >= 'A' && code_point <= 'Z' ? code_point + ( 'a' - 'A' ) : code_point ) );
    }
    else
    {
      const QString decomposed = QString::fromUcs4( &code_point, 1 ).normalized( QString::NormalizationForm_KD );
      QString kept;
      for( const QChar unit : decomposed )
      {
        const QChar::Category category = unit.category();
        if( category != QChar::Mark_NonSpacing && category != QChar::Mark_SpacingCombining && category != QChar::Mark_Enclosing )
          kept += unit;
      }
      // Qt folds one unit to one unit: the sharp s, the one letter whose full folding is longer that no
      // decomposition reaches, is written out by hand ("\u1E9E" folds to it first).
      for( const QChar unit : kept.toCaseFolded() )
      {
        if( unit.unicode() == c_sharpS )
          folded += QLatin1StringView( "ss" );
        else
          folded += unit;
      }
    }

    if( origins )
    {
      for( qsizetype unit = before; unit < folded.size(); ++unit )
        origins->append( { start, index } );
    }
  }
}

QString TextFold::folded( QStringView text )
{
  QString result;
  append( text, result );
  return result;
}
