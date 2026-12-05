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

#include "WindowsToastXml.h"

#include <QXmlStreamWriter>

namespace
{

[[nodiscard]] bool isXmlCharacter( char32_t code_point ) noexcept
{
  if( code_point == 0x9 || code_point == 0xA || code_point == 0xD )
    return true;
  if( code_point >= 0x20 && code_point <= 0xD7FF )
    return true;
  if( code_point >= 0xE000 && code_point <= 0xFFFD )
    return true;
  return code_point >= 0x10000 && code_point <= 0x10FFFF;
}

} // anonymous namespace

QString WindowsToastXml::xmlSafe( const QString& text )
{
  QString safe;
  safe.reserve( text.size() );
  for( qsizetype i = 0; i < text.size(); ++i )
  {
    const QChar unit = text.at( i );
    if( unit.isHighSurrogate() && i + 1 < text.size() && text.at( i + 1 ).isLowSurrogate() )
    {
      const char32_t code_point = QChar::surrogateToUcs4( unit, text.at( i + 1 ) );
      if( isXmlCharacter( code_point ) )
      {
        safe.append( unit );
        safe.append( text.at( i + 1 ) );
      }
      ++i;
      continue;
    }
    if( unit.isSurrogate() )
      continue; // a lone half of a pair
    if( isXmlCharacter( unit.unicode() ) )
      safe.append( unit );
  }
  return safe;
}

QString WindowsToastXml::build( const QString& title, const QString& text, const QString& launch_argument, bool system_sound )
{
  QString xml;
  QXmlStreamWriter writer( &xml );
  writer.writeStartElement( QStringLiteral( "toast" ) );
  writer.writeAttribute( QStringLiteral( "launch" ), xmlSafe( launch_argument ) );
  writer.writeStartElement( QStringLiteral( "visual" ) );
  writer.writeStartElement( QStringLiteral( "binding" ) );
  writer.writeAttribute( QStringLiteral( "template" ), QStringLiteral( "ToastGeneric" ) );
  writer.writeTextElement( QStringLiteral( "text" ), xmlSafe( title ) );
  writer.writeTextElement( QStringLiteral( "text" ), xmlSafe( text ) );
  writer.writeEndElement(); // binding
  writer.writeEndElement(); // visual
  if( !system_sound ) // without an audio element Windows plays the toast's default sound
  {
    writer.writeStartElement( QStringLiteral( "audio" ) );
    writer.writeAttribute( QStringLiteral( "silent" ), QStringLiteral( "true" ) );
    writer.writeEndElement(); // audio
  }
  writer.writeEndElement(); // toast
  return xml;
}
