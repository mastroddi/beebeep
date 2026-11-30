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

#ifndef MM_OGGOPUSSTREAM_H
#define MM_OGGOPUSSTREAM_H

#include <QByteArray>
#include <QList>

/**
 * @brief What an Ogg/Opus stream holds once read (OggOpusReader): its header's numbers and its audio packets, in order.
 */
struct OggOpusStream
{
  /** @brief OpusHead's version byte; 1 today, a reader takes any 0-15 (RFC 7845). */
  int version = 0;
  int channelCount = 0;

  /** @brief Samples at 48 kHz to drop from the decoded start. */
  int preSkip = 0;

  /** @brief The rate of the original input, informative only: Opus always decodes at 48 kHz here. */
  quint32 inputSampleRate = 0;

  /** @brief Q7.8 decibels to apply on output. */
  qint16 outputGain = 0;

  int channelMappingFamily = 0;
  QByteArray vendor;
  QList<QByteArray> packets;

  /** @brief The last page's granule position: pre-skip plus the samples the stream really holds. */
  qint64 finalGranulePosition = 0;

  /** @brief The samples the stream holds at 48 kHz, pre-skip and end padding taken away. */
  [[nodiscard]] qint64 sampleCount() const noexcept { return finalGranulePosition > preSkip ? finalGranulePosition - preSkip : 0; }
};

#endif // MM_OGGOPUSSTREAM_H
