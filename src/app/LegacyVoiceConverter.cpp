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
#include "WavReader.h"

QByteArray LegacyVoiceConverter::toLegacyWav( const QByteArray& note ) const
{
  return VoiceNoteTranscoder::oggOpusToWav( note );
}

bool LegacyVoiceConverter::isTooLongForALegacyVoiceNote( const QByteArray& note ) const
{
  return VoiceNoteTranscoder::isLongerThanALegacyNote( note );
}

QByteArray LegacyVoiceConverter::fromLegacyWav( const QByteArray& wav, QByteArray* waveform, qint64* duration_ms ) const
{
  // The length from the bytes there, converted or not: never the 5.x's word for it.
  if( duration_ms )
    *duration_ms = WavReader( wav ).durationMs();
  VoiceWaveformBuilder builder( ChatMessageAttachment::c_maxVoiceWaveformBars );
  const QByteArray note = VoiceNoteTranscoder::wavToOggOpus( wav, [ &builder ]( std::span<const float> samples, int sample_rate )
  {
    builder.addSamples( samples, sample_rate );
  } );
  if( !note.isEmpty() && waveform )
    *waveform = builder.build();
  return note;
}
