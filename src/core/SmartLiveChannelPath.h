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


#ifndef MM_SMARTLIVECHANNELPATH_H
#define MM_SMARTLIVECHANNELPATH_H

#include "LiveChannelPath.h"

#include <QtGlobal>

/**
 * @class SmartLiveChannelPath
 * @brief Decides, per peer of a LiveChannel, where the frames go (UDP, the TCP fallback, nowhere) and where the next probe goes.
 *
 * The Smart rule: UdpLiveChannel states the facts and carries out the
 * answer; the thinking is here. **Two-way proof, not "I heard
 * something"**: UDP is chosen only while we hear the peer *and* the
 * peer's own probe says it hears us, both within
 * liveChannelProbeSecs -- A hearing B while B does not hear A must
 * never leave A sending into the void. **Probing sends over TCP**:
 * nothing is lost while the first probe flies. **The probes are
 * bounded**: the endpoints come from the peer, so a hostile contact
 * could list third parties' addresses -- every endpoint is sprayed only
 * while Probing and at most every liveChannelReprobeSecs on the
 * fallback; otherwise a probe goes to the address a fresh authenticated
 * datagram came from, and to nothing else.
 */
class SmartLiveChannelPath
{
public:
  /** @brief The [Plugins] numbers the decision uses, in milliseconds. */
  struct Timing
  {
    qint64 probeMsecs{ 3000 };         /**< liveChannelProbeSecs: how long a proof stays good, and how long Probing lasts. */
    qint64 probeIntervalMsecs{ 250 };  /**< liveChannelProbeIntervalMsecs: the probe pace while Probing. */
    qint64 keepaliveMsecs{ 1000 };     /**< liveChannelKeepaliveMsecs: the probe pace to the learned address. */
    qint64 reprobeMsecs{ 10000 };      /**< liveChannelReprobeSecs: the fallback sprays every endpoint at most this often. */
    bool forceTcp{ false };            /**< liveChannelForceTcp. */
  };

  /** @brief What UdpLiveChannel knows about one peer; a timestamp below 0 means never. */
  struct Facts
  {
    bool hasMaterial{ false };        /**< The peer's key arrived: frames can be sealed for it and its frames opened. */
    bool directLink{ false };         /**< A TCP link of our own to the peer right now: the only fallback for now (a relayed channel needs a per-session cap, not built). */
    qint64 openedAtMsecs{ -1 };       /**< When the material arrived: Probing is measured from here. */
    qint64 heardAtMsecs{ -1 };        /**< The last authenticated, fresh datagram from the peer. */
    qint64 peerHearsUsAtMsecs{ -1 };  /**< The last probe of the peer's saying it hears us. */
    bool hasLearnedAddress{ false };  /**< A fresh authenticated datagram told us where the peer answers. */
    qint64 lastSprayAtMsecs{ -1 };    /**< The last probe to every endpoint. */
    qint64 lastProbeAtMsecs{ -1 };    /**< The last probe of any kind. */
  };

  /** @brief Where the next probe goes, if one is due now. */
  enum class ProbeTarget : quint8
  {
    None,           /**< Nothing due. */
    AllEndpoints,   /**< Every endpoint the peer listed (at most 16). */
    LearnedAddress  /**< The address the peer's fresh datagrams come from. */
  };

  /** @brief The path of the frames to this peer now. */
  [[nodiscard]] static LiveChannelPath path( const Facts& facts, const Timing& timing, qint64 now_msecs ) noexcept;

  /** @brief The probe due now, if any. */
  [[nodiscard]] static ProbeTarget probeTarget( const Facts& facts, const Timing& timing, qint64 now_msecs ) noexcept;

  /** @brief The flag our probe carries: the peer was heard within probeMsecs. */
  [[nodiscard]] static bool hearing( const Facts& facts, const Timing& timing, qint64 now_msecs ) noexcept;

private:
  [[nodiscard]] static bool within( qint64 at_msecs, qint64 span_msecs, qint64 now_msecs ) noexcept { return at_msecs >= 0 && now_msecs - at_msecs <= span_msecs; }
  [[nodiscard]] static bool due( qint64 last_msecs, qint64 every_msecs, qint64 now_msecs ) noexcept { return last_msecs < 0 || now_msecs - last_msecs >= every_msecs; }
};

#endif // MM_SMARTLIVECHANNELPATH_H
