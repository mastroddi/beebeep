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

#include "WavReader.h"

#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{

constexpr quint16 c_formatPcm = 0x0001;
constexpr quint16 c_formatFloat = 0x0003;
constexpr quint16 c_formatExtensible = 0xFFFE;
constexpr qsizetype c_riffHeaderSize = 12;
constexpr qsizetype c_chunkHeaderSize = 8;
constexpr qsizetype c_minFmtSize = 16;
constexpr qsizetype c_extensibleFmtSize = 40;
constexpr qsizetype c_extensibleSubFormatOffset = 24;
constexpr quint32 c_unfilledSizeZero = 0;
constexpr quint32 c_unfilledSizeMax = 0xFFFFFFFFu;

/** One sample of the stream at bytes, in [-1, 1]. */
float sampleAt( const uchar* bytes, quint16 format, int bits )
{
  if( format == c_formatFloat )
  {
    float value = 0.0f;
    const quint32 raw = qFromLittleEndian<quint32>( bytes );
    std::memcpy( &value, &raw, sizeof( value ) );
    return std::isfinite( value ) ? std::clamp( value, -1.0f, 1.0f ) : 0.0f;
  }
  switch( bits )
  {
  case 8:
    return ( static_cast<int>( bytes[0] ) - 128 ) / 128.0f;
  case 16:
    return qFromLittleEndian<qint16>( bytes ) / 32768.0f;
  case 24:
  {
    const qint32 value = static_cast<qint32>( static_cast<quint32>( bytes[0] ) << 8 | static_cast<quint32>( bytes[1] ) << 16 | static_cast<quint32>( bytes[2] ) << 24 ) >> 8;
    return value / 8388608.0f;
  }
  default:
    return static_cast<float>( qFromLittleEndian<qint32>( bytes ) / 2147483648.0 );
  }
}

} // namespace

WavReader::WavReader( const QByteArray& bytes )
  : m_bytes( bytes )
{
  const auto* data = reinterpret_cast<const uchar*>( bytes.constData() );
  if( bytes.size() < c_riffHeaderSize || std::memcmp( data, "RIFF", 4 ) != 0 || std::memcmp( data + 8, "WAVE", 4 ) != 0 )
    return;

  quint16 format = 0;
  int channels = 0;
  int rate = 0;
  int bits = 0;
  int block_align = 0;
  bool have_format = false;
  qsizetype position = c_riffHeaderSize;
  while( position + c_chunkHeaderSize <= bytes.size() )
  {
    const uchar* chunk = data + position;
    const quint32 declared_size = qFromLittleEndian<quint32>( chunk + 4 );
    const qsizetype body = position + c_chunkHeaderSize;
    const qsizetype left = bytes.size() - body;

    if( std::memcmp( chunk, "fmt ", 4 ) == 0 )
    {
      if( declared_size < c_minFmtSize || static_cast<qsizetype>( declared_size ) > left )
        return;
      format = qFromLittleEndian<quint16>( data + body );
      channels = qFromLittleEndian<quint16>( data + body + 2 );
      rate = static_cast<int>( std::min<quint32>( qFromLittleEndian<quint32>( data + body + 4 ), c_maxSampleRate + 1 ) );
      block_align = qFromLittleEndian<quint16>( data + body + 12 );
      bits = qFromLittleEndian<quint16>( data + body + 14 );
      if( format == c_formatExtensible )
      {
        if( declared_size < c_extensibleFmtSize )
          return;
        format = qFromLittleEndian<quint16>( data + body + c_extensibleSubFormatOffset );
      }
      const bool pcm = format == c_formatPcm && ( bits == 8 || bits == 16 || bits == 24 || bits == 32 );
      const bool floating = format == c_formatFloat && bits == 32;
      if( ( !pcm && !floating ) || channels < 1 || channels > c_maxChannels || rate < c_minSampleRate || rate > c_maxSampleRate
          || block_align != channels * bits / 8 )
        return;
      have_format = true;
    }
    else if( std::memcmp( chunk, "data", 4 ) == 0 )
    {
      if( !have_format )
        return;
      qsizetype size = static_cast<qsizetype>( declared_size );
      if( declared_size == c_unfilledSizeZero || declared_size == c_unfilledSizeMax )
        size = left;
      else if( size > left )
        return;
      m_format = format;
      m_channels = channels;
      m_rate = rate;
      m_bits = bits;
      m_blockAlign = block_align;
      m_dataOffset = body;
      m_frames = size / block_align;
      m_valid = true;
      return;
    }

    // A chunk this reader does not need; its body is padded to an even size.
    const qsizetype padded = static_cast<qsizetype>( declared_size ) + ( declared_size & 1u );
    if( padded > left )
      return;
    position = body + padded;
  }
}

void WavReader::readMono( qint64 first_frame, qint64 count, std::vector<float>& out ) const
{
  out.clear();
  if( !m_valid || first_frame < 0 || count <= 0 || first_frame >= m_frames )
    return;
  const qint64 frames = std::min( count, m_frames - first_frame );
  const auto* data = reinterpret_cast<const uchar*>( m_bytes.constData() ) + m_dataOffset;
  const int sample_bytes = m_bits / 8;
  out.resize( static_cast<size_t>( frames ) );
  for( qint64 frame = 0; frame < frames; ++frame )
  {
    const uchar* at = data + ( first_frame + frame ) * m_blockAlign;
    float sum = 0.0f;
    for( int channel = 0; channel < m_channels; ++channel )
      sum += sampleAt( at + channel * sample_bytes, m_format, m_bits );
    out[static_cast<size_t>( frame )] = sum / static_cast<float>( m_channels );
  }
}

std::vector<float> WavReader::readMono( const QByteArray& bytes, int* sample_rate, bool* ok )
{
  if( ok )
    *ok = false;
  const WavReader reader( bytes );
  if( !reader.isValid() )
    return {};
  std::vector<float> mono;
  reader.readMono( 0, reader.frameCount(), mono );
  if( sample_rate )
    *sample_rate = reader.sampleRate();
  if( ok )
    *ok = true;
  return mono;
}
