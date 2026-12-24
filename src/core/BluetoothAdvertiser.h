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

#ifndef MM_BLUETOOTHADVERTISER_H
#define MM_BLUETOOTHADVERTISER_H

#include "BluetoothDefaults.h"
#include "BluetoothPeripheralBackendInterface.h"
#include "BluetoothSearchProblem.h"
#include "MeshConfig.h"

#include <QLowEnergyAdvertisingData>
#include <QLowEnergyCharacteristic>
#include <QLowEnergyController>
#include <QLowEnergyDescriptor>
#include <QObject>

#include <functional>

class BluetoothNotifyPacer;
class QLowEnergyService;

/**
 * @class BluetoothAdvertiser
 * @brief The real peripheral-role adapter over QLowEnergyController/QLowEnergyService, implementing BluetoothPeripheralBackendInterface.
 *
 * Owns exactly one GATT service
 * (BluetoothDefaults's fixed UUIDs: one write characteristic a central
 * writes framed bytes into, one notify characteristic this side pushes
 * framed bytes back through; the same pair again for mesh frames; one
 * read characteristic serving the presence) and advertises it, the
 * beacon id in the scan response when one is set and the platform sends a
 * scan response at all (BluetoothDefaults::c_platformSendsScanResponse).
 * **Deliberately no beacon id on the air without one**, nor a restart
 * for a new one: there is nowhere for it to go, and a central reads such
 * a device's presence by its address.
 *
 * **Known platform limitation, not yet resolved by real-hardware
 * testing**: most Qt Bluetooth LE backends support only one
 * peripheral-role connection per QLowEnergyController instance at a
 * time. This class is built around that constraint rather
 * than assuming it away: it tracks at most one live link, and
 * automatically resumes advertising once that link's central disconnects
 * so the next one can connect. Whether a real deployment can serve more
 * than one Bluetooth peer at a time as a peripheral -- and if not, whether
 * that is an acceptable limitation for the first version -- is an open
 * question this class deliberately does not attempt to answer on its own.
 *
 * **Unverified beyond compiling against the real Qt 6.8.3 and 6.12.0 Bluetooth
 * headers -- no real BLE hardware/adapter was available to actually run
 * this against.** Treat this class as a first draft to be validated on
 * real hardware before trusting it.
 */
class BluetoothAdvertiser : public QObject, public BluetoothPeripheralBackendInterface
{
  Q_OBJECT

public:
  /**
   * @param sends_scan_response Whether the platform sends a scan response beside the advertisement: false puts no beacon id on the air.
   * @param parent Optional QObject parent.
   */
  explicit BluetoothAdvertiser( bool sends_scan_response = BluetoothDefaults::c_platformSendsScanResponse, QObject* parent = Q_NULLPTR );
  ~BluetoothAdvertiser() override;

  void setObserver( BluetoothLinkObserverInterface* observer ) override;
  bool startAdvertising() override;
  void stopAdvertising() override;
  void setPresence( const QByteArray& value ) override;
  void setBeaconId( const QByteArray& beacon_id ) override;
  void setMeshConfig( const MeshConfig& config ) override;

  /** @brief Whether the advertisement is on the air now: the controller in its advertising state, no central connected. */
  [[nodiscard]] bool isOnAir() const;

  [[nodiscard]] bool sendsScanResponse() const noexcept;
  /** @brief What the next advertisement's scan response carries: the beacon id set, nothing without one or without a scan response. */
  [[nodiscard]] QLowEnergyAdvertisingData scanResponseData() const;

  /** @brief What a peripheral controller's error says about the search: BluetoothSearchProblem::None for one about a central's link. */
  [[nodiscard]] static BluetoothSearchProblem searchProblemOf( QLowEnergyController::Error error ) noexcept;

  /** @brief Testing only: where the connected central's address is read -- the controller's remoteAddress() until set; QLowEnergyController has no seam of its own. */
  void setRemoteAddressSourceForTest( std::function<QBluetoothAddress()> source );

private slots:
  /**
   * @brief Takes the central that connected: a link for the observer, once per central.
   *
   * **Deliberately reached from both the controller's connected() and its
   * stateChanged( ConnectedState )**: Qt's BlueZ backend, in the peripheral
   * role, only sets ConnectedState when a central arrives and never emits
   * connected(), while Android emits both. A second report of the same
   * central changes nothing.
   */
  void onControllerConnected();
  /** @brief The controller's state: ConnectedState is a central that connected (onControllerConnected()). */
  void onControllerStateChanged( QLowEnergyController::ControllerState state );
  void onControllerDisconnected();
  void onCharacteristicChanged( const QLowEnergyCharacteristic& characteristic, const QByteArray& value );
  void onDescriptorWritten( const QLowEnergyDescriptor& descriptor, const QByteArray& value );
  void onErrorOccurred( QLowEnergyController::Error error );

private:
  class Link;

  [[nodiscard]] QLowEnergyAdvertisingData buildAdvertisingData() const;
  /**
   * @brief Keys the connected central's link with its address once the platform names it, if the link has none yet.
   *
   * **Deliberately read again after the link is taken**: Qt 6.12's Android
   * backend emits stateChanged( ConnectedState ) before it sets the
   * address and connected() just after; BlueZ's D-Bus backend sets it only
   * at the central's first attribute write or subscription. The key is what
   * tells this side's own dial reported back as a central, so it must be
   * there before the link's deadline. Apple never names one.
   */
  void takeCentralAddress();
  /** @brief The connected central's address as the platform names it now: null where it names none yet (Android before connected(), BlueZ's D-Bus backend before the first write) or ever (Apple). */
  [[nodiscard]] QBluetoothAddress centralAddress() const;
  /** @brief Starts advertising on the controller there is: the service, and the beacon id in the scan response. */
  void advertise();
  /** @brief controller's advertisement ended, also one BlueZ has not answered yet, which Qt's own stop leaves on the air (BlueZAdvertisements). */
  static void takeOffTheAir( QLowEnergyController& controller );
  void teardownController();
  /** @brief Sends value to the central as a notification, **the one way out**: in its turn where the platform needs a pace (BluetoothDefaults::c_platformPacesNotifications), at once elsewhere. */
  bool notify( QLowEnergyService& service, const QLowEnergyCharacteristic& characteristic, const QByteArray& value );
  /** @brief The central is gone: its link object, and the notifications still waiting for it. */
  void forgetLink();

  /** @brief Link::close(): after BluetoothDefaults::c_linkCloseDelayMs, drops the central connected as link_generation, if it still is, and advertises again when advertising was on. */
  void scheduleDropCentral( quint64 link_generation );

  bool m_sendsScanResponse;
  BluetoothNotifyPacer* mp_notifyPacer; /**< Kept across centrals: what it learnt of the pace stays. */
  BluetoothLinkObserverInterface* m_observer = nullptr;
  QLowEnergyController* mp_controller = nullptr;
  QLowEnergyService* mp_service = nullptr;
  Link* mp_link = nullptr; // at most one, see class comment
  quint64 m_linkGeneration = 0; /**< Bumped for every central that connects -- see scheduleDropCentral(). */
  quint64 m_controllerGeneration = 0; /**< Bumped for every controller made -- see scheduleDropCentral(). */
  /**
   * The MTU the current controller's mtuChanged() last carried, -1 before it says one.
   *
   * **Deliberately kept rather than asked again**: on macOS and iOS the controller's mtu() runs a synchronous block on
   * Qt's Bluetooth queue and may emit mtuChanged() from inside it; a handler asking mtu() there blocks on the queue it
   * already holds, which the system ends by killing the process.
   */
  int m_reportedMtu = -1;
  bool m_isAdvertising = false; /**< Between startAdvertising() and stopAdvertising(), whether or not a central is connected. */
  QLowEnergyController::Error m_lastLoggedError = QLowEnergyController::NoError; /**< See onErrorOccurred(). */
  QByteArray m_presence; /**< The presence characteristic's value, kept for the next controller. */
  QByteArray m_beaconId; /**< The scan response's beacon id, kept for the next advertisement. */
  std::function<QBluetoothAddress()> m_remoteAddressSource; /**< setRemoteAddressSourceForTest()'s; empty: the controller's remoteAddress(). */
};

#endif // MM_BLUETOOTHADVERTISER_H
