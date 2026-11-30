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

#ifndef MM_SMARTCALLBITRATE_H
#define MM_SMARTCALLBITRATE_H

#include "CallConfig.h"

#include <QList>

/**
 * @brief Adapts the call's encoder to what the far end hears: random loss raises the protection, a queue lowers the bitrate.
 *
 * Fed with each Stats the far end sends (cumulative frames received, lost,
 * late, and its jitter buffer's target). Over the latest
 * bitrateWindowMsecs, loss is (lost + late) / (received + lost): late
 * frames were thrown away as surely as lost ones.
 *
 * **Random loss is answered by protection, not by fewer bits**: at 20 ms
 * the packet rate is 50 a second whatever the bitrate, and each packet
 * carries 55 bytes of IP and UDP (28), the channel's header (8), its
 * timestamp (2), the voice frame's prefix (1) and the tag (16) around 30 to
 * 60 bytes of voice, so going from 24 to 12 kbit/s saves a quarter of the bytes and
 * none of the packets a weak Wi-Fi drops. The loss percentage the encoder
 * protects against (in-band FEC) follows the measure: up at once, down only
 * after bitrateUpHoldMsecs. **Over TCP it is 0**: nothing is lost there,
 * and FEC would only cost bits.
 *
 * **A queue is answered by fewer bits** (GCC's split): a jitter target
 * reaching bitrateDownTargetMsecs (the voice waits behind something), or a
 * loss so heavy it is a queue overflowing (bitrateDownLossPercent), takes
 * the bitrate down to bitrateDownPercent of itself, at most once per
 * bitrateDownGapMsecs, never below bitrateMinBps. **It comes back slowly**:
 * bitrateUpStepBps after each bitrateUpHoldMsecs of clean windows, never
 * above the configured bitrateBps. **The queue's sign waits for the packet
 * time** (SmartCallPacketTime): while it can still lengthen the packets, a
 * queue lowers nothing here (may_lower_on_queue false) -- fewer packets
 * first, then fewer bits. **The loss's sign never waits**: a link that loses
 * a tenth needs fewer bytes too, and the packet time moves shorter on loss.
 *
 * **Nothing changes before a window is full**, nor when the far end sends no
 * Stats: the configured numbers, as before. Counters going backwards (the
 * far end restarted them) start a new window.
 */
class SmartCallBitrate
{
public:
  explicit SmartCallBitrate( const CallConfig& config );

  /**
   * @brief One Stats of the far end at now_msecs (a monotonic clock), its counters cumulative.
   * @param now_msecs When the Stats arrived, on a monotonic clock in milliseconds.
   * @param received The frames the far end has received, a running total.
   * @param lost The frames the far end never received, a running total.
   * @param late The frames the far end received after their turn to play and threw away, a running total.
   * @param target_msecs The far end's jitter buffer target delay now, in milliseconds.
   * @param may_lower_on_queue False while the packet time still answers a queue: then a queue alone lowers nothing (nor is the window clean).
   * @return True when bitrateBps() or lossPercent() changed.
   */
  bool addStats( qint64 now_msecs, qint64 received, qint64 lost, qint64 late, int target_msecs, bool may_lower_on_queue = true );

  /**
   * @brief The path changed: a new window; the protection follows the path at once, the bitrate stays.
   * @return True when lossPercent() changed.
   */
  bool setOverTcp( bool over_tcp );

  /** @brief The bitrate the encoder targets now. */
  [[nodiscard]] int bitrateBps() const noexcept { return m_bitrateBps; }

  /** @brief The loss the encoder protects against now, 0 to 30 %. */
  [[nodiscard]] int lossPercent() const noexcept { return m_lossPercent; }

private:
  /** @brief Cumulative counters at one moment. */
  struct Sample
  {
    qint64 atMsecs = 0;
    qint64 received = 0;
    qint64 lost = 0;
    qint64 late = 0;
    int targetMsecs = 0;
  };

  /** @brief The protection on UDP when nothing is measured: the configured one. */
  [[nodiscard]] int restingLossPercent() const noexcept;

  /** @brief Clears the window and the holds. */
  void restart();

  CallConfig m_config;
  QList<Sample> m_samples;          ///< The latest window, plus the last sample before it as the base
  bool m_overTcp = false;
  int m_bitrateBps = 0;
  int m_lossPercent = 0;
  qint64 m_lastDownMsecs = -1;      ///< The last step down, -1 before any
  qint64 m_cleanSinceMsecs = -1;    ///< Every window clean since then, -1 while the latest was not
  qint64 m_lowerLossSinceMsecs = -1; ///< The measure below the protection since then, -1 while it was not
};

#endif // MM_SMARTCALLBITRATE_H
