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

#ifndef MM_SMARTCALLPACKETTIME_H
#define MM_SMARTCALLPACKETTIME_H

#include "CallConfig.h"

#include <QList>

/**
 * @brief Adapts the voice packet's duration to the network: a queue lengthens it, heavy random loss shortens it, a good path brings it back.
 *
 * Fed with each Stats the far end sends (cumulative frames received, lost,
 * late, and its jitter buffer's target), like SmartCallBitrate. Over the
 * latest packetTimeWindowMsecs, loss is (lost + late) / (received + lost),
 * and **the queue is the target less the packet's duration**: the far
 * end's target is a jitter quantile plus one packet, so a 60-ms stream
 * reads 40 ms higher than a 20-ms one with nothing queued, and without the
 * subtraction it would never come back.
 *
 * * **A queue** (packetTimeLongerQueueMsecs, 120 ms): one step longer, up
 *   to packetTimeMaxMsecs (20 -> 40 -> 60). A congested Wi-Fi or a phone's
 *   radio needs fewer packets; the bits per second barely move. **First**:
 *   SmartCallBitrate lowers the bitrate on a queue only once this class
 *   cannot lengthen any more (canLengthen()).
 * * **Heavy random loss with a calm queue** (packetTimeShorterLossPercent
 *   with the queue under packetTimeCalmQueueMsecs): one step shorter. A
 *   lost 60-ms packet is 60 ms of voice, and in-band FEC covers one frame
 *   back.
 * * **A good path** for the hold: one step back toward frameMsecs.
 * * **Hysteresis**: the window starts again after every change, so each
 *   decision reads only Stats taken after the last one. **The hold backs
 *   off** (GCC's and ANA's pattern): a step longer within twice the hold of
 *   a step back means the network undid it, so the next hold doubles, up to
 *   packetTimeHoldMaxMsecs; a step back followed by that long with no step
 *   longer brings it back to packetTimeHoldMsecs. A Wi-Fi that queues at
 *   20 ms and not at 40 settles at 40 instead of see-sawing.
 *
 * **Network facts only, never the voice** (RFC 6562's point): the inputs
 * are ratios of the far end's counters and its jitter target, so a silent
 * stretch -- far fewer packets under DTX -- decides as a spoken one with the
 * same network. There is deliberately no minimum packet count, which would
 * make silence decide differently.
 *
 * **Nothing changes** with packetTimeAdapt off, from a frameMsecs the steps
 * do not divide (10 ms), toward a far end whose Hello
 * did not say it follows any duration, before a window is full, nor when no
 * Stats come. Counters going backwards start a new window.
 */
class SmartCallPacketTime
{
public:
  explicit SmartCallPacketTime( const CallConfig& config );

  /** @brief The far end's Hello arrived: it reads each frame's duration; until then the start stays. */
  void setFarEndFollows();

  /**
   * @brief One Stats of the far end at now_msecs (a monotonic clock), its counters cumulative.
   * @return True when packetMsecs() changed.
   */
  bool addStats( qint64 now_msecs, qint64 received, qint64 lost, qint64 late, int target_msecs );

  /** @brief The duration the encoder sends now. */
  [[nodiscard]] int packetMsecs() const noexcept { return m_packetMsecs; }

  /** @brief Whether a queue can still be answered here: adapting, toward a far end that follows, below the longest. */
  [[nodiscard]] bool canLengthen() const noexcept;

  /** @brief The hold before the next step back, after its back-offs. */
  [[nodiscard]] qint64 holdMsecs() const noexcept { return m_holdMsecs; }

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

  /** @brief On, toward a far end that follows, from a start the steps land on encoder durations from (a 10-ms start never moves). */
  [[nodiscard]] bool adapting() const noexcept
  {
    return m_config.packetTimeAdapt && m_farEndFollows && m_startMsecs % m_config.packetTimeStepMsecs == 0;
  }
  void restart();
  void change( int packet_msecs );

  CallConfig m_config;
  int m_startMsecs;
  int m_packetMsecs;
  bool m_farEndFollows = false;
  QList<Sample> m_samples;          ///< The latest window, plus the last sample before it as the base
  qint64 m_cleanSinceMsecs = -1;    ///< Every window clean since then, -1 while the latest was not
  qint64 m_holdMsecs;               ///< packetTimeHoldMsecs, doubled by each undone step back
  qint64 m_lastBackMsecs = -1;      ///< The last step back toward the start (shorter), -1 before any
  qint64 m_lastLongerMsecs = -1;    ///< The last step longer, -1 before any
};

#endif // MM_SMARTCALLPACKETTIME_H
