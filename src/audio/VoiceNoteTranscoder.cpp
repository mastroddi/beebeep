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
#include "OpusFrameDecoder.h"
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

/** How many of a WAV's frames are decoded and resampled at once: one second at 48 kHz, whatever the rate. */
constexpr qint64 c_blockFrames = 48000;

/**
 * Cuts the 48 kHz samples it is given into the encoder's frames, as they come: the filter's delay taken off
 * the front, nothing kept past the note's own length, each full frame encoded and written at once.
 */
class FrameFeeder
{
public:
  FrameFeeder( OpusFrameEncoder& encoder, OggOpusWriter& writer, size_t delay, size_t wanted )
    : m_encoder( encoder ), m_writer( writer ), m_toSkip( delay ), m_wanted( wanted ),
      m_frame( static_cast<size_t>( encoder.frameSamples() ), 0.0f )
  {
  }

  /** @return False when a frame did not encode or write: errorString() says why. */
  [[nodiscard]] bool feed( std::span<const float> samples )
  {
    const size_t skipped = std::min( m_toSkip, samples.size() );
    m_toSkip -= skipped;
    samples = samples.subspan( skipped );
    samples = samples.first( std::min( samples.size(), m_wanted - m_taken ) );
    m_taken += samples.size();
    while( !samples.empty() )
    {
      const size_t count = std::min( m_frame.size() - m_filled, samples.size() );
      std::copy_n( samples.begin(), count, m_frame.begin() + static_cast<qsizetype>( m_filled ) );
      m_filled += count;
      samples = samples.subspan( count );
      if( m_filled == m_frame.size() && !writeFrame() )
        return false;
    }
    return true;
  }

  /** @brief The last frame padded with silence, one more when the padding cannot push the encoder's look-ahead out; then the stream's end. */
  [[nodiscard]] bool finish()
  {
    if( m_filled > 0 && !writeFrame() )
      return false;
    const qint64 frame_samples = static_cast<qint64>( m_frame.size() );
    const qint64 recorded = static_cast<qint64>( m_taken );
    const qint64 padded_end = ( recorded + frame_samples - 1 ) / frame_samples * frame_samples;
    if( padded_end - recorded < m_encoder.lookaheadSamples() )
    {
      std::fill( m_frame.begin(), m_frame.end(), 0.0f );
      m_filled = m_frame.size();
      if( !writeFrame() )
        return false;
    }
    if( !m_writer.finish( recorded ) )
    {
      m_error = m_writer.errorString();
      return false;
    }
    return true;
  }

  [[nodiscard]] size_t taken() const noexcept { return m_taken; }
  [[nodiscard]] const QString& errorString() const noexcept { return m_error; }

private:
  bool writeFrame()
  {
    std::fill( m_frame.begin() + static_cast<qsizetype>( m_filled ), m_frame.end(), 0.0f );
    m_filled = 0;
    const QByteArray packet = m_encoder.encode( m_frame );
    if( packet.isEmpty() || !m_writer.writePacket( packet, m_encoder.frameSamples() ) )
    {
      m_error = packet.isEmpty() ? m_encoder.errorString() : m_writer.errorString();
      return false;
    }
    return true;
  }

  OpusFrameEncoder& m_encoder;
  OggOpusWriter& m_writer;
  size_t m_toSkip;
  size_t m_wanted;
  size_t m_taken = 0;
  std::vector<float> m_frame;
  size_t m_filled = 0;
  QString m_error;
};

} // namespace

QByteArray VoiceNoteTranscoder::oggOpusToWav( const QByteArray& ogg_bytes, int sample_rate, QString* error_string )
{
  auto fail = [&]( const QString& reason ) {
    if( error_string )
      *error_string = reason;
    qCWarning( lcAudio ) << "VoiceNoteTranscoder cannot turn a voice note into a WAV:" << qPrintable( reason );
    return QByteArray();
  };

  // **The length first, from the pages alone**: a note past what a 5.x shows is refused before a sample is decoded.
  OggOpusStream head;
  if( !OggOpusReader::walk( ogg_bytes, head ) )
    return fail( QStringLiteral( "not an Ogg/Opus stream" ) );
  const qint64 ceiling = qint64( c_maxLegacyVoiceSeconds ) * AudioPipelineFormat::c_sampleRate;
  const bool says_its_length = head.finalGranulePosition > 0;
  if( says_its_length && head.sampleCount() > ceiling )
    return fail( QStringLiteral( "the note plays %1 s, longer than the %2 s a 5.x shows" ).arg( head.sampleCount() / AudioPipelineFormat::c_sampleRate ).arg( c_maxLegacyVoiceSeconds ) );
  // What is kept: the granule's length, else the ceiling. A note holding more than that and its end padding lies about it.
  const qint64 kept_most = says_its_length ? head.sampleCount() : ceiling;

  OpusFrameDecoder decoder;
  if( !decoder.isValid() )
    return fail( decoder.errorString() );
  QByteArray wav;
  QBuffer output( &wav );
  output.open( QIODevice::WriteOnly );
  WavFileWriter writer( &output, sample_rate );
  if( !writer.writeHeader() )
    return fail( writer.errorString() );

  AudioResampler resampler( AudioPipelineFormat::c_sampleRate, sample_rate );
  // The filter's delay taken off the front; the end cut at the kept length's own count of output samples.
  size_t to_drop = static_cast<size_t>( std::lround( resampler.latencyInputFrames() * sample_rate / AudioPipelineFormat::c_sampleRate ) );
  qint64 to_skip = head.preSkip;
  qint64 decoded = 0; // after the pre-skip, kept or not
  qint64 kept = 0;
  std::vector<float> pcm;
  std::vector<float> resampled;
  std::vector<float> held; // resampled, past the delay, not written yet
  size_t written = 0;
  QString failure;
  // Writes what no later sample can take back: the end is the kept length's, and it only grows.
  auto writeUpTo = [&]( size_t end ) -> bool
  {
    const size_t count = std::min( held.size(), end > written ? end - written : 0 );
    if( count == 0 )
      return true;
    if( !writer.writeSamples( std::span<const float>( held ).first( count ) ) )
    {
      failure = writer.errorString();
      return false;
    }
    held.erase( held.begin(), held.begin() + static_cast<qsizetype>( count ) );
    written += count;
    return true;
  };
  auto take = [&]( std::span<const float> samples ) -> bool
  {
    resampled.clear();
    resampler.process( samples, resampled );
    std::span<const float> out( resampled );
    const size_t dropped = std::min( to_drop, out.size() );
    to_drop -= dropped;
    out = out.subspan( dropped );
    held.insert( held.end(), out.begin(), out.end() );
    return writeUpTo( static_cast<size_t>( static_cast<double>( kept ) * sample_rate / AudioPipelineFormat::c_sampleRate ) );
  };

  const bool walked = OggOpusReader::walk( ogg_bytes, head, [ & ]( const QByteArray& packet )
  {
    pcm.clear();
    if( decoder.decode( packet, pcm ) < 0 )
    {
      failure = QStringLiteral( "an Opus packet does not decode" );
      return false;
    }
    std::span<const float> samples( pcm );
    const qint64 skipped = std::min<qint64>( to_skip, static_cast<qint64>( samples.size() ) );
    to_skip -= skipped;
    samples = samples.subspan( static_cast<size_t>( skipped ) );
    decoded += static_cast<qint64>( samples.size() );
    if( decoded > kept_most + c_endPaddingSamples )
    {
      failure = QStringLiteral( "the note holds more than the %1 s it may play" ).arg( kept_most / AudioPipelineFormat::c_sampleRate );
      return false;
    }
    samples = samples.first( static_cast<size_t>( std::min<qint64>( static_cast<qint64>( samples.size() ), kept_most - kept ) ) );
    kept += static_cast<qint64>( samples.size() );
    return take( samples );
  } );
  if( !walked )
    return fail( QStringLiteral( "not an Ogg/Opus stream" ) );
  if( !failure.isEmpty() )
    return fail( failure );
  // The filter's delay, flushed out with silence; then the end the kept length gives.
  if( !take( std::vector<float>( static_cast<size_t>( std::ceil( resampler.latencyInputFrames() ) ) + 1, 0.0f ) ) )
    return fail( failure );
  if( !writeUpTo( static_cast<size_t>( static_cast<double>( kept ) * sample_rate / AudioPipelineFormat::c_sampleRate ) ) || !writer.finish() )
    return fail( failure.isEmpty() ? writer.errorString() : failure );
  output.close();
  return wav;
}

bool VoiceNoteTranscoder::isLongerThanALegacyNote( const QByteArray& ogg_bytes )
{
  OggOpusStream head;
  return OggOpusReader::walk( ogg_bytes, head ) && head.sampleCount() > qint64( c_maxLegacyVoiceSeconds ) * AudioPipelineFormat::c_sampleRate;
}

QByteArray VoiceNoteTranscoder::wavToOggOpus( const QByteArray& wav_bytes, const SampleObserver& on_samples, QString* error_string )
{
  auto fail = [&]( const QString& reason ) {
    if( error_string )
      *error_string = reason;
    qCWarning( lcAudio ) << "VoiceNoteTranscoder cannot turn a WAV into a voice note:" << qPrintable( reason );
    return QByteArray();
  };

  const WavReader reader( wav_bytes );
  if( !reader.isValid() )
    return fail( QStringLiteral( "not a PCM or float RIFF/WAVE stream" ) );
  if( reader.frameCount() == 0 )
    return fail( QStringLiteral( "the WAV holds no sample" ) );
  // **The length from the header, before a sample is decoded**: a 5.x's note is taken without a click.
  if( reader.durationMs() > qint64( c_maxLegacyVoiceSeconds ) * 1000 )
    return fail( QStringLiteral( "the WAV plays %1 s, longer than the %2 s a 5.x records" ).arg( reader.durationMs() / 1000 ).arg( c_maxLegacyVoiceSeconds ) );
  const int sample_rate = reader.sampleRate();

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

  // **Deliberately a block at a time**: decoded, resampled and encoded as it goes, the note is never whole in memory
  // as samples. The resampler keeps its history between blocks: the bytes are the same as from one whole call.
  const bool resample = sample_rate != AudioPipelineFormat::c_sampleRate;
  AudioResampler resampler( sample_rate, AudioPipelineFormat::c_sampleRate );
  const size_t delay = resample ? static_cast<size_t>( std::lround( resampler.latencyInputFrames() * AudioPipelineFormat::c_sampleRate / sample_rate ) ) : 0;
  const size_t wanted = resample ? static_cast<size_t>( static_cast<double>( reader.frameCount() ) * AudioPipelineFormat::c_sampleRate / sample_rate )
                                 : static_cast<size_t>( reader.frameCount() );
  FrameFeeder feeder( encoder, writer, delay, wanted );
  const qint64 block_frames = std::max<qint64>( 1, c_blockFrames * sample_rate / AudioPipelineFormat::c_sampleRate );
  std::vector<float> block;
  std::vector<float> resampled;
  for( qint64 first = 0; first < reader.frameCount(); first += block_frames )
  {
    reader.readMono( first, block_frames, block );
    if( on_samples )
      on_samples( block, sample_rate );
    if( !resample )
    {
      if( !feeder.feed( block ) )
        return fail( feeder.errorString() );
      continue;
    }
    resampled.clear();
    resampler.process( block, resampled );
    if( !feeder.feed( resampled ) )
      return fail( feeder.errorString() );
  }
  if( resample )
  {
    // The filter's delay, flushed out with silence.
    resampled.clear();
    resampler.process( std::vector<float>( static_cast<size_t>( std::ceil( resampler.latencyInputFrames() ) ) + 1, 0.0f ), resampled );
    if( !feeder.feed( resampled ) )
      return fail( feeder.errorString() );
  }
  if( !feeder.finish() )
    return fail( feeder.errorString() );
  output.close();
  return ogg;
}
