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

#ifndef MM_BONJOURDISCOVERER_H
#define MM_BONJOURDISCOVERER_H

#include "AnnounceConfig.h"
#include "BonjourObserverInterface.h"
#include "NetworkAddress.h"

#include <QObject>
#include <QString>
#include <QTimer>

class BonjourBackendInterface;

/**
 * @class BonjourDiscoverer
 * @brief Bonjour (DNS-SD) discovery next to NetworkBroadcaster and NetworkMulticaster: publishes this installation as `_beebeep._tcp` and reports every other instance found.
 *
 * Owned by NetworkManager, which dials what it reports exactly as a
 * broadcast hit. The service type is the one old BeeBEEP 5.x registers
 * too, so the TXT record (BonjourTxtRecord) sorts the hits: with a
 * discovery version, peerFound(); without, legacyPeerFound(), dialed with
 * the old protocol at once instead of after a failed native handshake.
 *
 * **Old peers' port is byte-swapped back**: 5.x passes its listen port to
 * `DNSServiceRegister()` in host byte order where network order is
 * expected, and reads a resolved port back the same way, so between two old
 * peers the mistake cancels out, but on the wire (every old peer is
 * little-endian) the SRV record carries the port byte-swapped. A legacy
 * hit's port is swapped back here. The reverse cannot be fixed: an old peer
 * browsing this installation reads its port swapped, and finds it through
 * the UDP broadcast instead.
 *
 * **Instance name**: `BeeBEEP-` followed by random hex, new on every start,
 * so the name cannot follow a device across runs. Its own instance, under
 * the name the system confirmed (possibly renamed after a conflict), is
 * never reported.
 *
 * **A request the system ended is made again** (onRequestFailed()): iOS
 * cuts the connection to its DNS-SD daemon while the application is
 * suspended, and a restarted daemon does the same anywhere; until made
 * again nothing is published nor found, and the peers that saw this device
 * go offline never find it back. The registration (same name, port and
 * TXT record) or the browsing is asked again after a pause, which doubles
 * up to the longest one while the requests keep failing and starts again
 * from the first once the system confirms a registration (both are
 * `[Scaling]` parameters, AnnounceConfig, set by setRetryDelays()). Never
 * at once: the daemon that just broke the link may still be on its way
 * back.
 *
 * **A refusal by policy is the Local Network permission refused**
 * (isLocalNetworkDenied()): on macOS 15 and later, and on iOS, the system
 * answers a registration or a browsing with `kDNSServiceErr_PolicyDenied`
 * once the person refused it -- where every datagram we send still "goes"
 * without an error. Said at once (localNetworkDeniedChanged()), cleared by
 * the first registration the system confirms. While it lasts the requests
 * are asked again on a short pause of its own that never grows
 * (setDeniedRetryDelay()), and at once by retryNow() -- the person back
 * from System Settings: the permission, once given, takes without a
 * restart.
 */
class BonjourDiscoverer : public QObject, public BonjourObserverInterface
{
  Q_OBJECT

public:
  /**
   * @param backend The DNS-SD backend; not owned, must outlive this object.
   * @param parent Optional QObject parent.
   */
  explicit BonjourDiscoverer( BonjourBackendInterface& backend, QObject* parent = nullptr );
  ~BonjourDiscoverer() override;

  BonjourDiscoverer( const BonjourDiscoverer& ) = delete;
  BonjourDiscoverer& operator=( const BonjourDiscoverer& ) = delete;

  /**
   * @brief Publishes this installation on listen_port and starts browsing.
   * @return False if the backend refused either (a platform without Bonjour); nothing stays half started then.
   */
  bool start( quint16 listen_port );

  /** @brief Withdraws the service and stops browsing; a no-op when not started. */
  void stop();

  /** @brief True between a successful start() and stop(). */
  [[nodiscard]] bool isActive() const noexcept;

  /**
   * @brief True: no registration -- browsing goes on --, the one made unregistered; false: registered again (at start(), or now if started).
   *
   * The administrator's "announce only on Private networks" while a network
   * not Private is joined: one registration covers every interface, so it is
   * withheld whole (DiscoverySilence::allowsBonjourRegistration()).
   */
  void setRegistrationWithheld( bool withheld );

  /**
   * @brief Sets the pauses before a lost request is made again (AnnounceConfig's `bonjourRetry*` by default); the next pause is the first, unless both are unchanged.
   * @param first_msecs The first pause, doubled after each failed attempt; at least 1.
   * @param max_msecs The longest pause; never below the first.
   */
  void setRetryDelays( int first_msecs, int max_msecs );

  /** @brief Sets the pause before a request refused by policy is asked again (AnnounceConfig::bonjourDeniedRetryMsecs); never grown. At least 1. */
  void setDeniedRetryDelay( int msecs );

  /** @brief Whether the system refuses Bonjour by policy (the Local Network permission refused) and no registration was confirmed since. */
  [[nodiscard]] bool isLocalNetworkDenied() const noexcept;

  /** @brief Asks again at once every request the system ended, while it refuses by policy: the person may have just allowed it. A no-op otherwise. */
  void retryNow();

  void onServiceRegistered( const QString& instance_name ) override;
  void onServiceResolved( const QString& instance_name, const QHostAddress& host_address, quint16 port, const QByteArray& txt_record ) override;
  void onRequestFailed( Request request, bool policy_denied ) override;

signals:
  /** @brief A new-generation peer published itself at network_address. */
  void peerFound( const NetworkAddress& network_address );

  /** @brief An old 5.x peer published itself at network_address, port already corrected (see the class comment). */
  void legacyPeerFound( const NetworkAddress& network_address );

  /** @brief isLocalNetworkDenied() changed. */
  void localNetworkDeniedChanged( bool denied );

private:
  /** @brief Makes again every request the system ended; the ones still refused wait for the next, longer pause. */
  void retryLostRequests();

  /** @brief Asks the backend to publish this installation under m_requestedInstanceName on m_listenPort. */
  [[nodiscard]] bool registerService();

  /** @brief Sets isLocalNetworkDenied(), telling only a change. */
  void setLocalNetworkDenied( bool denied );

  BonjourBackendInterface& m_backend;
  bool m_isActive{ false };
  quint16 m_listenPort{ 0 };
  QString m_requestedInstanceName; /**< The name start() asked for. */
  QString m_registeredInstanceName; /**< The name the system confirmed, empty until onServiceRegistered(). */
  bool m_isRegistrationWithheld{ false }; ///< See setRegistrationWithheld().
  bool m_isRegistrationLost{ false };
  bool m_isBrowsingLost{ false };
  int m_firstRetryDelayMs{ AnnounceConfig().bonjourRetryFirstMsecs };
  int m_maxRetryDelayMs{ AnnounceConfig().bonjourRetryMaxMsecs };
  int m_retryDelayMs{ m_firstRetryDelayMs }; /**< The next pause: the first again once a registration is confirmed. */
  int m_deniedRetryDelayMs{ AnnounceConfig().bonjourDeniedRetryMsecs }; /**< The pause while the system refuses by policy, never grown. */
  bool m_isLocalNetworkDenied{ false };
  QTimer m_retryTimer;
};

#endif // MM_BONJOURDISCOVERER_H
