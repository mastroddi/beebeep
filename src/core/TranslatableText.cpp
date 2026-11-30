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

#include "TranslatableText.h"

#include <QCoreApplication>

TranslatableText::TranslatableText( const char* context, const char* source, const QStringList& arguments, int count, const char* disambiguation )
{
  Part part;
  part.context = context;
  part.source = source;
  part.disambiguation = disambiguation;
  part.arguments = arguments;
  part.count = count;
  m_parts.append( part );
}

TranslatableText TranslatableText::plain( const QString& text )
{
  return rendered( text, text );
}

TranslatableText TranslatableText::rendered( const QString& english, const QString& translated )
{
  TranslatableText result;
  Part part;
  part.plainEnglish = english;
  part.plainTranslated = translated;
  result.m_parts.append( part );
  return result;
}

TranslatableText TranslatableText::followedBy( const TranslatableText& next ) const
{
  TranslatableText result = *this;
  result.m_parts.append( next.m_parts );
  return result;
}

bool TranslatableText::isEmpty() const noexcept
{
  return m_parts.isEmpty();
}

QString TranslatableText::english() const
{
  QStringList sentences;
  for( const Part& part : m_parts )
    sentences.append( render( part, false ) );
  return sentences.join( QLatin1Char( ' ' ) );
}

QString TranslatableText::translated() const
{
  QStringList sentences;
  for( const Part& part : m_parts )
    sentences.append( render( part, true ) );
  return sentences.join( QLatin1Char( ' ' ) );
}

QString TranslatableText::render( const Part& part, bool translate )
{
  if( part.context.isEmpty() )
    return translate ? part.plainTranslated : part.plainEnglish;
  // Untranslated, the source as Qt itself gives it when no translation holds it: %n the count.
  QString text = translate ? QCoreApplication::translate( part.context.constData(), part.source.constData(),
                                                          part.disambiguation.isEmpty() ? nullptr : part.disambiguation.constData(), part.count )
                           : QString::fromUtf8( part.source );
  if( !translate && part.count >= 0 )
    text.replace( QLatin1String( "%n" ), QString::number( part.count ) );
  for( const QString& argument : part.arguments )
    text = text.arg( argument );
  return text;
}
