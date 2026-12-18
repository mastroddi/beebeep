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
#ifndef MM_SMARTLANFROMBLUETOOTH_H
#define MM_SMARTLANFROMBLUETOOTH_H

#include "CoreTypes.h"
#include "LanEndpoint.h"

#include <QHash>
#include <QList>
#include <QNetworkAddressEntry>
#include <QStringList>

#include <optional>

/**
 * @class SmartLanFromBluetooth
 * @brief Decides which of a Bluetooth peer's LAN endpoints are worth a dial now: the same Wi-Fi likely, never tried in vain lately.
 *
 * Two peers linked over Bluetooth may share a Wi-Fi where the broadcast
 * does not reach them (client isolation, a subnet beyond it, multicast
 * filtered). The peer sends its endpoints (LanEndpointsPayload); Core
 * states the facts -- those endpoints, its own addresses and networks,
 * whether the peer has a network link already -- and this class says, for
 * each endpoint, dial it or why not.
 *
 * **The same Wi-Fi, likely**: the endpoint's address inside the subnet of
 * one of our own addresses, or the same network fingerprint on both sides,
 * which only an earlier build still tells (one sends none: a gateway's MAC
 * names a place). **An endpoint in no network of ours is never
 * dialed**: it is someone else's LAN, and a dial there would leave
 * through our router to a stranger's address.
 *
 * **Isolation is remembered, not retried**: an endpoint dialed is not
 * dialed again for that peer until the retry time has passed -- whether
 * the dial failed (noteDialFailed() restarts the time) or never reported
 * an end -- or until either side's endpoints change (forgetPeer(),
 * forgetAll()). A network link to the peer ends it all (noteLinked()).
 *
 * **Decides, never acts**: Core dials, logs and tells the console.
 */
class SmartLanFromBluetooth
{
public:
  /** @brief What decide() says of one endpoint. */
  enum class Verdict
  {
    Dial,          /**< On a network of ours and not tried lately: dial it now. */
    AlreadyLinked, /**< The peer has a network link already: nothing to find. */
    OtherNetwork,  /**< In no network of ours: someone else's LAN, never dialed. */
    Pending,       /**< Dialed lately, no end reported yet. */
    Unreachable    /**< Dialed lately and it failed: isolation, remembered until the retry time. */
  };

  /**
   * @struct Facts
   * @brief What Core knows when it asks.
   *
   * **Deliberately bare camelCase fields**: a plain data holder.
   */
  struct Facts
  {
    QList<LanEndpoint> peerEndpoints;             /**< What the peer last sent. */
    QList<QNetworkAddressEntry> ownAddresses;     /**< Our own interfaces' addresses and prefixes, as NetworkInterfaceFilter accepts them. */
    QStringList ownNetworkIds;                    /**< The fingerprints of the networks we are on; empty on a phone. */
    bool peerHasNetworkLink{ false };             /**< A link to the peer other than Bluetooth is up. */
  };

  /** @brief One endpoint's verdict. */
  struct Decision
  {
    LanEndpoint endpoint;
    Verdict verdict{ Verdict::OtherNetwork };
  };

  SmartLanFromBluetooth() = default;
  SmartLanFromBluetooth( const SmartLanFromBluetooth& ) = delete;
  SmartLanFromBluetooth& operator=( const SmartLanFromBluetooth& ) = delete;
  SmartLanFromBluetooth( SmartLanFromBluetooth&& ) = delete;
  SmartLanFromBluetooth& operator=( SmartLanFromBluetooth&& ) = delete;

  /** @brief How long an endpoint dialed is not dialed again for its peer, in milliseconds (`lanFromBluetoothRetrySecs`). */
  void setRetryMsecs( qint64 retry_msecs ) noexcept;

  /**
   * @brief Says, for each of the peer's endpoints, whether to dial it now; each Dial is remembered as dialed at now_msecs.
   * @param user_id The peer.
   * @param facts What Core knows now.
   * @param now_msecs Core's monotonic clock.
   * @return One decision per endpoint, in the peer's order.
   */
  [[nodiscard]] QList<Decision> decide( VNumber user_id, const Facts& facts, qint64 now_msecs );

  /**
   * @brief A dial to address:port ended without a handshake: the endpoint is unreachable, for each peer it was dialed for, until the retry time.
   * @return Those peers, in no particular order; empty for a dial this class did not ask.
   */
  QList<VNumber> noteDialFailed( const QHostAddress& address, quint16 port, qint64 now_msecs );

  /**
   * @brief A network link to user_id came up: what was dialed for it is over.
   * @return Whether a dial of this class was waiting for it -- the link is then, likely, the one it found.
   */
  bool noteLinked( VNumber user_id );

  /** @brief user_id sent other endpoints, or went: what was tried for it is forgotten. */
  void forgetPeer( VNumber user_id );

  /** @brief Our own addresses changed: every isolation remembered may be over. */
  void forgetAll();

  /** @brief The peers with an endpoint whose retry time has passed by now_msecs, each once; their entries are dropped, so decide() dials again. */
  [[nodiscard]] QList<VNumber> takeDueForRetry( qint64 now_msecs );

  /** @brief Whether address is inside one of own_addresses' subnets. */
  [[nodiscard]] static bool isOnOwnSubnet( const QHostAddress& address, const QList<QNetworkAddressEntry>& own_addresses );

private:
  /** @brief One endpoint dialed for one peer. */
  struct Attempt
  {
    qint64 atMsecs{ 0 };   /**< When it was dialed, or when its failure was reported. */
    bool failed{ false };  /**< The dial ended without a handshake. */
  };

  [[nodiscard]] std::optional<Attempt> attemptOf( VNumber user_id, const QString& key ) const;
  [[nodiscard]] static QString keyOf( const QHostAddress& address, quint16 port );

  qint64 m_retryMsecs{ 600000 };
  QHash<VNumber, QHash<QString, Attempt>> m_attempts; /**< Per peer, per endpoint (keyOf()). */
};

#endif // MM_SMARTLANFROMBLUETOOTH_H
