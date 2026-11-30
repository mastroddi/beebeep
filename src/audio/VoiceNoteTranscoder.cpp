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

#include "VoiceNoteTranscoder.h"
#include "AudioLog.h"
#include "AudioPipelineFormat.h"
#include "AudioResampler.h"
#include "OggOpusReader.h"
#include "OggOpusWriter.h"
#include "OpusFrameEncoder.h"
#include "WavFileWriter.h"
#include "WavReader.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

namespace
{

/** samples at from_rate as 48 kHz, the filter's delay taken off the front and the length kept. */
std::vector<float> toPipelineRate( std::span<const float> samples, int from_rate )
{
  if( from_rate == AudioPipelineFormat::c_sampleRate )
    return std::vector<float>( samples.begin(), samples.end() );
  std::vector<float> resampled;
  AudioResampler resampler( from_rate, AudioPipelineFormat::c_sampleRate );
  resampler.process( samples, resampled );
  const size_t delay = static_cast<size_t>( std::lround( resampler.latencyInputFrames() * AudioPipelineFormat::c_sampleRate / from_rate ) );
  resampler.process( std::vector<float>( static_cast<size_t>( std::ceil( resampler.latencyInputFrames() ) ) + 1, 0.0f ), resampled );
  const size_t wanted = static_cast<size_t>( static_cast<double>( samples.size() ) * AudioPipelineFormat::c_sampleRate / from_rate );
  std::span<const float> kept( resampled );
  kept = kept.subspan( std::min( delay, kept.size() ) );
  kept = kept.first( std::min( wanted, kept.size() ) );
  return std::vector<float>( kept.begin(), kept.end() );
}

} // namespace

QByteArray VoiceNoteTranscoder::oggOpusToWav( const QByteArray& ogg_bytes, int sample_rate, QString* error_string )
{
  auto fail = [&]( const QString& reason ) {
    if( error_string )
      *error_string = reason;
    qCWarning( lcAudio ) << "VoiceNoteTranscoder cannot turn a voice note into a WAV:" << qPrintable( reason );
    return QByteArray();
  };

  bool ok = false;
  const OggOpusStream stream = OggOpusReader::read( ogg_bytes, &ok );
  if( !ok )
    return fail( QStringLiteral( "not an Ogg/Opus stream" ) );
  const std::vector<float> decoded = OggOpusReader::decode( stream, &ok );
  if( !ok )
    return fail( QStringLiteral( "an Opus packet does not decode" ) );

  std::vector<float> resampled;
  AudioResampler resampler( AudioPipelineFormat::c_sampleRate, sample_rate );
  resampler.process( decoded, resampled );
  // The filter's delay, flushed out with silence and taken off the front.
  const size_t delay = static_cast<size_t>( std::lround( resampler.latencyInputFrames() * sample_rate / AudioPipelineFormat::c_sampleRate ) );
  resampler.process( std::vector<float>( static_cast<size_t>( std::ceil( resampler.latencyInputFrames() ) ) + 1, 0.0f ), resampled );
  const size_t wanted = static_cast<size_t>( static_cast<double>( decoded.size() ) * sample_rate / AudioPipelineFormat::c_sampleRate );
  std::span<const float> samples( resampled );
  samples = samples.subspan( std::min( delay, samples.size() ) );
  samples = samples.first( std::min( wanted, samples.size() ) );

  QByteArray wav;
  QBuffer output( &wav );
  output.open( QIODevice::WriteOnly );
  WavFileWriter writer( &output, sample_rate );
  if( !writer.writeHeader() || !writer.writeSamples( samples ) || !writer.finish() )
    return fail( writer.errorString() );
  output.close();
  return wav;
}

QByteArray VoiceNoteTranscoder::wavToOggOpus( const QByteArray& wav_bytes, const SampleObserver& on_samples, QString* error_string )
{
  auto fail = [&]( const QString& reason ) {
    if( error_string )
      *error_string = reason;
    qCWarning( lcAudio ) << "VoiceNoteTranscoder cannot turn a WAV into a voice note:" << qPrintable( reason );
    return QByteArray();
  };

  bool ok = false;
  int sample_rate = 0;
  const std::vector<float> decoded = WavReader::readMono( wav_bytes, &sample_rate, &ok );
  if( !ok )
    return fail( QStringLiteral( "not a PCM or float RIFF/WAVE stream" ) );
  if( decoded.empty() )
    return fail( QStringLiteral( "the WAV holds no sample" ) );
  if( on_samples )
    on_samples( decoded, sample_rate );
  const std::vector<float> samples = toPipelineRate( decoded, sample_rate );

  OpusFrameEncoder encoder( OpusEncoderConfig{} );
  if( !encoder.isValid() )
    return fail( encoder.errorString() );
  QByteArray ogg;
  QBuffer output( &ogg );
  output.open( QIODevice::WriteOnly );
  // The stream's serial from its content: the same WAV gives the same note.
  const quint32 serial = qFromBigEndian<quint32>( QCryptographicHash::hash( wav_bytes, QCryptographicHash::Sha256 ).constData() );
  OggOpusWriter writer( &output, encoder.lookaheadSamples(), serial );
  if( !writer.writeHeaders() )
    return fail( writer.errorString() );

  // As the recorder ends a note: the last frame padded with silence, one
  // more when the padding cannot push the encoder's look-ahead out.
  const size_t frame_samples = static_cast<size_t>( encoder.frameSamples() );
  std::vector<float> frame( frame_samples, 0.0f );
  const qint64 recorded = static_cast<qint64>( samples.size() );
  for( size_t start = 0; start < samples.size(); start += frame_samples )
  {
    const size_t count = std::min( frame_samples, samples.size() - start );
    std::fill( std::copy_n( samples.begin() + static_cast<qsizetype>( start ), count, frame.begin() ), frame.end(), 0.0f );
    const QByteArray packet = encoder.encode( frame );
    if( packet.isEmpty() || !writer.writePacket( packet, encoder.frameSamples() ) )
      return fail( packet.isEmpty() ? encoder.errorString() : writer.errorString() );
  }
  const qint64 padded_end = ( recorded + static_cast<qint64>( frame_samples ) - 1 ) / static_cast<qint64>( frame_samples ) * static_cast<qint64>( frame_samples );
  if( padded_end - recorded < encoder.lookaheadSamples() )
  {
    const QByteArray packet = encoder.encode( std::vector<float>( frame_samples, 0.0f ) );
    if( packet.isEmpty() || !writer.writePacket( packet, encoder.frameSamples() ) )
      return fail( packet.isEmpty() ? encoder.errorString() : writer.errorString() );
  }
  if( !writer.finish( recorded ) )
    return fail( writer.errorString() );
  output.close();
  return ogg;
}
