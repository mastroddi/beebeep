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

#include "AudioCodecDuration.h"
#include "AudioCodec.h"
#include "AudioPipelineFormat.h"

#include <opus.h>

namespace AudioCodecDuration
{

int samplesOf( quint8 codec_value, const QByteArray& packet ) noexcept
{
  if( codec_value != static_cast<quint8>( AudioCodec::Opus ) || packet.isEmpty() )
    return 0;
  const int samples = opus_packet_get_nb_samples( reinterpret_cast<const unsigned char*>( packet.constData() ), static_cast<opus_int32>( packet.size() ),
                                                  AudioPipelineFormat::c_sampleRate );
  return samples >= c_minSamples && samples <= c_maxSamples ? samples : 0;
}

} // namespace AudioCodecDuration
