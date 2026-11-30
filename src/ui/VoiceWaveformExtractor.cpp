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

#include "VoiceWaveformExtractor.h"
#include "Log.h"
#include "LogText.h"

#include <QAudioBuffer>
#include <QAudioFormat>
#include <QList>
#include <QUrl>

namespace
{
/** Plenty for a loudness envelope, and a small buffer to mix down -- the decoder resamples to it when the backend can. */
constexpr int c_requestedSampleRate = 16000;
}

VoiceWaveformExtractor::VoiceWaveformExtractor( QObject* parent )
  : QObject( parent )
{
  setObjectName( QStringLiteral( "VoiceWaveformExtractor" ) );

  QAudioFormat format;
  format.setSampleRate( c_requestedSampleRate );
  format.setChannelCount( 1 );
  format.setSampleFormat( QAudioFormat::Float );
  m_decoder.setAudioFormat( format );

  m_timeoutTimer.setSingleShot( true );
  m_timeoutTimer.setInterval( c_timeoutMs );

  connect( &m_decoder, &QAudioDecoder::bufferReady, this, &VoiceWaveformExtractor::onBufferReady );
  connect( &m_decoder, &QAudioDecoder::finished, this, &VoiceWaveformExtractor::onDecoderFinished );
  connect( &m_decoder, qOverload<QAudioDecoder::Error>( &QAudioDecoder::error ), this, &VoiceWaveformExtractor::onDecoderError );
  connect( &m_timeoutTimer, &QTimer::timeout, this, &VoiceWaveformExtractor::onTimeout );
}

void VoiceWaveformExtractor::extract( const QString& file_path, int bar_count )
{
  m_decoder.stop();
  m_filePath = file_path;
  m_builder.emplace( bar_count );

  if( !m_decoder.isSupported() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "has no audio decoder on this platform -- sending" << qPrintable( LogText::path( file_path ) ) << "without a waveform";
    QTimer::singleShot( 0, this, [ this, file_path ]()
    {
      if( m_filePath == file_path && m_builder.has_value() )
        finish( QByteArray() );
    } );
    return;
  }

  m_decoder.setSource( QUrl::fromLocalFile( file_path ) );
  m_timeoutTimer.start();
  m_decoder.start();
}

void VoiceWaveformExtractor::onBufferReady()
{
  const QAudioBuffer buffer = m_decoder.read();
  if( !m_builder.has_value() || !buffer.isValid() )
    return;

  // Whatever the decoder actually delivers (it may ignore the requested
  // format): every sample normalized through QAudioFormat, channels averaged.
  const QAudioFormat format = buffer.format();
  const int channel_count = format.channelCount();
  const int bytes_per_sample = format.bytesPerSample();
  if( channel_count <= 0 || bytes_per_sample <= 0 )
    return;

  const qsizetype frame_count = buffer.frameCount();
  const auto* data = buffer.constData<unsigned char>();
  QList<float> mono( frame_count );
  for( qsizetype frame = 0; frame < frame_count; ++frame )
  {
    float sum = 0.0f;
    for( int channel = 0; channel < channel_count; ++channel )
      sum += format.normalizedSampleValue( data + ( frame * channel_count + channel ) * bytes_per_sample );
    mono[ frame ] = sum / channel_count;
  }

  m_builder->addSamples( std::span<const float>( mono.constData(), mono.size() ), format.sampleRate() );
}

void VoiceWaveformExtractor::onDecoderFinished()
{
  if( m_builder.has_value() )
    finish( m_builder->build() );
}

void VoiceWaveformExtractor::onDecoderError( QAudioDecoder::Error error )
{
  if( !m_builder.has_value() )
    return;

  qCWarning( lcUi ) << qPrintable( objectName() ) << "could not decode" << qPrintable( LogText::path( m_filePath ) ) << "for its waveform:" << error << m_decoder.errorString();
  finish( QByteArray() );
}

void VoiceWaveformExtractor::onTimeout()
{
  if( !m_builder.has_value() )
    return;

  qCWarning( lcUi ) << qPrintable( objectName() ) << "gave up decoding" << qPrintable( LogText::path( m_filePath ) ) << "for its waveform after" << c_timeoutMs << "ms";
  finish( QByteArray() );
}

void VoiceWaveformExtractor::finish( const QByteArray& waveform )
{
  m_timeoutTimer.stop();
  m_builder.reset();
  m_decoder.stop();
  const QString file_path = m_filePath;
  m_filePath.clear();
  emit finished( file_path, waveform );
}
