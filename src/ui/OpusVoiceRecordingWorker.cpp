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

#include "OpusVoiceRecordingWorker.h"
#include "AudioCaptureBackendInterface.h"
#include "AudioPipelineFormat.h"
#include "Log.h"
#include "OggOpusWriter.h"
#include "OpusFrameEncoder.h"

#include <QBuffer>
#include <QRandomGenerator>

#include <algorithm>

OpusVoiceRecordingWorker::OpusVoiceRecordingWorker( CaptureFactory capture_factory, const OpusEncoderConfig& encoder_config, int waveform_bars,
                                                    QObject* parent )
 : QObject( parent ),
   m_captureFactory( std::move( capture_factory ) ),
   m_encoderConfig( encoder_config.clamped() ),
   m_waveformBars( waveform_bars )
{
  setObjectName( QStringLiteral( "OpusVoiceRecordingWorker" ) );
}

OpusVoiceRecordingWorker::~OpusVoiceRecordingWorker()
{
  if( mp_capture )
    mp_capture->stop();
}

void OpusVoiceRecordingWorker::start( int bitrate_bps, const QAudioDevice& microphone )
{
  if( m_recording )
    return;
  m_encoderConfig.bitrateBps = bitrate_bps;
  m_recordedSamples = 0;
  m_lastProgressSamples = 0;
  m_frame.clear();
  m_level.reset();
  m_humFilter.rearm();
  mp_waveform = std::make_unique<VoiceWaveformBuilder>( m_waveformBars );

  mp_encoder = std::make_unique<OpusFrameEncoder>( m_encoderConfig );
  if( !mp_encoder->isValid() )
  {
    abandon( mp_encoder->errorString() );
    return;
  }
  // In memory: the note is never a file, not even while it is recorded.
  mp_buffer = std::make_unique<QBuffer>();
  mp_buffer->open( QIODevice::WriteOnly );
  mp_writer = std::make_unique<OggOpusWriter>( mp_buffer.get(), mp_encoder->lookaheadSamples(), QRandomGenerator::global()->generate() );
  if( !mp_writer->writeHeaders() )
  {
    abandon( mp_writer->errorString() );
    return;
  }
  mp_capture = m_captureFactory ? m_captureFactory( microphone ) : nullptr;
  if( mp_capture )
  {
    // A microphone gone mid-note: what was recorded is kept, as at the cap.
    mp_capture->setStoppedHandler( [this]( const QString& reason ) {
      qCWarning( lcUi ) << qPrintable( objectName() ) << "the microphone stopped:" << qPrintable( reason ) << "-- the note ends here";
      QMetaObject::invokeMethod( this, &OpusVoiceRecordingWorker::stop, Qt::QueuedConnection );
    } );
  }
  if( !mp_capture || !mp_capture->start( [this]( std::span<const float> samples ) { onSamples( samples ); } ) )
  {
    abandon( mp_capture ? mp_capture->errorString() : QStringLiteral( "no audio input" ) );
    return;
  }
  m_recording = true;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "records a voice note in memory at" << m_encoderConfig.bitrateBps << "bit/s";
}

void OpusVoiceRecordingWorker::onSamples( std::span<const float> samples )
{
  if( !m_recording )
    return;
  const size_t frame_samples = static_cast<size_t>( mp_encoder->frameSamples() );
  while( !samples.empty() )
  {
    const size_t taken = std::min( frame_samples - m_frame.size(), samples.size() );
    m_frame.insert( m_frame.end(), samples.begin(), samples.begin() + static_cast<long long>( taken ) );
    samples = samples.subspan( taken );
    m_recordedSamples += static_cast<qint64>( taken );
    if( m_frame.size() == frame_samples && !encodeFrame() )
      return;
  }
  if( m_recordedSamples - m_lastProgressSamples >= AudioPipelineFormat::framesFor( c_progressIntervalMsecs ) )
  {
    m_lastProgressSamples = m_recordedSamples;
    emit levelChanged( m_level.level() );
    emit durationChanged( static_cast<qint64>( AudioPipelineFormat::msecsOf( m_recordedSamples ) ) );
  }
}

bool OpusVoiceRecordingWorker::encodeFrame()
{
  m_humFilter.process( m_frame );
  m_level.addSamples( m_frame );
  mp_waveform->addSamples( m_frame, AudioPipelineFormat::c_sampleRate );
  const QByteArray packet = mp_encoder->encode( m_frame );
  m_frame.clear();
  if( packet.isEmpty() || !mp_writer->writePacket( packet, mp_encoder->frameSamples() ) )
  {
    // Inside the microphone's own samples handler: the teardown waits for the next turn of the loop.
    m_recording = false;
    const QString reason = packet.isEmpty() ? QStringLiteral( "the encoder failed" ) : mp_writer->errorString();
    QMetaObject::invokeMethod( this, [this, reason]() { abandon( reason ); }, Qt::QueuedConnection );
    return false;
  }
  return true;
}

void OpusVoiceRecordingWorker::stop()
{
  if( !m_recording )
    return;
  mp_capture->stop();
  mp_capture.reset();

  // The voice ends where the samples end; the encoder still holds its
  // look-ahead, pushed out with silence, and the stream says where to cut.
  const qint64 recorded = m_recordedSamples;
  const size_t frame_samples = static_cast<size_t>( mp_encoder->frameSamples() );
  if( !m_frame.empty() )
  {
    // Only the real samples count in the waveform; the padding does not.
    m_humFilter.process( m_frame );
    mp_waveform->addSamples( m_frame, AudioPipelineFormat::c_sampleRate );
    m_frame.resize( frame_samples, 0.0f );
    const QByteArray packet = mp_encoder->encode( m_frame );
    m_frame.clear();
    if( packet.isEmpty() || !mp_writer->writePacket( packet, mp_encoder->frameSamples() ) )
    {
      abandon( mp_writer->errorString() );
      return;
    }
  }
  const qint64 padded_end = ( recorded + static_cast<qint64>( frame_samples ) - 1 ) / static_cast<qint64>( frame_samples ) * static_cast<qint64>( frame_samples );
  if( padded_end - recorded < mp_encoder->lookaheadSamples() || recorded == 0 )
  {
    const QByteArray packet = mp_encoder->encode( std::vector<float>( frame_samples, 0.0f ) );
    if( packet.isEmpty() || !mp_writer->writePacket( packet, mp_encoder->frameSamples() ) )
    {
      abandon( mp_writer->errorString() );
      return;
    }
  }
  if( !mp_writer->finish( recorded ) )
  {
    abandon( mp_writer->errorString() );
    return;
  }
  mp_writer.reset();
  mp_buffer->close();
  const QByteArray bytes = mp_buffer->data();
  mp_buffer.reset();
  mp_encoder.reset();
  m_recording = false;
  const QByteArray waveform = mp_waveform->build();
  mp_waveform.reset();
  const qint64 duration_ms = static_cast<qint64>( AudioPipelineFormat::msecsOf( recorded ) );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "finished a voice note of" << duration_ms << "ms," << bytes.size() << "bytes";
  emit finished( bytes, duration_ms, waveform );
}

void OpusVoiceRecordingWorker::abandon( const QString& reason )
{
  if( mp_capture )
    mp_capture->stop();
  mp_capture.reset();
  mp_writer.reset();
  mp_buffer.reset(); // what was recorded goes with it: nothing is left anywhere
  mp_encoder.reset();
  mp_waveform.reset();
  m_recording = false;
  qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot record a voice note:" << qPrintable( reason );
  emit failed( reason );
}
