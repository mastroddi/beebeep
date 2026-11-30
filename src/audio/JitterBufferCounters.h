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

#ifndef MM_JITTERBUFFERCOUNTERS_H
#define MM_JITTERBUFFERCOUNTERS_H

#include <QtGlobal>

/**
 * @brief What a JitterBuffer has seen and done, for a call's statistics and the tests.
 */
struct JitterBufferCounters
{
  qint64 received = 0;        ///< Every frame inserted, late and duplicate ones included.
  qint64 played = 0;          ///< Frames handed out as Frame.
  qint64 late = 0;            ///< Arrived after their turn: dropped.
  qint64 duplicate = 0;       ///< Arrived twice while held: the second dropped.
  qint64 reordered = 0;       ///< Arrived after a later one, still in time: put in place.
  qint64 recovered = 0;       ///< Lost, rebuilt from the next frame's redundancy (Recover).
  qint64 concealed = 0;       ///< Lost or not yet there at their turn, with nothing to rebuild them from (Conceal).
  qint64 stretched = 0;       ///< Conceals added with nothing lost, to grow a buffer left a frame short of its target.
  qint64 droppedForDelay = 0; ///< Played over to bring an overfull buffer back to its target.
  qint64 overflowed = 0;      ///< Dropped because the buffer held its most frames.
  qint64 resynced = 0;        ///< Gaps too long to conceal, jumped over.
  qint64 restarts = 0;        ///< Starts after falling silent.
  qint64 clockJumps = 0;      ///< Times the sender's clock jumped and the statistics started again.
  qint64 pathChanges = 0;     ///< Times the frames' path changed and the statistics started again (restartStatistics()).
  int targetMsecs = 0;        ///< The delay the buffer aims at now.
  int depthMsecs = 0;         ///< The delay the buffer holds now.
};

#endif // MM_JITTERBUFFERCOUNTERS_H
