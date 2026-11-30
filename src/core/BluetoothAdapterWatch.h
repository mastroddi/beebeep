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


#ifndef MM_BLUETOOTHADAPTERWATCH_H
#define MM_BLUETOOTHADAPTERWATCH_H

#include "BluetoothSearchProblem.h"
#include "MeshConfig.h"

#include <QBluetoothLocalDevice>
#include <QObject>

class BluetoothLocalDeviceInterface;
class QTimer;

/**
 * @class BluetoothAdapterWatch
 * @brief Whether this machine's Bluetooth adapter is powered: poweredChanged() at each change, for BluetoothManager to leave the air and come back.
 *
 * The platform's word is the source: QBluetoothLocalDevice's
 * hostModeStateChanged() (Android: the adapter's scan mode broadcast;
 * BlueZ: the adapter's Powered property; Windows: the radio's state;
 * macOS: CoreBluetooth's state).
 *
 * **Deliberately read again every bluetoothAdapterPollMsecs while it
 * matters** -- while the adapter is off, and while the search reports a
 * problem: a phone that never sends the broadcast must not keep BeeBEEP off
 * the air for good, and a backend's error may come before the adapter says
 * it is off. With the adapter on and no problem, nothing is read.
 *
 * **Deliberately never opened before the Bluetooth permission is granted**
 * (BluetoothLocalDeviceInterface::isPermitted(), read without asking): on
 * macOS opening the adapter may itself raise the system's question, and only
 * a person's tap asks. Until then start() leaves it idle and reports nothing;
 * a later start() -- each search, the air turning on -- opens it once
 * granted. Linux and Windows are always granted: opened at the first start().
 *
 * **No adapter on this machine is a state, not a failure to retry**:
 * reported once as not powered, adapterAbsentChanged() saying why, then
 * asked about every bluetoothAdapterAbsentPollSecs; one found later is opened
 * afresh and read. Known on desktop Linux only (hasAdapter()). An invalid
 * device with no such word -- iOS, where Qt has no local device whatever the
 * phone has -- reports nothing: the backends' own errors say what is wrong.
 */
class BluetoothAdapterWatch : public QObject
{
  Q_OBJECT

public:
  /**
   * @param device The adapter read; must outlive this watch.
   * @param parent Optional QObject parent.
   */
  explicit BluetoothAdapterWatch( BluetoothLocalDeviceInterface& device, QObject* parent = nullptr );

  /** @brief Whether mode is a powered adapter's: every mode but HostPoweredOff. */
  [[nodiscard]] static bool isPoweredMode( QBluetoothLocalDevice::HostMode mode ) noexcept;

  /** @brief The adapter's state as last reported: powered until the platform says otherwise. */
  [[nodiscard]] bool isPowered() const noexcept;

public slots:
  /** @brief Opens the adapter, on the thread that reads it, once the permission is granted (idle until then; call again); an adapter off now is reported at once. */
  void start();
  /** @brief Takes bluetoothAdapterPollMsecs, from the next read on. */
  void setConfig( const MeshConfig& config );
  /** @brief The search's problem, as BluetoothManager reports it: any but None keeps the reads going. */
  void setSearchProblem( BluetoothSearchProblem problem );

signals:
  /** @brief The adapter was switched off (false) or on again (true). */
  void poweredChanged( bool powered );
  /**
   * @brief Each read of the adapter, a change or not: powered or not now.
   *
   * **Deliberately said again when nothing changed**: the reads go on while a search has a problem, and a powered
   * read is then the moment to try again what the problem stopped (a start refused just after the adapter came on).
   */
  void poweredRead( bool powered );
  /**
   * @brief This machine has no adapter (true), or one has appeared (false): always before the poweredRead() that follows.
   */
  void adapterAbsentChanged( bool absent );

private:
  /** @brief The one place a host mode is taken: reported on a change, the reads started or stopped. */
  void take( QBluetoothLocalDevice::HostMode mode );
  void onPoll();
  /** @brief No adapter: said once, as not powered, and asked about rarely from now on. */
  void noteAdapterAbsent();
  /** @brief Starts or stops the reads as the state asks. */
  void reconsiderPoll();

  BluetoothLocalDeviceInterface& m_device;
  bool m_isPowered{ true };
  bool m_isStarted{ false };
  bool m_isWaitingForPermission{ false };
  bool m_isAdapterAbsent{ false };
  int m_absentPollMsecs{ MeshConfig().bluetoothAdapterAbsentPollSecs * 1000 };
  bool m_hasSearchProblem{ false };
  int m_pollMsecs{ 3000 };
  QTimer* mp_pollTimer;
};

#endif // MM_BLUETOOTHADAPTERWATCH_H
