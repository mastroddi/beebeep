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

#include "WavFileWriter.h"

#include <QByteArray>
#include <QDataStream>
#include <QIODevice>

#include <algorithm>
#include <cmath>

WavFileWriter::WavFileWriter( QIODevice* device, int sample_rate )
 : mp_device( device ),
   m_sampleRate( sample_rate )
{
}

QByteArray WavFileWriter::header( int sample_rate, qint64 sample_count )
{
  const quint32 data_bytes = static_cast<quint32>( std::clamp<qint64>( sample_count * 2, 0, 0xFFFFFFFFLL - 36 ) );
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::LittleEndian );
  stream.writeRawData( "RIFF", 4 );
  stream << quint32( 36 + data_bytes );
  stream.writeRawData( "WAVEfmt ", 8 );
  stream << quint32( 16 )                       // fmt chunk size
         << quint16( 1 )                        // PCM
         << quint16( 1 )                        // mono
         << quint32( sample_rate )
         << quint32( sample_rate * 2 )          // bytes per second
         << quint16( 2 )                        // bytes per frame
         << quint16( 16 );                      // bits per sample
  stream.writeRawData( "data", 4 );
  stream << data_bytes;
  return bytes;
}

bool WavFileWriter::writeHeader()
{
  const QByteArray bytes = header( m_sampleRate, 0 );
  if( mp_device->write( bytes ) != bytes.size() )
  {
    m_errorString = mp_device->errorString();
    return false;
  }
  return true;
}

bool WavFileWriter::writeSamples( std::span<const float> samples )
{
  QByteArray bytes( static_cast<qsizetype>( samples.size() ) * 2, Qt::Uninitialized );
  char* out = bytes.data();
  for( float sample : samples )
  {
    const qint16 value = static_cast<qint16>( std::lround( std::clamp( sample, -1.0f, 1.0f ) * 32767.0f ) );
    out[0] = static_cast<char>( value & 0xff );
    out[1] = static_cast<char>( ( value >> 8 ) & 0xff );
    out += 2;
  }
  if( mp_device->write( bytes ) != bytes.size() )
  {
    m_errorString = mp_device->errorString();
    return false;
  }
  m_samplesWritten += static_cast<qint64>( samples.size() );
  return true;
}

bool WavFileWriter::finish()
{
  const qint64 end = mp_device->pos();
  const QByteArray bytes = header( m_sampleRate, m_samplesWritten );
  if( !mp_device->seek( 0 ) || mp_device->write( bytes ) != bytes.size() || !mp_device->seek( end ) )
  {
    m_errorString = mp_device->errorString();
    return false;
  }
  return true;
}
