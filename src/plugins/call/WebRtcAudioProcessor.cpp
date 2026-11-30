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

#include "WebRtcAudioProcessor.h"
#include "AudioClock.h"
#include "AudioPercentile.h"
#include "AudioPipelineFormat.h"
#include "CallConfig.h"

#include <QLoggingCategory>

#include <algorithm>
#include <cmath>

#include <api/audio/audio_processing.h>

#ifndef BEEBEEP_WEBRTC_APM_VERSION
#define BEEBEEP_WEBRTC_APM_VERSION ""
#endif

namespace
{

Q_LOGGING_CATEGORY( lcCallProcessor, "beebeep.plugins.call" )

void noteCost( QList<double>& costs, double value )
{
  costs.append( value );
  if( costs.size() > WebRtcAudioProcessor::c_maxCostSamples )
    costs.removeFirst();
}

double meanSquare( std::span<const float> chunk )
{
  double sum = 0.0;
  for( float sample : chunk )
    sum += static_cast<double>( sample ) * sample;
  return chunk.empty() ? 0.0 : sum / static_cast<double>( chunk.size() );
}

void noteEnergy( QList<double>& energies, double value )
{
  energies.append( value );
  if( energies.size() > WebRtcAudioProcessor::c_levelWindowChunks )
    energies.removeFirst();
}

double meanDbfs( const QList<double>& energies )
{
  double sum = 0.0;
  for( double energy : energies )
    sum += energy;
  const double mean = energies.isEmpty() ? 0.0 : sum / static_cast<double>( energies.size() );
  // RMS against a full-scale sine's, the dBFS a meter reads; silence floors at -120.
  return mean > 0.0 ? std::max( -120.0, 10.0 * std::log10( 2.0 * mean ) ) : -120.0;
}

webrtc::AudioProcessing::Config::NoiseSuppression::Level suppressionLevel( int level )
{
  switch( level )
  {
  case 0:
    return webrtc::AudioProcessing::Config::NoiseSuppression::kLow;
  case 1:
    return webrtc::AudioProcessing::Config::NoiseSuppression::kModerate;
  case 3:
    return webrtc::AudioProcessing::Config::NoiseSuppression::kVeryHigh;
  default:
    return webrtc::AudioProcessing::Config::NoiseSuppression::kHigh;
  }
}

} // namespace

struct WebRtcAudioProcessor::Library
{
  rtc::scoped_refptr<webrtc::AudioProcessing> apm;
  webrtc::StreamConfig stream{ AudioPipelineFormat::c_sampleRate, static_cast<size_t>( AudioPipelineFormat::c_channelCount ) };
};

WebRtcAudioProcessor::WebRtcAudioProcessor( const CallConfig& config )
 : mp_apm( std::make_unique<Library>() ),
   m_echoCancellation( config.echoCancellation )
{
  webrtc::AudioProcessing::Config settings;
  if( config.humFilter )
    m_humFilter.emplace();
  settings.echo_canceller.enabled = config.echoCancellation;
  settings.echo_canceller.mobile_mode = false;
  settings.high_pass_filter.enabled = config.highPassFilter;
  settings.noise_suppression.enabled = config.noiseSuppression;
  settings.noise_suppression.level = suppressionLevel( config.noiseSuppressionLevel );
  // AGC2's digital gain only: the analog controller would drive a mixer volume that Qt does not give.
  settings.gain_controller1.enabled = false;
  settings.gain_controller2.enabled = config.gainControl;
  settings.gain_controller2.adaptive_digital.enabled = config.gainControl;
  settings.gain_controller2.adaptive_digital.initial_gain_db = static_cast<float>( config.gainControlInitialDb );
  settings.gain_controller2.adaptive_digital.max_gain_db = static_cast<float>( std::max( config.gainControlInitialDb, config.gainControlMaxDb ) );
  mp_apm->apm = webrtc::AudioProcessingBuilder().SetConfig( settings ).Create();
  if( !mp_apm->apm )
  {
    qCWarning( lcCallProcessor ) << "WebRtcAudioProcessor: the library did not start: the call goes on unprocessed";
    mp_apm.reset();
    return;
  }
  qCDebug( lcCallProcessor ) << "WebRtcAudioProcessor:" << qPrintable( QString::fromStdString( mp_apm->apm->GetConfig().ToString() ) );
}

WebRtcAudioProcessor::~WebRtcAudioProcessor() = default;

bool WebRtcAudioProcessor::isWanted( const CallConfig& config ) noexcept
{
  return config.humFilter || config.echoCancellation || config.highPassFilter || config.noiseSuppression || config.gainControl;
}

QString WebRtcAudioProcessor::libraryName()
{
  const QString version = QStringLiteral( BEEBEEP_WEBRTC_APM_VERSION );
  return version.isEmpty() ? QStringLiteral( "webrtc-apm" ) : QStringLiteral( "webrtc-apm %1" ).arg( version );
}

void WebRtcAudioProcessor::processCapture( std::span<float> chunk )
{
  if( !mp_apm || chunk.size() != static_cast<size_t>( AudioPipelineFormat::c_chunkFrames ) )
    return;
  const double started = monotonicMsecsPrecise();
  // Told before every chunk: the library asks it so whenever the canceller runs.
  if( m_echoCancellation )
    mp_apm->apm->set_stream_delay_ms( m_delayMsecs );
  noteEnergy( m_inEnergy, meanSquare( chunk ) );
  if( m_humFilter )
    m_humFilter->process( chunk );
  float* channel = chunk.data();
  const int result = mp_apm->apm->ProcessStream( &channel, mp_apm->stream, mp_apm->stream, &channel );
  noteEnergy( m_outEnergy, meanSquare( chunk ) );
  if( result != webrtc::AudioProcessing::kNoError && m_errors++ % 500 == 0 )
    qCWarning( lcCallProcessor ) << "WebRtcAudioProcessor: the microphone's chunk was refused, error" << result << "(" << m_errors << "so far)";
  noteCost( m_captureCostMsecs, monotonicMsecsPrecise() - started );
}

void WebRtcAudioProcessor::processRender( std::span<float> chunk )
{
  if( !mp_apm || chunk.size() != static_cast<size_t>( AudioPipelineFormat::c_chunkFrames ) )
    return;
  const double started = monotonicMsecsPrecise();
  float* channel = chunk.data();
  const int result = mp_apm->apm->ProcessReverseStream( &channel, mp_apm->stream, mp_apm->stream, &channel );
  if( result != webrtc::AudioProcessing::kNoError && m_errors++ % 500 == 0 )
    qCWarning( lcCallProcessor ) << "WebRtcAudioProcessor: the speaker's chunk was refused, error" << result << "(" << m_errors << "so far)";
  noteCost( m_renderCostMsecs, monotonicMsecsPrecise() - started );
}

void WebRtcAudioProcessor::setStreamDelayMsecs( int delay_msecs )
{
  m_delayMsecs = std::max( 0, delay_msecs );
}

void WebRtcAudioProcessor::reset()
{
  if( mp_apm )
    mp_apm->apm->Initialize();
  if( m_humFilter )
    m_humFilter->rearm();
  m_captureCostMsecs.clear();
  m_renderCostMsecs.clear();
  m_inEnergy.clear();
  m_outEnergy.clear();
}

void WebRtcAudioProcessor::captureDeviceChanged()
{
  if( m_humFilter )
    m_humFilter->rearm();
}

QString WebRtcAudioProcessor::name() const
{
  return libraryName();
}

QVariantMap WebRtcAudioProcessor::statistics() const
{
  QVariantMap map;
  if( !mp_apm )
    return map;
  const webrtc::AudioProcessingStats stats = mp_apm->apm->GetStatistics();
  if( stats.echo_return_loss_enhancement )
    map.insert( QStringLiteral( "aecErleDb" ), *stats.echo_return_loss_enhancement );
  if( stats.echo_return_loss )
    map.insert( QStringLiteral( "aecErlDb" ), *stats.echo_return_loss );
  if( stats.delay_ms )
    map.insert( QStringLiteral( "aecDelayMsecs" ), *stats.delay_ms );
  if( stats.divergent_filter_fraction )
    map.insert( QStringLiteral( "aecDivergentFraction" ), *stats.divergent_filter_fraction );
  map.insert( QStringLiteral( "processorDelayHintMsecs" ), m_delayMsecs );
  map.insert( QStringLiteral( "processorCaptureP50Msecs" ), audioPercentile( m_captureCostMsecs, 50 ) );
  map.insert( QStringLiteral( "processorCaptureP99Msecs" ), audioPercentile( m_captureCostMsecs, 99 ) );
  map.insert( QStringLiteral( "processorRenderP99Msecs" ), audioPercentile( m_renderCostMsecs, 99 ) );
  map.insert( QStringLiteral( "processorErrors" ), m_errors );
  map.insert( QStringLiteral( "processorInDbfs" ), meanDbfs( m_inEnergy ) );
  map.insert( QStringLiteral( "processorOutDbfs" ), meanDbfs( m_outEnergy ) );
  map.insert( QStringLiteral( "humMainsHz" ), m_humFilter ? m_humFilter->mainsHz() : 0.0 );
  return map;
}
