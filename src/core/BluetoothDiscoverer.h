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

#ifndef MM_BLUETOOTHDISCOVERER_H
#define MM_BLUETOOTHDISCOVERER_H

#include "BluetoothCentralBackendInterface.h"
#include "BluetoothMtuSourceInterface.h"
#include "BluetoothSearchProblem.h"
#include "SmartBluetoothScanWatchdog.h"

#include <QBluetoothDeviceDiscoveryAgent>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QLowEnergyController>
#include <QLowEnergyService>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

#include <memory>

class MeshStats;
class QThread;
class QTimer;

/**
 * @class BluetoothDiscoverer
 * @brief The real central-role adapter over QBluetoothDeviceDiscoveryAgent/QLowEnergyController, implementing BluetoothCentralBackendInterface.
 *
 * A scan
 * (QBluetoothDeviceDiscoveryAgent) for devices advertising
 * BluetoothDefaults::c_serviceUuid, running until stopScanning(): the
 * caller decides how long, a search's window or the always-on cycle's.
 * Every sighting of a BeeBEEP device with a signal is reported with its
 * beacon id (onBeaconHeard()) and remembered, so dial() can reach it
 * later; while dialing on sight (a search), each match is dialed at once.
 * A dial makes a central-role QLowEnergyController, discovers the fixed
 * GATT service, enables notifications on it, and reports the resulting
 * link -- or onDialFailed(). A link to a peer that has them carries the
 * mesh pair and reads the presence. Unlike
 * BluetoothAdvertiser's peripheral role, central-role connections are not
 * limited to one at a time -- each discovered peer gets its own
 * QLowEnergyController, so BluetoothDiscoverer tracks a list of live
 * connections, not just one.
 *
 * **A dead scan is started again** (SmartBluetoothScanWatchdog): listening
 * for bluetoothScanSilenceSecs, its windows added up, without hearing any
 * device at all, the agent is dropped and a new one listens.
 * **A controller this side lets go of is deleted only once unconnected**
 * (retireController()): one deleted while it connects, is connected or
 * closes leaves the platform's disconnect still running under it.
 *
 * **Unverified beyond compiling against the real Qt 6.8.3 and 6.12.0 Bluetooth
 * headers -- no real BLE hardware/adapter or second device was available
 * to actually run this against.** Treat this class as a first draft to
 * be validated on real hardware before trusting it.
 */
class BluetoothDiscoverer : public QObject, public BluetoothCentralBackendInterface
{
  Q_OBJECT

public:
  explicit BluetoothDiscoverer( QObject* parent = Q_NULLPTR );
  ~BluetoothDiscoverer() override;

  void setObserver( BluetoothLinkObserverInterface* observer ) override;
  bool startScanning() override;
  void stopScanning() override;
  void resetScanner() override;
  void setDialsOnSight( bool dials_on_sight ) override;
  void setMeshConfig( const MeshConfig& config ) override;
  bool dial( const QString& device_key ) override;
  void cancelDial( const QString& device_key ) override;
  /** @brief True on Android and BlueZ (see the interface); false on Apple, unverified. */
  [[nodiscard]] bool closingEndsSharedConnection() const noexcept override;
  /** @brief True on BlueZ only (see the interface). */
  [[nodiscard]] bool waitingDialTakesTheirLink() const noexcept override;

  /**
   * @brief Where a link's MTU is asked when its controller does not say it (-1): from the next link on; null asks nowhere.
   *
   * **Deliberately a source given, not a platform test inside**: the
   * application gives BlueZ's on Linux, a test its fake, and every other
   * platform's Qt reports the MTU itself.
   */
  void setMtuSource( std::unique_ptr<BluetoothMtuSourceInterface> mtu_source );

  /** @brief Where the scan watchdog's restarts are counted (MeshStats::countScanRestart()); null: not counted. Thread-safe counters, owned by Core. */
  void setMeshStats( MeshStats* p_mesh_stats ) noexcept { mp_meshStats = p_mesh_stats; }

  /** @brief The thread the scan runs on: nullptr before the first startScanning(), which makes it there. */
  [[nodiscard]] QThread* scanThread() const;

  /** @brief The devices dialed and not torn down yet, by address (or the identifier iOS and macOS give in its place). */
  [[nodiscard]] QStringList dialedDevices() const;

  /** @brief What a discovery agent's error says about the search; BluetoothSearchProblem::None for NoError. */
  [[nodiscard]] static BluetoothSearchProblem searchProblemOf( QBluetoothDeviceDiscoveryAgent::Error error ) noexcept;

  /**
   * @brief Whether a controller's error ends its established link at once, with no disconnected() waited for.
   *
   * **Deliberately the lost adapter only**: macOS reports an adapter gone
   * while the system sleeps with no disconnected() after it, and a write on
   * the link then reaches a peripheral CoreBluetooth has already released.
   * Any other error ends a link through disconnected(), when it ends it.
   */
  [[nodiscard]] static bool isAdapterLoss( QLowEnergyController::Error error ) noexcept;

  /**
   * @brief Whether a controller in state may be deleted now: only unconnected.
   *
   * **Deliberately never while connecting, connected or closing**: its
   * destructor would ask for the disconnect itself and free its private
   * part with that request still running (Qt warns "Low Energy Controller
   * is not Unconnected when deleted"), and on Linux a scan stopped dead
   * was seen right after one.
   */
  [[nodiscard]] static bool isDeletableNow( QLowEnergyController::ControllerState state ) noexcept;

private slots:
  void onDeviceDiscovered( const QBluetoothDeviceInfo& info );
  void onDeviceUpdated( const QBluetoothDeviceInfo& info, QBluetoothDeviceInfo::Fields updated_fields );
  void onDiscoveryErrorOccurred( QBluetoothDeviceDiscoveryAgent::Error error );
  /** @brief The watchdog's time came: a scan still silent is started again with a new agent. */
  void onScanWatchdogTimeout();

private:
  class Link;
  struct PeerConnection;

  void onServiceStateChanged( PeerConnection* peer, QLowEnergyService::ServiceState state );
  /** @brief An established link's end, from inside one of its controller's signals: reported, forgotten, then released. */
  void endLink( PeerConnection* peer );
  /** @brief Frees an established link's peer at its end, from inside its controller's disconnected(): the controller goes on a later turn, out of its own signal. */
  void release( PeerConnection* peer );
  /** @brief Frees peer and its controller at once -- the destructor's, never inside a controller's signal. */
  void teardown( PeerConnection* peer );
  /**
   * @brief Cuts every connection from peer's controller, service and write queue to this, before peer is freed.
   *
   * **Deliberately the write queue too**: it lives on with the service until the controller's deferred delete, and a
   * late write error or its with-response timeout would otherwise run a handler on the freed peer.
   */
  void detach( PeerConnection* peer );
  /** @brief Deletes controller, already detached, once it is unconnected (isDeletableNow()): disconnected first when it is not, or after a timeout. */
  void retireController( QLowEnergyController* controller );
  /** @brief Sets the watchdog's timer to when the scan would be dead; stopped while it rests. */
  void armScanWatchdog();

  /** @brief A device seen or heard again: remembers and reports a BeeBEEP device heard now, dials it when dialing on sight and not dialed yet, and counts what the scan heard. */
  void considerSighting( const QBluetoothDeviceInfo& info );

  /**
   * @brief Dials info out, tracked in m_connections once its controller is made.
   * @param info **Deliberately a copy**: on Windows the event loop turns while the controller is made, and a device heard there moves what m_heardDevices holds.
   * @param is_on_sight A search's own dial: not made when the search ended meanwhile.
   */
  void dialDevice( QBluetoothDeviceInfo info, bool is_on_sight );

  /** @brief A dial that never became a link: forgotten, reported with onDialFailed(); its controller goes on a later turn, out of its own signal. */
  void failDial( PeerConnection* peer );
  /** @brief A dial that is over, or given up: forgotten, its controller retired; nothing is reported. */
  void forgetDial( PeerConnection* peer );

  /** @brief The connection dialed to device_key, nullptr when none. */
  [[nodiscard]] PeerConnection* connectionTo( const QString& device_key ) const;

  /** @brief One device's key: its address, or the identifier iOS and macOS give in its place. */
  [[nodiscard]] static QString deviceKey( const QBluetoothDeviceInfo& info );

  BluetoothLinkObserverInterface* m_observer = nullptr;
  QBluetoothDeviceDiscoveryAgent* mp_discoveryAgent = nullptr; // made by the first startScanning()
  QSet<QString> m_otherDevices; /**< This scan's devices heard without the BeeBEEP service, by deviceKey(). */
  QSet<QString> m_beebeepDevices; /**< This scan's devices heard advertising the BeeBEEP service, by deviceKey(). */
  QSet<QString> m_linkedSeenThisSearch; /**< This search's devices heard while linked already: each logged once; cleared when a search starts dialing on sight. */
  QHash<QString, QBluetoothDeviceInfo> m_heardDevices; /**< BeeBEEP devices heard with a signal, by deviceKey(): what dial() dials. */
  QList<QString> m_heardOrder; /**< m_heardDevices' keys, the least recently heard first. */
  bool m_dialsOnSight = true;
  QList<PeerConnection*> m_connections;
  MeshConfig m_meshConfig; /**< The write queues' numbers, for every link's queue. */
  std::unique_ptr<BluetoothMtuSourceInterface> mp_mtuSource; /**< setMtuSource(); null on most platforms. */
  QBluetoothDeviceDiscoveryAgent::Error m_lastLoggedDiscoveryError = QBluetoothDeviceDiscoveryAgent::NoError; /**< See onDiscoveryErrorOccurred(). */
  SmartBluetoothScanWatchdog m_scanWatchdog;
  QElapsedTimer m_clock;          /**< The watchdog's times. */
  QTimer* mp_scanWatchdogTimer;   /**< Fires when the scan would be dead, if nothing is heard meanwhile. */
  MeshStats* mp_meshStats = nullptr; /**< setMeshStats(). */
};

#endif // MM_BLUETOOTHDISCOVERER_H
