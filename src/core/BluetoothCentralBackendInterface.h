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

#ifndef MM_BLUETOOTHCENTRALBACKENDINTERFACE_H
#define MM_BLUETOOTHCENTRALBACKENDINTERFACE_H

#include "MeshConfig.h"

#include <QString>

class BluetoothLinkObserverInterface;

/**
 * @class BluetoothCentralBackendInterface
 * @brief The central-role actions BluetoothDiscoverer needs: scan for the fixed GATT service, dial out to a match.
 *
 * Deliberately a small BeeBEEP-owned abstraction rather than a direct
 * dependency on QBluetoothDeviceDiscoveryAgent/QLowEnergyController --
 * see BluetoothPeripheralBackendInterface's own comment for the full rationale.
 * The real adapter (BluetoothDiscoverer) implements this over the real
 * Qt Bluetooth LE API; a fully in-memory
 * fake implements it for tests.
 */
class BluetoothCentralBackendInterface
{
public:
  virtual ~BluetoothCentralBackendInterface() = default;

  /**
   * @brief Registers who gets told about links this backend establishes and the bytes that arrive on them.
   * @param observer Not owned; must outlive this backend or be cleared again before it is destroyed.
   */
  virtual void setObserver( BluetoothLinkObserverInterface* observer ) = 0;

  /**
   * @brief Starts a scan for devices advertising the fixed GATT service, reporting each one heard and, while setDialsOnSight() says so, dialing it.
   *
   * Called again while scanning, it carries on: a backend that scans by
   * passes makes its next pass.
   * @return True if the scan started successfully.
   */
  virtual bool startScanning() = 0;

  /**
   * @brief Stops scanning. Already-established links are unaffected.
   */
  virtual void stopScanning() = 0;

  /** @brief The adapter went off: the next startScanning() builds its scanner anew, trusting nothing the old one says of itself. */
  virtual void resetScanner() {}

  // **Deliberately default bodies below**, as the link's own additions: a
  // backend of a test that injects its links has no dial of its own.

  /**
   * @brief Whether a scan dials every BeeBEEP device it hears -- a search the user pressed, the default -- or only those dial() names.
   *
   * Off, a device heard is only reported (onBeaconHeard()): the always-on
   * air decides whom it dials, and when.
   */
  virtual void setDialsOnSight( bool dials_on_sight ) { Q_UNUSED( dials_on_sight ); }

  /** @brief The mesh's numbers the backend uses itself: the write queue's bluetoothWriteTimeoutMsecs, for its links from now on. */
  virtual void setMeshConfig( const MeshConfig& config ) { Q_UNUSED( config ); }

  /**
   * @brief Dials one device a scan heard: its link comes through onLinkEstablished(), or the failure through onDialFailed().
   * @param device_key As onBeaconHeard() gave it.
   * @return False, with nothing reported later, for a device not heard lately or dialed already.
   */
  virtual bool dial( const QString& device_key ) { Q_UNUSED( device_key ); return false; }

  /** @brief Gives up a dial() whose link is not established yet, with nothing reported for it; a no-op once it is (close the link) or for a device not being dialed. */
  virtual void cancelDial( const QString& device_key ) { Q_UNUSED( device_key ); }

  /**
   * @brief Whether closing this side's last GATT client on an LE connection ends that connection, whatever the other side's client still carries there.
   *
   * **True on Android**: its stack counts only local GATT clients as holding
   * a link and ends it after an idle timer of 4 s. **True on BlueZ**: its
   * disconnect is the device's, every link with that address, about 2 s
   * later (5.82, watched with a Mac). A phone that dials from an address of
   * its own, other than the one it is dialed at, is another device there:
   * no shared link is found for it, and a close goes on as before.
   * **False on Apple, unverified**: CoreBluetooth has not been
   * seen closing a central under a link the other side holds.
   */
  [[nodiscard]] virtual bool closingEndsSharedConnection() const noexcept { return false; }

  /**
   * @brief Whether a dial still waiting is reported established when the device dialed makes a link of its own to this side.
   *
   * **True on BlueZ** (5.82 with Qt 6.12, watched with a Mac): the device
   * shows connected, whoever connected it, and the dial's own answer, never
   * coming, fails that link alone 25 s after it was made.
   */
  [[nodiscard]] virtual bool waitingDialTakesTheirLink() const noexcept { return false; }
};

#endif // MM_BLUETOOTHCENTRALBACKENDINTERFACE_H
