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

#ifndef MM_LEGACYCONNECTIONSOCKETCONFIG_H
#define MM_LEGACYCONNECTIONSOCKETCONFIG_H

#include "CircleList.h"
#include "LegacyCodec.h"
#include "LegacyHello.h"

#include <QHostAddress>
#include <QString>
#include <QUuid>

#include <functional>

/**
 * @struct LegacyConnectionSocketConfig
 * @brief What a LegacyConnectionSocket announces about this host and how it paces keepalive, supplied by its owner.
 *
 * **Keepalive values mirror ConnectionSocketConfig, except pingIdleMsecs**:
 * the old generation pings after 4700 ms of silence (`PING_INTERVAL_IDLE`)
 * and aborts after 21000 ms (`PONG_DEFAULT_TIMEOUT`); the bridge uses the
 * same two numbers so neither side ever outlives the other's patience.
 */
struct LegacyConnectionSocketConfig
{
  /**
   * This host as the HELLO describes it: listenerPort, nickname, status,
   * accountName, appVersion, userHash, color, workgroups (localCircles
   * joined, LegacyCodec::workgroupsFromCircles()), qtVersion, domainName,
   * hostName. The socket itself fills protocolVersion (from
   * announcedProtocolVersion), datastreamVersion,
   * publicKey, passwordHash and both flags, whatever is set here.
   */
  LegacyHello localHello;
  /**
   * This installation's circles: a peer's HELLO whose workgroups they do
   * not accept is refused (CircleSight::accepts(), our half alone -- the
   * old wire does not say whether the peer filters by its own).
   */
  CircleList localCircles;
  /**
   * Whether circles count from this local address (CircleNetworkRule::countsFromLocalAddress(), the link's own end):
   * where they do not, the HELLO names no workgroup, apart from those a 5.x that dialed us named first and we share
   * (LegacyConnectionSocket::workgroupsToName()). Circles organise offices: on an airport's network nobody reads
   * them. Empty (a bare engine in a test): they always count.
   */
  std::function<bool( const QHostAddress& local_address )> circlesCountFrom;
  /**
   * This installation's own uuid: its text form is localHello.userHash in
   * production, and the translator tells the local user apart in group member
   * lists by it.
   */
  QUuid localUuid;
  /**
   * The protocol version this side's HELLO announces. Always
   * c_bridgeProtocolVersion in production, which a peer's bridge refuses
   * on purpose; tests pairing two bridge sockets set an old number instead.
   */
  quint64 announcedProtocolVersion{ LegacyCodec::c_bridgeProtocolVersion };
  QString networkPassword;         /**< The shared network password; empty means the old default. Also checks the peer's hash. */
  bool useKeepAlive{ true };       /**< Enable QAbstractSocket::KeepAliveOption. */
  bool useLowDelay{ true };        /**< Enable QAbstractSocket::LowDelayOption. */
  int tickIntervalConnectionTimeout{ 30 }; /**< Ticks a connection may spend without completing the HELLO pair, in either role, before it is given up. */
  int pingIdleMsecs{ 4700 };       /**< Real silence after the handshake before a BEE-PING is (re)sent. */
  int pingRetryIntervalMsecs{ 7000 }; /**< Minimum time between successive pings while still silent. */
  int pongTimeoutMsecs{ 21000 };   /**< Real silence after which the connection is treated as dead. */
  qint64 maxFrameBytes{ 16 * 1024 * 1024 }; /**< Largest payload accepted in one frame; a VCard photo is the biggest thing the bridge expects. */
  qint64 maxMsecsWaitingForIdentity{ 5000 }; /**< Consumed by LegacyConnection, as ConnectionSocketConfig's own: how long a handshake-complete connection may wait for Core to resolve the peer's identity. */
};

#endif // MM_LEGACYCONNECTIONSOCKETCONFIG_H
