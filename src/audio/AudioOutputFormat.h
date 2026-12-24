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

#ifndef MM_AUDIOOUTPUTFORMAT_H
#define MM_AUDIOOUTPUTFORMAT_H

#include <QAudioDevice>
#include <QAudioFormat>

/**
 * @class AudioOutputFormat
 * @brief The format a sound is played in on a speaker: the rate and sample format asked for, the speaker's own channels.
 *
 * Every player of a mono sound (the ring, the speaker's test, a call's
 * voice) opens its speaker through forDevice() and writes the same sample
 * to each channel; what it makes or processes before the speaker stays
 * mono.
 *
 * **Deliberately the speaker's own channel count, never mono**: Windows
 * takes a mono stream as the front centre; on a speaker set up as 5.1 or
 * 7.1 that is the centre channel alone, silent where no centre speaker is
 * connected, while the system calls the format supported and plays it to
 * the end without an error. The speaker's own count is its mix format's
 * (`QAudioDevice::preferredFormat()`), which the system takes as it is.
 */
class AudioOutputFormat
{
public:
  /**
   * @brief sample_rate and sample_format with the channel count of preferred, the speaker's own format; mono when it has none.
   *
   * The whole rule on formats alone, so a test needs no speaker.
   */
  [[nodiscard]] static QAudioFormat wanted( int sample_rate, QAudioFormat::SampleFormat sample_format, const QAudioFormat& preferred );

  /**
   * @brief The format to open device in: wanted() when the device takes it, else the device's own format; wanted() in mono for no device.
   */
  [[nodiscard]] static QAudioFormat forDevice( const QAudioDevice& device, int sample_rate, QAudioFormat::SampleFormat sample_format );
};

#endif // MM_AUDIOOUTPUTFORMAT_H
