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

#ifndef MM_DEFAULTCHATCONFIG_H
#define MM_DEFAULTCHATCONFIG_H

/**
 * @struct DefaultChatConfig
 * @brief The tunable numbers of the room of whoever is online now: its cap, the deadline of a copy and the sender's pace.
 *
 * The fourth family of scaling numbers after GossipConfig, KeepaliveConfig
 * and DialConfig, with the same four paths: DefaultChatConfigStore names
 * them, `beebeep.rc`'s `[Scaling]` section, `--param=<name>=<value>` and
 * the console's `set_parameter` set them, and `network_stats` reports
 * them. Core holds them and hands them to SmartDefaultChatCap.
 *
 * **The cap is tied to the connection budget**: below it every
 * recipient has a link, so a message to everybody is one write per link
 * and never a dial; above it the room stays readable and sending is
 * refused with the reason.
 *
 * **No queue, a deadline**: a message to the room is for the people
 * online when it is written. A copy that has not been acknowledged
 * within `copyDeadlineMsecs` -- it could not leave, or its ack never
 * came -- is "not delivered" and nothing more is tried.
 *
 * **Deliberately bare camelCase fields**: a plain data holder with no
 * invariant of its own, like ConnectionSocketConfig.
 */
struct DefaultChatConfig
{
  int maxOnlineUsers{ 100 };      /**< Sending is disabled when the recent peak of the people online in the room reaches this many. */
  int resumeOnlineUsers{ 80 };     /**< ...and enabled again only once that peak has come down to this many, so it does not flicker around the line. */
  int peakWindowMsecs{ 60000 };    /**< "Recent peak": the largest count seen within this window -- after a switch reboot the current count says nothing. */
  int copyDeadlineMsecs{ 30000 };  /**< A copy still unacknowledged this long after the message was sent is "not delivered", and nothing more is tried. */
  int paceBurst{ 3 };              /**< How many messages one sender may put in the room back to back (SmartDefaultChatPace's bucket)... */
  int paceIntervalMsecs{ 2000 };   /**< ...and how often one more is allowed after them: on average one every this many milliseconds. */
  int legacyPaceBurst{ 6 };        /**< The same two for a writer on BeeBEEP 5, whose composer cannot be asked to wait: more back to back... */
  int legacyPaceIntervalMsecs{ 1000 }; /**< ...and one more every this many milliseconds after them. */
};

#endif // MM_DEFAULTCHATCONFIG_H
