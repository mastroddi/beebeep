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

#include "PreferencesExchange.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QIODevice>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

} // anonymous namespace

QByteArray packPreferencesExchange( const PreferencesExchange& exchange )
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << c_formatVersion << exchange.ownDigest << exchange.heldDigest;
  return bytes;
}

PreferencesExchange unpackPreferencesExchange( const QByteArray& bytes, bool* ok )
{
  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  quint8 version = 0;
  PreferencesExchange exchange;
  stream >> version >> exchange.ownDigest >> exchange.heldDigest;
  const bool read = stream.status() == QDataStream::Ok;
  if( ok != nullptr )
    *ok = read;
  return read ? exchange : PreferencesExchange();
}

quint64 preferencesDigestOf( const QByteArray& payload_bytes )
{
  const QByteArray hash = QCryptographicHash::hash( payload_bytes, QCryptographicHash::Sha256 );
  quint64 digest = 0;
  for( int i = 0; i < 8; ++i )
    digest = ( digest << 8 ) | static_cast<quint8>( hash.at( i ) );
  return digest == 0 ? 1 : digest;
}
