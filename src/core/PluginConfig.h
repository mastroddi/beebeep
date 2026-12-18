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


#ifndef MM_PLUGINCONFIG_H
#define MM_PLUGINCONFIG_H

/**
 * @struct PluginConfig
 * @brief The tunable numbers of the plugin host.
 *
 * Read by PluginConfigStore from the rc file, `--param=`, the console's
 * `set_parameter`, and reported in `network_stats`' `parameters` -- one
 * named parameter per number, never a literal on a delivery path.
 */
struct PluginConfig
{
  int boundedRetryMsecs{ 1000 };    /**< A DeliveryClass::Bounded message not yet acked is posted again on the tick once this long has passed since its last try, until its deadline. */
  int durableResendMsecs{ 30000 };  /**< A DeliveryClass::Durable message still unacked this long after its last try is posted again as a backlog on the tick; the receiver drops the duplicate and acks again. A session's Start is re-posted on the same cadence until its Ack. */
  int correspondenceInviteExpirySecs{ 604800 }; /**< How long an invitation to a Correspondence mode waits for its answer (seven days). */
  int liveInviteExpirySecs{ 30 };   /**< How long an invitation to a live mode (LiveTurnBased, RealTime) waits for its answer -- kids do not wait: both sides mark it Expired at once, the inviter may invite again. */
  int ringingInviteExpirySecs{ 30 }; /**< How long the invitation of a mode that rings (PluginMode::rings: a call) rings before it is missed, 10 to 120 s: an administrator's number of its own, never the games' liveInviteExpirySecs. */
  int maxPendingInvitesPerPlugin{ 5 };   /**< The inviter keeps at most this many invites pending (sent, not yet answered or expired) per plugin; the picker refuses the next (SmartPluginInvitePolicy::Verdict::TooManyPending). Open sessions do not count. */
  int nonContactAttemptLineSecs{ 600 }; /**< A non-contact's invitation never rings or shows: its line is notified at most once in this many seconds per person; the others in the window are written already read, one row each, and counted (pluginNonContactAttemptsQuiet). 0: every one notified. */
  int maxPendingInvitesFromContact{ 3 }; /**< The receiver keeps at most this many pending invites from one contact for one plugin; further ones are dropped silently and counted (pluginInvitesDropped). */
  int endedSessionKeepDays{ 7 };    /**< How long an Ended persistent session's row stays before the housekeeping prunes it. */
  int liveChannelPort{ 6475 };      /**< The UDP port a live session's LiveChannel binds first: the listener's number, so an administrator opens 6475 TCP and UDP; an ephemeral one when it is taken, 0 for ephemeral always. */
  int liveChannelProbeSecs{ 3 };    /**< How long a two-way UDP proof stays good, and how long a new pair probes before its frames stay on the TCP fallback. */
  int liveChannelProbeIntervalMsecs{ 250 }; /**< The probe pace while Probing (every endpoint the peer listed), and the channel's tick. */
  int liveChannelKeepaliveMsecs{ 1000 };    /**< The probe pace to the learned address once proven, and on the fallback: what keeps the proof and a stateful firewall fresh. */
  int liveChannelReprobeSecs{ 10 }; /**< On the fallback, every endpoint the peer listed is sprayed again at most this often: the endpoints come from the peer, so the spray is bounded. */
  int liveChannelReplayWindow{ 128 }; /**< Per stream, how many sequences below the highest are remembered: a replay inside it is refused, a frame older than it dropped late (2.56 s at 50 frames a second). */
  int liveChannelLongGapMsecs{ 2000 }; /**< A stream's frame after this long a silence carries its full counter and time (L): a push-to-talk pause, a stalled device. */
  int liveChannelForceTcp{ 0 };     /**< 1 (true): no probe, every frame on the TCP fallback -- the measurement's second half, and a network that drops UDP. */
  int bridgeTokenSecs{ 60 };        /**< How long an external plugin's launch token waits for its app's connect; after it the token is dead, a persistent session suspended, a live one ended. */
  int bridgeTcpPort{ 0 };           /**< 0: the bridge listens on its local socket only. A port: also on 127.0.0.1 at that port (an ephemeral one when taken), and %ENDPOINT% names it -- for a sandboxed app that cannot reach a socket file. */
  int bridgeMaxLineBytes{ 65536 };  /**< The longest JSON line either side of the bridge may send (the console's own bound); a longer incoming one closes the connection, a longer outgoing event is dropped and counted. */
  int bridgeMaxBufferedBytes{ 1048576 }; /**< Output an app has not read yet; beyond it the connection is closed as too slow, and the app counts as gone. */
  int bridgeAuthTimeoutSecs{ 10 };  /**< A bridge connection not authenticated this long after it opened is closed. */
  int bridgeMaxPendingConnections{ 8 }; /**< Bridge connections waiting for their auth at once; a further one is closed at accept. */
  int bridgeBacklogMax{ 256 };      /**< Per session, how many incoming data the host holds unacked while the session holds its data (the bridge's app not connected yet); the oldest goes beyond it. */
  int miniAppPort{ 0 };             /**< The first port a mini-app bundle never served before is bound on (127.0.0.1); 0: an ephemeral one. Either way the port is then remembered per bundle, so the bundle keeps one origin -- its page's localStorage -- across runs. */
  int ackDelayMsecs{ 100 };         /**< How long a receipt for Durable data waits to cover the rest of a burst: one Ack names the highest sequence and a bitmap of the 32 below it; 0: one Ack per datum at once. A Bounded datum is acked at once, carrying what waits. */
  int liveHostGoneSecs{ 20 };       /**< How long a guest of a LiveTurnBased session waits for its host gone (neither online nor behind a relay) before it ends the session -- a live session lives in the host's memory only; 0: at once. A RealTime mode (a call, a screen share) keeps its own reconnection. */
  int miniAppResumeSecs{ 120 };      /**< How long the host of a resumable session (PluginMode::resumable) waits for a guest that came back without it to accept the one offer to continue; past it, or declined, the session ends for everybody; 0: never offered, it ends at once. */
  int miniAppReconnectSecs{ 120 };   /**< How long a mini-app's page may be gone (a reload, a view recreated) and come back with its resume token before the session is suspended (persistent) or ended (live); 0: at once, as an external app. */
  int miniAppOpenInBrowser{ 0 };    /**< 1 (true): a mini-app opens in the system browser even where an in-app web view renders it. */
  int miniAppLaunchFileSecs{ 30 };  /**< How long the one-time page that moves the system browser to a mini-app stays on disk, in the user's private folder, before it is deleted whether the page came or not (it is also deleted as soon as the page authenticated). */
  int bundleMaxBytes{ 16777216 };   /**< The largest mini-app bundle, all its files together: a bigger one is refused at load, at delivery and at download. */
};

#endif // MM_PLUGINCONFIG_H
