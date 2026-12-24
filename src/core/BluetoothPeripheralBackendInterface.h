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

#ifndef MM_BLUETOOTHPERIPHERALBACKENDINTERFACE_H
#define MM_BLUETOOTHPERIPHERALBACKENDINTERFACE_H

#include <QByteArray>

class BluetoothLinkObserverInterface;
struct MeshConfig;

/**
 * @class BluetoothPeripheralBackendInterface
 * @brief The peripheral-role actions BluetoothAdvertiser needs: advertise the fixed GATT service, accept incoming links.
 *
 * Deliberately a small BeeBEEP-owned abstraction rather than a direct
 * dependency on QLowEnergyController: QLowEnergyController has private
 * constructors, only static
 * createCentral()/createPeripheral() factories, and no virtual methods at
 * all, so it cannot itself be faked for tests the way DatabaseMain's own
 * protected-virtual seam fakes disk access. The real adapter implements
 * this over the real Qt Bluetooth LE API; a fully in-memory fake
 * implements it for tests, with neither BluetoothAdvertiser nor its tests
 * needing to know which.
 */
class BluetoothPeripheralBackendInterface
{
public:
  virtual ~BluetoothPeripheralBackendInterface() = default;

  /**
   * @brief Registers who gets told about links this backend establishes and the bytes that arrive on them.
   * @param observer Not owned; must outlive this backend or be cleared again before it is destroyed.
   */
  virtual void setObserver( BluetoothLinkObserverInterface* observer ) = 0;

  /**
   * @brief Starts advertising the fixed GATT service, making this device discoverable to a scanning central.
   * @return True if advertising started successfully.
   */
  virtual bool startAdvertising() = 0;

  /**
   * @brief Stops advertising. Already-established links are unaffected.
   */
  virtual void stopAdvertising() = 0;

  /**
   * @brief Sets the value of the presence characteristic, served to every reader alike; empty serves nothing.
   *
   * **Deliberately a default body**, as setBeaconId(): a backend that
   * serves no presence (a test's) ignores it.
   */
  virtual void setPresence( const QByteArray& value ) { Q_UNUSED( value ); }

  /** @brief Sets the beacon id of the scan response (BluetoothBeaconId), restarting an advertisement on the air; empty sends no scan response. */
  virtual void setBeaconId( const QByteArray& beacon_id ) { Q_UNUSED( beacon_id ); }

  /** @brief The mesh's numbers the backend uses itself: bluetoothNotifyBurst and bluetoothNotifyPerSecond, from now on. */
  virtual void setMeshConfig( const MeshConfig& config ) { Q_UNUSED( config ); }
};

#endif // MM_BLUETOOTHPERIPHERALBACKENDINTERFACE_H
