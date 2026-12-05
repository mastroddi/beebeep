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

#include "BeepFileCheck.h"

#include <QCryptographicHash>
#include <QFile>
#include <QtEndian>

namespace
{
/** SHA-256 of BeeBEEP 5.x's misc/beep.wav, the beep it shipped and played by default. */
constexpr char c_beeBeep5BeepSha256[] = "27bb6d5a70c89611ef369427d88ebc7d337966d73b61772c3f994c5fd2a9fb29";
constexpr quint16 c_formatPcm = 1;
constexpr quint16 c_formatFloat = 3;
constexpr quint16 c_formatExtensible = 0xFFFE;

/** @brief The little-endian quint16 at `at`; the caller has checked that two bytes are there.
 *
 * **Deliberately byte by byte, not qFromLittleEndian() on constData()**: an optimized GCC build
 * follows that pointer into an empty QByteArray's one-byte shared data and warns (-Warray-bounds),
 * since the callers' bounds checks are out of its sight. */
quint16 readLe16( const QByteArray& bytes, qsizetype at )
{
  return static_cast<quint16>( static_cast<quint8>( bytes.at( at ) )
                               | ( static_cast<quint8>( bytes.at( at + 1 ) ) << 8 ) );
}

/** @brief The little-endian quint32 at `at`, as readLe16(); the caller has checked that four bytes are there. */
quint32 readLe32( const QByteArray& bytes, qsizetype at )
{
  return static_cast<quint32>( readLe16( bytes, at ) ) | ( static_cast<quint32>( readLe16( bytes, at + 2 ) ) << 16 );
}

bool refuse( QString* reason, const QString& why )
{
  if( reason )
    *reason = why;
  return false;
}
} // anonymous namespace

bool BeepFileCheck::isPlayableWav( const QByteArray& bytes, QString* reason )
{
  if( bytes.size() > c_largestBytes )
    return refuse( reason, QStringLiteral( "larger than %1 bytes" ).arg( c_largestBytes ) );
  if( bytes.size() < 12 || !bytes.startsWith( "RIFF" ) || bytes.mid( 8, 4 ) != "WAVE" )
    return refuse( reason, QStringLiteral( "not a WAV file" ) );

  quint16 format = 0;
  quint16 channels = 0;
  quint32 sample_rate = 0;
  quint16 bits = 0;
  qint64 data_bytes = -1;
  qsizetype at = 12;
  while( at + 8 <= bytes.size() )
  {
    const QByteArray id = bytes.mid( at, 4 );
    const quint32 size = readLe32( bytes, at + 4 );
    const qsizetype body = at + 8;
    if( id == "fmt " )
    {
      if( size < 16 || body + 16 > bytes.size() )
        return refuse( reason, QStringLiteral( "a truncated format chunk" ) );
      format = readLe16( bytes, body );
      channels = readLe16( bytes, body + 2 );
      sample_rate = readLe32( bytes, body + 4 );
      bits = readLe16( bytes, body + 14 );
      if( format == c_formatExtensible && size >= 26 && body + 26 <= bytes.size() )
        format = readLe16( bytes, body + 24 ); // the sub-format's first two bytes are the plain format
    }
    else if( id == "data" )
    {
      data_bytes = std::min<qint64>( size, bytes.size() - body ); // a recorder may leave the size unfinished
      break;
    }
    at = body + qsizetype( size ) + ( size & 1 );
  }

  if( format == 0 )
    return refuse( reason, QStringLiteral( "no format chunk" ) );
  if( format != c_formatPcm && format != c_formatFloat )
    return refuse( reason, QStringLiteral( "compressed samples (format %1)" ).arg( format ) );
  if( channels < 1 || channels > 2 )
    return refuse( reason, QStringLiteral( "%1 channels" ).arg( channels ) );
  if( bits != 8 && bits != 16 && bits != 24 && bits != 32 )
    return refuse( reason, QStringLiteral( "%1 bits a sample" ).arg( bits ) );
  if( sample_rate < 8000 || sample_rate > 192000 )
    return refuse( reason, QStringLiteral( "a rate of %1 Hz" ).arg( sample_rate ) );
  if( data_bytes <= 0 )
    return refuse( reason, QStringLiteral( "no samples" ) );
  const qint64 bytes_per_second = qint64( sample_rate ) * channels * ( bits / 8 );
  if( data_bytes > bytes_per_second * c_longestSecs )
    return refuse( reason, QStringLiteral( "longer than %1 seconds" ).arg( c_longestSecs ) );
  return true;
}

bool BeepFileCheck::isPlayableWavFile( const QString& file_path, QString* reason )
{
  QFile file( file_path );
  if( !file.open( QIODevice::ReadOnly ) )
    return refuse( reason, QStringLiteral( "cannot be read" ) );
  return isPlayableWav( file.read( c_largestBytes + 1 ), reason );
}

bool BeepFileCheck::isBeeBeep5Beep( const QByteArray& bytes )
{
  return QCryptographicHash::hash( bytes, QCryptographicHash::Sha256 ).toHex() == QByteArray( c_beeBeep5BeepSha256 );
}
