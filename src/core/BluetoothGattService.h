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

#ifndef MM_BLUETOOTHGATTSERVICE_H
#define MM_BLUETOOTHGATTSERVICE_H

#include "BluetoothGattServiceInterface.h"

#include <QObject>
#include <QString>

class BluetoothGattWriteQueue;
class QLowEnergyService;

/**
 * @class BluetoothGattService
 * @brief The real BluetoothGattServiceInterface: Qt's QLowEnergyService, and its confirmations and lost writes told to one BluetoothGattWriteQueue.
 *
 * A child of the service: it goes with it. Lost writes are seen by
 * BluetoothGattWriter::watchWriteErrors(), the one function that sees them.
 */
class BluetoothGattService : public QObject, public BluetoothGattServiceInterface
{
  Q_OBJECT

public:
  /**
   * @param service The remote service written into; the parent.
   * @param who Who writes, for the log.
   */
  BluetoothGattService( QLowEnergyService& service, const QString& who );

  void write( const QBluetoothUuid& characteristic, const QByteArray& value, bool with_response ) override;

  /** @brief Tells queue of every confirmed write (characteristicWritten()) and every lost one, from now on. */
  void report( BluetoothGattWriteQueue& queue );

private:
  QLowEnergyService& m_service;
  QString m_who;
};

#endif // MM_BLUETOOTHGATTSERVICE_H
