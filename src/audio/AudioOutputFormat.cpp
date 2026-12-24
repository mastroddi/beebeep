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

#include "AudioOutputFormat.h"

QAudioFormat AudioOutputFormat::wanted( int sample_rate, QAudioFormat::SampleFormat sample_format, const QAudioFormat& preferred )
{
  QAudioFormat format;
  format.setSampleRate( sample_rate );
  format.setChannelCount( preferred.channelCount() > 0 ? preferred.channelCount() : 1 );
  format.setSampleFormat( sample_format );
  return format;
}

QAudioFormat AudioOutputFormat::forDevice( const QAudioDevice& device, int sample_rate, QAudioFormat::SampleFormat sample_format )
{
  if( device.isNull() )
    return wanted( sample_rate, sample_format, QAudioFormat() );
  const QAudioFormat preferred = device.preferredFormat();
  const QAudioFormat format = wanted( sample_rate, sample_format, preferred );
  return device.isFormatSupported( format ) ? format : preferred;
}
