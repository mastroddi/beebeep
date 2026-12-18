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

#ifndef MM_LOCALNETWORKS_H
#define MM_LOCALNETWORKS_H

#include "JoinedNetwork.h"
#include "LocalNetworkProbeInterface.h"
#include "LocalNetworksConfig.h"

#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QString>

/**
 * @class LocalNetworks
 * @brief Knows which networks this machine is on right now, through which interface, and which one a peer address belongs to.
 *
 * Owned by Core, fed by an externally owned LocalNetworkProbeInterface
 * (CoreServices sets the real LocalNetworkProbe; a bare-Core unit test
 * sets none, and then nothing is ever joined).
 *
 * **Nothing about a network is kept or judged**: no category of BeeBEEP's,
 * nothing stored or shown. Each network's fingerprint (JoinedNetwork::networkId)
 * lives in memory only, for the run: the anonymous id's scope per network,
 * the dialer and the out-of-sight redials forgetting a network left.
 * JoinedNetwork::systemCategory is the operating system's own (Windows),
 * read only by the firewall watcher to know which profile applies.
 *
 * **Deliberately inert until start()**: the first refresh, and its
 * joinedNetworksChanged(), come once the saved data is in, as they did
 * when this class also loaded what the database kept.
 */
class LocalNetworks : public QObject
{
  Q_OBJECT
public:
  explicit LocalNetworks( QObject* parent = nullptr );

  /** @brief Returns whether network has addresses and every one is link-local (169.254.0.0/16, fe80::/10): no router gave it a routable one. */
  [[nodiscard]] static bool isLinkLocalOnly( const JoinedNetwork& network );

  /** @brief Sets the probe refresh() asks, handing it config()'s numbers; not owned, must outlive this object (or be reset to nullptr first). */
  void setProbe( LocalNetworkProbeInterface* probe );

  /** @brief The tunable numbers -- see LocalNetworksConfig. */
  [[nodiscard]] inline const LocalNetworksConfig& config() const noexcept;

  /** @brief Sets them and hands them to the probe; the next refresh() uses them. */
  void setConfig( const LocalNetworksConfig& config );

  /** @brief Ends the inert start and runs the first refresh(). */
  void start();

  /** @brief Asks the probe which networks this machine is on; joinedNetworksChanged() when the set differs. No-op before start() or with no probe. */
  void refresh();

  /** @brief Returns the networks the last refresh() found this machine on. */
  [[nodiscard]] inline const QList<JoinedNetwork>& joinedNetworks() const noexcept;

  /**
   * @brief Returns the networkId of the joined network peer_address is on; empty if it is on none of them, or on one not identified yet.
   *
   * An IPv4-mapped IPv6 address is matched as IPv4. A link-local IPv6
   * address carrying a scope id only matches the interface that scope names.
   */
  [[nodiscard]] QString networkIdForAddress( const QHostAddress& peer_address ) const;

signals:
  /** @brief Emitted when refresh() finds a different set of joined networks (ids, names, addresses or the system's category) than before. */
  void joinedNetworksChanged();

private:
  LocalNetworkProbeInterface* mp_probe = nullptr;
  LocalNetworksConfig m_config;
  bool m_started = false;
  QList<JoinedNetwork> m_joinedNetworks;
};

inline const QList<JoinedNetwork>& LocalNetworks::joinedNetworks() const noexcept { return m_joinedNetworks; }
inline const LocalNetworksConfig& LocalNetworks::config() const noexcept { return m_config; }

#endif // MM_LOCALNETWORKS_H
