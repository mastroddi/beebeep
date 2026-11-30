# ######################################################################
#
# BeeBEEP
#
# Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
#
# Copyright (C) 2010-2026 Marco Mastroddi
# SPDX-License-Identifier: GPL-3.0-only
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
# General Public License for more details. You should have received a
# copy of it along with this program (LICENSE); if not, see
# <https://www.gnu.org/licenses/>.
#
# Author: Marco Mastroddi <https://www.marcomastroddi.com>
#
# ######################################################################
#
# beebeep-audio: the audio stack the voice notes and the call plugin share --
# capture and playback behind interfaces (Qt Multimedia's adapters and the
# synthetic pair the tests and the measurements use), the resampler, Opus
# frames in and out, the Ogg/Opus file, the level meter, the jitter buffer,
# the processor's interface with its pass-through, and the two pipelines
# that send and receive frames over a channel named by an interface.
#
# **Deliberately STATIC and without core**: the call plugin links it and
# must never link core; BeeBEEP links it for the voice notes. Qt Core and
# Multimedia, libopus and libogg only -- the echo canceller is the plugin's.
#
# ######################################################################

set(BEEBEEP_AUDIO_SOURCES
  AudioCaptureBackendInterface.h
  AudioClock.h
  AudioFrameChannelInterface.h
  AudioLevelMeter.h
  AudioLevelMeter.cpp
  AudioCodec.h
  AudioCodecDuration.h
  AudioCodecDuration.cpp
  AudioMediaFrame.h
  AudioMediaFrame.cpp
  AudioPipelineFormat.h
  AudioPercentile.h
  AudioPlaybackBackendInterface.h
  AudioPlayoutConfig.h
  AudioPlayout.h
  AudioPlayout.cpp
  AudioProcessorInterface.h
  AudioPullDevice.h
  AudioPullDevice.cpp
  AudioReceivePipeline.h
  AudioReceivePipeline.cpp
  AudioResampler.h
  AudioResampler.cpp
  AudioSampleConverter.h
  AudioSampleConverter.cpp
  AudioSendPipeline.h
  AudioSendPipeline.cpp
  ChirpMarkDetector.h
  ChirpMarkDetector.cpp
  ChirpMark.h
  ChirpMark.cpp
  HumNotchFilter.h
  HumNotchFilter.cpp
  JitterBufferConfig.h
  JitterBufferConfig.cpp
  JitterBufferCounters.h
  JitterBuffer.h
  JitterBuffer.cpp
  OggOpusReader.h
  OggOpusReader.cpp
  OggOpusStream.h
  OggOpusWriter.h
  OggOpusWriter.cpp
  OpusEncoderConfig.h
  OpusEncoderConfig.cpp
  OpusFrameDecoder.h
  OpusFrameDecoder.cpp
  OpusFrameEncoder.h
  OpusFrameEncoder.cpp
  PassThroughAudioProcessor.h
  PassThroughAudioProcessor.cpp
  PlayoutClock.h
  PlayoutClock.cpp
  QtAudioCaptureBackend.h
  QtAudioCaptureBackend.cpp
  QtAudioPlaybackBackend.h
  QtAudioPlaybackBackend.cpp
  SmartDeviceBuffer.h
  SmartDeviceBuffer.cpp
  SmartPlayoutFill.h
  SmartPlayoutFill.cpp
  SpscRing.h
  SyntheticAudioSink.h
  SyntheticAudioSink.cpp
  SyntheticAudioSource.h
  SyntheticAudioSource.cpp
  SyntheticEchoPath.h
  SyntheticEchoPath.cpp
  SyntheticVoiceSignal.h
  SyntheticVoiceSignal.cpp
  VoiceNoteTranscoder.h
  VoiceNoteTranscoder.cpp
  WavFileWriter.h
  WavFileWriter.cpp
  WavReader.h
  WavReader.cpp
)

qt_add_library(beebeep-audio STATIC ${BEEBEEP_AUDIO_SOURCES})
beebeep_target_warnings(beebeep-audio)
target_include_directories(beebeep-audio PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(beebeep-audio
  PUBLIC
    Qt6::Core
    Qt6::Multimedia
    beebeep-audio-device
  PRIVATE
    BeebeepAudio::Opus
    BeebeepAudio::Ogg
)
# A shared plugin links this static library into itself, and offers none of
# it to the rest of the process: nothing outside the library that links it
# calls in (the call plugin's own --exclude-libs takes what visibility
# cannot, the standard library's templates instantiated here).
set_target_properties(beebeep-audio PROPERTIES
  POSITION_INDEPENDENT_CODE ON
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
)
