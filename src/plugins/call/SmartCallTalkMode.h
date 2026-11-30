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

#ifndef MM_SMARTCALLTALKMODE_H
#define MM_SMARTCALLTALKMODE_H

#include "LiveChannelPath.h"
#include "PluginParticipantPath.h"

/**
 * @brief Decides how the two sides of a call talk from the path between them: both at once, or one at a time (push-to-talk).
 *
 * | path                                    | chosen by hand | way                |
 * |-----------------------------------------|----------------|--------------------|
 * | the live channel reaches (UDP, TCP)     | no             | Duplex, as always  |
 * | the live channel reaches                | push-to-talk   | PushToTalkLive     |
 * | no live channel, Bluetooth one hop      | --             | PushToTalkData     |
 * | no live channel, a relay or no path     | --             | None: no audio     |
 *
 * **Bluetooth is push-to-talk over the plugin's data**: no live channel
 * reaches across it, and one voice at a time in 60 ms frames is what a
 * Bluetooth link carries well. **Only once the far end's Hello arrived**:
 * before it nothing says the far end is there to hear. **A relay never
 * carries the voice** (the voice mode's relayAllowed is false): continuous
 * traffic through another user's device waits for a cap on it.
 *
 * **The way changes in place**, never a new ring: the sentence to say is
 * notice()'s.
 */
class SmartCallTalkMode
{
public:
  /** @brief How the voice goes. Explicit values: a Floor message carries it (CallControlPayload). */
  enum class Way : quint8
  {
    None = 0,           ///< No audio path: the call's no-path timer runs
    Duplex = 1,         ///< Both at once over the live channel
    PushToTalkLive = 2, ///< One at a time over the live channel: chosen by hand on a direct path
    PushToTalkData = 3, ///< One at a time over the plugin's data: the Bluetooth path
    NumWays
  };

  /** @brief What the window says at a change of way. */
  enum class Notice
  {
    None,     ///< Nothing to say
    WeakPath, ///< "Weak connection: hold to talk"
    PathBack  ///< "Connection back: talk freely"
  };

  /**
   * @brief The way for a path.
   * @param kind The path's kind to the far end.
   * @param channel The live channel's path to it.
   * @param far_end_hello True once the far end's Hello arrived.
   * @param push_to_talk_chosen True when the person chose push-to-talk on a direct path.
   */
  [[nodiscard]] static Way decide( PluginParticipantPath::Kind kind, LiveChannelPath channel, bool far_end_hello, bool push_to_talk_chosen ) noexcept;

  /** @brief The sentence for a change from \p before to \p after: a weak path forcing push-to-talk, or its end. A change by hand says nothing. */
  [[nodiscard]] static Notice notice( Way before, Way after ) noexcept;

  /** @brief True for both push-to-talk ways. */
  [[nodiscard]] static bool isPushToTalk( Way way ) noexcept;
};

#endif // MM_SMARTCALLTALKMODE_H
