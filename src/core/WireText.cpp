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

#include "WireText.h"

#include <QStringDecoder>
#include <QStringEncoder>

namespace WireText
{

QByteArray encode( const QString& text, bool* is_utf16 )
{
  Q_ASSERT( is_utf16 != nullptr );
  *is_utf16 = false;
  if( text.isEmpty() )
    return QByteArray();

  QByteArray utf8 = text.toUtf8();
  // UTF-16 is exactly two bytes per code unit: no need to encode it to know it loses.
  if( utf8.size() <= text.size() * 2 )
    return utf8;

  QStringEncoder encoder( QStringConverter::Utf16BE, QStringConverter::Flag::Stateless );
  *is_utf16 = true;
  return encoder.encode( text );
}

QString decode( const QByteArray& bytes, bool is_utf16 )
{
  if( bytes.isEmpty() )
    return QString();
  // ConvertInitialBom: a text that begins with U+FEFF keeps it -- the decoder would otherwise take it for a byte order mark.
  QStringDecoder decoder( is_utf16 ? QStringConverter::Utf16BE : QStringConverter::Utf8,
                          QStringConverter::Flag::Stateless | QStringConverter::Flag::ConvertInitialBom );
  return decoder.decode( bytes );
}

} // namespace WireText
