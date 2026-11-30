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

#include "ChatArchiveContent.h"
#include "WireList.h"

#include <QDataStream>
#include <QIODevice>
#include <QRegularExpression>

namespace
{

/** 1: the entries. */
constexpr quint8 c_formatVersion = 1;

/** The most entries one archive is read with: far above the old client's 9000 lines; the bytes left bound the list first. */
constexpr quint32 c_maxEntries = 1u << 24;

} // namespace

ChatArchiveContent::ChatArchiveContent( const QStringList& entries )
 : m_entries( entries )
{
}

QByteArray ChatArchiveContent::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );
  stream << c_formatVersion;
  stream << m_entries;
  return bytes;
}

ChatArchiveContent ChatArchiveContent::fromByteArray( const QByteArray& bytes, bool* ok )
{
  QDataStream stream( bytes );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );

  quint8 version = 0;
  stream >> version;
  QStringList entries;
  if( version >= 1 )
    entries = WireList::readStrings( stream, c_maxEntries ); // a cache file written without the key reaches here too

  const bool read_ok = stream.status() == QDataStream::Ok && version >= 1;
  if( ok )
    *ok = read_ok;
  return read_ok ? ChatArchiveContent( entries ) : ChatArchiveContent();
}

QString ChatArchiveContent::plainText( const QString& entry_html )
{
  static const QRegularExpression tag_pattern( QStringLiteral( "<[^>]*>" ) );
  static const QRegularExpression break_pattern( QStringLiteral( "<br\\s*/?>" ), QRegularExpression::CaseInsensitiveOption );
  QString text = entry_html;
  text.replace( break_pattern, QStringLiteral( " " ) );
  text.remove( tag_pattern );
  text.replace( QLatin1StringView( "&nbsp;" ), QLatin1StringView( " " ) );
  text.replace( QLatin1StringView( "&#123;" ), QLatin1StringView( "{" ) );
  text.replace( QLatin1StringView( "&lt;" ), QLatin1StringView( "<" ) );
  text.replace( QLatin1StringView( "&gt;" ), QLatin1StringView( ">" ) );
  text.replace( QLatin1StringView( "&quot;" ), QLatin1StringView( "\"" ) );
  text.replace( QLatin1StringView( "&amp;" ), QLatin1StringView( "&" ) );
  return text.simplified();
}
