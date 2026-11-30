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

#include "LegacyVoiceConverter.h"
#include "ChatMessageAttachment.h"
#include "VoiceNoteTranscoder.h"
#include "VoiceWaveformBuilder.h"

QByteArray LegacyVoiceConverter::toLegacyWav( const QByteArray& note ) const
{
  return VoiceNoteTranscoder::oggOpusToWav( note );
}

QByteArray LegacyVoiceConverter::fromLegacyWav( const QByteArray& wav, QByteArray* waveform, qint64* duration_ms ) const
{
  VoiceWaveformBuilder builder( ChatMessageAttachment::c_maxVoiceWaveformBars );
  qint64 frames = 0;
  int rate = 0;
  const QByteArray note = VoiceNoteTranscoder::wavToOggOpus( wav, [ &builder, &frames, &rate ]( std::span<const float> samples, int sample_rate )
  {
    builder.addSamples( samples, sample_rate );
    frames = static_cast<qint64>( samples.size() );
    rate = sample_rate;
  } );
  if( note.isEmpty() )
    return note;
  if( waveform )
    *waveform = builder.build();
  if( duration_ms && rate > 0 )
    *duration_ms = frames * 1000 / rate;
  return note;
}
