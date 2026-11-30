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

#include "CallConfig.h"

#include <algorithm>

namespace
{

int number( const CallConfig::Lookup& lookup, const char* key, int default_value, int lowest, int highest )
{
  bool ok = false;
  const int value = lookup( QLatin1String( key ), default_value ).toInt( &ok );
  return std::clamp( ok ? value : default_value, lowest, highest );
}

bool flag( const CallConfig::Lookup& lookup, const char* key, bool default_value )
{
  const QVariant value = lookup( QLatin1String( key ), default_value );
  const QString word = value.toString().trimmed().toLower();
  if( word == QLatin1String( "true" ) || word == QLatin1String( "yes" ) || word == QLatin1String( "on" ) || word == QLatin1String( "1" ) )
    return true;
  if( word == QLatin1String( "false" ) || word == QLatin1String( "no" ) || word == QLatin1String( "off" ) || word == QLatin1String( "0" ) )
    return false;
  return default_value;
}

} // namespace

QString CallConfig::deviceBufferKey( bool microphone, const QByteArray& device_id )
{
  return QStringLiteral( "deviceBufferMsecs/%1/%2" )
    .arg( microphone ? QStringLiteral( "microphone" ) : QStringLiteral( "speaker" ),
          QString::fromLatin1( device_id.toBase64( QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals ) ) );
}

CallConfig CallConfig::fromSettings( const Lookup& lookup )
{
  CallConfig config;
  if( !lookup )
    return config;
  config.encoder.bitrateBps = number( lookup, "bitrateBps", config.encoder.bitrateBps, OpusEncoderConfig::c_minBitrateBps, OpusEncoderConfig::c_maxBitrateBps );
  config.encoder.frameMsecs = number( lookup, "frameMsecs", config.encoder.frameMsecs, 10, 60 );
  config.encoder.complexity = number( lookup, "complexity", config.encoder.complexity, 0, 10 );
  config.encoder.inbandFec = flag( lookup, "inbandFec", config.encoder.inbandFec );
  config.encoder.expectedLossPercent = number( lookup, "expectedLossPercent", config.encoder.expectedLossPercent, 0, 30 );
  config.encoder.dtx = flag( lookup, "dtx", config.encoder.dtx );
  config.encoder = config.encoder.clamped();
  config.decoderComplexity = number( lookup, "decoderComplexity", config.decoderComplexity, 0, 10 );

  config.jitter.minMsecs = number( lookup, "jitterMinMsecs", config.jitter.minMsecs, 20, 500 );
  config.jitter.initialMsecs = number( lookup, "jitterInitialMsecs", config.jitter.initialMsecs, 20, 500 );
  config.jitter.maxMsecs = number( lookup, "jitterMaxMsecs", config.jitter.maxMsecs, 20, 500 );
  config.jitter.windowFrames = number( lookup, "jitterWindowFrames", config.jitter.windowFrames, 20, 1000 );
  config.jitter.lowerStepMsecs = number( lookup, "jitterLowerStepMsecs", config.jitter.lowerStepMsecs, 1, 100 );
  config.jitter.lowerAfterMsecs = number( lookup, "jitterLowerAfterMsecs", config.jitter.lowerAfterMsecs, 100, 10000 );
  config.jitter.dropAboveMsecs = number( lookup, "jitterDropAboveMsecs", config.jitter.dropAboveMsecs, 0, 500 );
  config.jitter.dropAfterMsecs = number( lookup, "jitterDropAfterMsecs", config.jitter.dropAfterMsecs, 0, 10000 );
  config.jitter.maxConcealFrames = number( lookup, "jitterMaxConcealFrames", config.jitter.maxConcealFrames, 1, 50 );
  config.jitter.maxFrames = number( lookup, "jitterMaxFrames", config.jitter.maxFrames, 10, 500 );
  config.jitter.clockJumpMsecs = number( lookup, "jitterClockJumpMsecs", config.jitter.clockJumpMsecs, 200, 60000 );
  // The far end's frames are as long as ours: the Hello agrees on one duration.
  config.jitter.frameMsecs = config.encoder.frameMsecs;
  config.jitter = config.jitter.clamped();

  config.captureBufferMsecs = number( lookup, "captureBufferMsecs", config.captureBufferMsecs, 10, c_maxDeviceBufferMsecs );
  config.playbackBufferMsecs = number( lookup, "playbackBufferMsecs", config.playbackBufferMsecs, 10, c_maxDeviceBufferMsecs );
  config.measureMediaLag = flag( lookup, "measureMediaLag", config.measureMediaLag );
  config.adaptiveBuffer = flag( lookup, "adaptiveBuffer", config.adaptiveBuffer );
  config.adaptiveBufferFirstWindowMsecs = number( lookup, "adaptiveBufferFirstWindowMsecs", config.adaptiveBufferFirstWindowMsecs, 250, 60000 );
  config.adaptiveBufferWindowMsecs = number( lookup, "adaptiveBufferWindowMsecs", config.adaptiveBufferWindowMsecs, 1000, 60000 );
  config.adaptiveBufferBelowPercent = number( lookup, "adaptiveBufferBelowPercent", config.adaptiveBufferBelowPercent, 10, 99 );
  config.adaptiveBufferMinDeliveries = number( lookup, "adaptiveBufferMinDeliveries", config.adaptiveBufferMinDeliveries, 2, 50 );
  config.adaptiveBufferBurstGapMsecs = number( lookup, "adaptiveBufferBurstGapMsecs", config.adaptiveBufferBurstGapMsecs, 0, 20 );
  config.playout.tickMsecs = number( lookup, "playoutTickMsecs", config.playout.tickMsecs, 5, 20 );
  config.playout.ringMsecs = number( lookup, "playoutRingMsecs", config.playout.ringMsecs, 100, 2000 );
  config.playout.marginMsecs = number( lookup, "playoutMarginMsecs", config.playout.marginMsecs, 0, 50 );
  config.playout.windowMsecs = number( lookup, "playoutWindowMsecs", config.playout.windowMsecs, 500, 10000 );
  config.playout = config.playout.clamped();
  config.echoCancellation = flag( lookup, "echoCancellation", config.echoCancellation );
  config.humFilter = flag( lookup, "humFilter", config.humFilter );
  config.highPassFilter = flag( lookup, "highPassFilter", config.highPassFilter );
  config.noiseSuppression = flag( lookup, "noiseSuppression", config.noiseSuppression );
  config.noiseSuppressionLevel = number( lookup, "noiseSuppressionLevel", config.noiseSuppressionLevel, 0, 3 );
  config.gainControl = flag( lookup, "gainControl", config.gainControl );
  config.gainControlInitialDb = number( lookup, "gainControlInitialDb", config.gainControlInitialDb, 0, 30 );
  config.gainControlMaxDb = number( lookup, "gainControlMaxDb", config.gainControlMaxDb, 0, 50 );
  const QString backend = lookup( QStringLiteral( "audioBackend" ), config.audioBackend ).toString().trimmed().toLower();
  config.audioBackend = backend == QLatin1String( "synthetic" ) ? backend : QStringLiteral( "qt" );
  // The synthetic backend measures by its marks, which need VBR: hard CBR codes a 30 ms chirp too coarsely to correlate. Opus's delay
  // (frame and look-ahead) is the same in both, so the delay measured is the one shipped; vbr=0 still forces CBR there.
  const bool marks_measured = config.audioBackend == QLatin1String( "synthetic" );
  config.encoder.vbr = flag( lookup, "vbr", marks_measured || config.encoder.vbr );
  config.markIntervalMsecs = number( lookup, "markIntervalMsecs", config.markIntervalMsecs, 200, 60000 );
  config.syntheticPullFrames = number( lookup, "syntheticPullFrames", config.syntheticPullFrames, 0, 32768 );
  config.syntheticCaptureFrames = number( lookup, "syntheticCaptureFrames", config.syntheticCaptureFrames, 0, 32768 );
  config.syntheticTalkDbfs = number( lookup, "syntheticTalkDbfs", config.syntheticTalkDbfs, -120, 0 );
  config.syntheticTalkTurn = number( lookup, "syntheticTalkTurn", config.syntheticTalkTurn, 0, 2 );
  config.syntheticTalkTurnMsecs = number( lookup, "syntheticTalkTurnMsecs", config.syntheticTalkTurnMsecs, 200, 60000 );
  config.syntheticTalkOverlapMsecs = number( lookup, "syntheticTalkOverlapMsecs", config.syntheticTalkOverlapMsecs, 0, 5000 );
  config.syntheticEchoMsecs = number( lookup, "syntheticEchoMsecs", config.syntheticEchoMsecs, 0, 1000 );
  config.syntheticEchoGainDb = number( lookup, "syntheticEchoGainDb", config.syntheticEchoGainDb, -60, 0 );
  config.syntheticHumDbfs = number( lookup, "syntheticHumDbfs", config.syntheticHumDbfs, -120, 0 );
  config.syntheticNoiseDbfs = number( lookup, "syntheticNoiseDbfs", config.syntheticNoiseDbfs, -120, 0 );
  config.statsIntervalMsecs = number( lookup, "statsIntervalMsecs", config.statsIntervalMsecs, 500, 60000 );
  config.pathLostEndSecs = number( lookup, "pathLostEndSecs", config.pathLostEndSecs, 1, 120 );
  config.deviceRestartMax = number( lookup, "deviceRestartMax", config.deviceRestartMax, 0, 20 );
  config.deviceRestartWindowMsecs = number( lookup, "deviceRestartWindowMsecs", config.deviceRestartWindowMsecs, 1000, 120000 );
  config.qualityWindowMsecs = number( lookup, "qualityWindowMsecs", config.qualityWindowMsecs, 2000, 60000 );
  config.qualityFairConcealedPercent = number( lookup, "qualityFairConcealedPercent", config.qualityFairConcealedPercent, 0, 100 );
  config.qualityPoorConcealedPercent = number( lookup, "qualityPoorConcealedPercent", config.qualityPoorConcealedPercent, config.qualityFairConcealedPercent, 100 );
  config.qualityFairTargetMsecs = number( lookup, "qualityFairTargetMsecs", config.qualityFairTargetMsecs, 20, 1000 );
  config.qualityPoorTargetMsecs = number( lookup, "qualityPoorTargetMsecs", config.qualityPoorTargetMsecs, config.qualityFairTargetMsecs, 1000 );
  config.qualityRecoverMsecs = number( lookup, "qualityRecoverMsecs", config.qualityRecoverMsecs, 0, 60000 );
  config.bitrateAdapt = flag( lookup, "bitrateAdapt", config.bitrateAdapt );
  config.bitrateMinBps = number( lookup, "bitrateMinBps", config.bitrateMinBps, OpusEncoderConfig::c_minBitrateBps, OpusEncoderConfig::c_maxBitrateBps );
  config.bitrateWindowMsecs = number( lookup, "bitrateWindowMsecs", config.bitrateWindowMsecs, 2000, 60000 );
  config.bitrateDownLossPercent = number( lookup, "bitrateDownLossPercent", config.bitrateDownLossPercent, 1, 100 );
  config.bitrateDownTargetMsecs = number( lookup, "bitrateDownTargetMsecs", config.bitrateDownTargetMsecs, 20, 1000 );
  config.bitrateDownPercent = number( lookup, "bitrateDownPercent", config.bitrateDownPercent, 10, 95 );
  config.bitrateDownGapMsecs = number( lookup, "bitrateDownGapMsecs", config.bitrateDownGapMsecs, 0, 60000 );
  config.bitrateUpLossPercent = number( lookup, "bitrateUpLossPercent", config.bitrateUpLossPercent, 0, 100 );
  config.bitrateUpTargetMsecs = number( lookup, "bitrateUpTargetMsecs", config.bitrateUpTargetMsecs, 20, 1000 );
  config.bitrateUpHoldMsecs = number( lookup, "bitrateUpHoldMsecs", config.bitrateUpHoldMsecs, 0, 120000 );
  config.bitrateUpStepBps = number( lookup, "bitrateUpStepBps", config.bitrateUpStepBps, 500, 16000 );
  config.packetTimeAdapt = flag( lookup, "packetTimeAdapt", config.packetTimeAdapt );
  config.packetTimeMaxMsecs = number( lookup, "packetTimeMaxMsecs", config.packetTimeMaxMsecs, 20, 60 );
  config.packetTimeStepMsecs = number( lookup, "packetTimeStepMsecs", config.packetTimeStepMsecs, 20, 40 );
  config.packetTimeWindowMsecs = number( lookup, "packetTimeWindowMsecs", config.packetTimeWindowMsecs, 2000, 60000 );
  config.packetTimeLongerQueueMsecs = number( lookup, "packetTimeLongerQueueMsecs", config.packetTimeLongerQueueMsecs, 20, 1000 );
  config.packetTimeShorterLossPercent = number( lookup, "packetTimeShorterLossPercent", config.packetTimeShorterLossPercent, 1, 100 );
  config.packetTimeCalmQueueMsecs = number( lookup, "packetTimeCalmQueueMsecs", config.packetTimeCalmQueueMsecs, 0, 1000 );
  config.packetTimeHoldMsecs = number( lookup, "packetTimeHoldMsecs", config.packetTimeHoldMsecs, 0, 120000 );
  config.packetTimeHoldMaxMsecs = number( lookup, "packetTimeHoldMaxMsecs", config.packetTimeHoldMaxMsecs, 0, 600000 );
  config.pttBitrateBps = number( lookup, "pttBitrateBps", config.pttBitrateBps, OpusEncoderConfig::c_minBitrateBps, OpusEncoderConfig::c_maxBitrateBps );
  config.pttFrameMsecs = number( lookup, "pttFrameMsecs", config.pttFrameMsecs, 20, 60 );
  config.pttFrameMsecs = config.pttFrameMsecs >= 60 ? 60 : config.pttFrameMsecs >= 40 ? 40 : 20;
  config.pttFramesPerMessage = number( lookup, "pttFramesPerMessage", config.pttFramesPerMessage, 1, 8 );
  config.pttJitterInitialMsecs = number( lookup, "pttJitterInitialMsecs", config.pttJitterInitialMsecs, 20, 500 );
  config.pttJitterMinMsecs = number( lookup, "pttJitterMinMsecs", config.pttJitterMinMsecs, 20, 500 );
  config.pttJitterMaxMsecs = number( lookup, "pttJitterMaxMsecs", config.pttJitterMaxMsecs, 20, 500 );
  config.pttMaxConcealFrames = number( lookup, "pttMaxConcealFrames", config.pttMaxConcealFrames, 1, 50 );
  config.pttBurstIdleMsecs = number( lookup, "pttBurstIdleMsecs", config.pttBurstIdleMsecs, 200, 10000 );
  return config;
}
