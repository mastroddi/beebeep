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

#ifndef MM_BLUETOOTHGATTWRITEQUEUE_H
#define MM_BLUETOOTHGATTWRITEQUEUE_H

#include "MeshConfig.h"

#include <QBluetoothUuid>
#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>

class BluetoothGattServiceInterface;
class QTimer;

/**
 * @class BluetoothGattWriteQueue
 * @brief One remote service's writes, in order: with response one handed to the stack at a time, the next once it is confirmed; without, all at once.
 *
 * **With response or without is bluetoothWriteWithResponse**, so the two
 * can be timed in one build; either way every write goes through here, the
 * one place. Without response the queue waits for nothing: each write goes
 * to the stack at once, in order, nothing confirms it and nothing times out.
 *
 * **With response, on every platform**: the peer's
 * stack acknowledges each write (on BlueZ only after the application took
 * it), so a write is either confirmed (`characteristicWritten()`) or
 * refused, never dropped in silence. A write without response may be lost
 * on the way with nobody told: Darwin writes on without asking whether
 * CoreBluetooth can take one, and Android reports a congested link as
 * success or failure depending on timing, while the chunk was in fact
 * accepted. The cost is speed: about one chunk per two connection events.
 *
 * **Deliberately never written again**: a refused or failed write may still
 * have reached the peer, and written a second time it would arrive twice
 * and break the stream as badly as a hole. It is lost: writeLost() names
 * its characteristic (Qt's error does not), and the queue goes on.
 *
 * A write neither confirmed nor refused within bluetoothWriteTimeoutMsecs
 * is lost the same way: Qt's Android backend gives one up after 3 s and
 * reports nothing.
 */
class BluetoothGattWriteQueue : public QObject
{
  Q_OBJECT

public:
  /**
   * @param service Where the writes go; must outlive this queue.
   * @param who Who writes, for the log.
   * @param parent Optional QObject parent.
   */
  BluetoothGattWriteQueue( BluetoothGattServiceInterface& service, const QString& who, QObject* parent = nullptr );

  /** @brief Takes bluetoothWriteTimeoutMsecs and bluetoothWriteWithResponse, from the next write on. */
  void setConfig( const MeshConfig& config );

  /** @brief Queues value for characteristic: written once the writes before it are confirmed, or at once without response. */
  void enqueue( const QBluetoothUuid& characteristic, const QByteArray& value );

  /** @brief The stack confirmed a write into characteristic: the one in flight. */
  void onWritten( const QBluetoothUuid& characteristic );
  /** @brief The stack refused a write after it was queued: the one in flight, or one unknown when none is. */
  void onWriteFailed();

  /** @brief Writes waiting or in flight. */
  [[nodiscard]] qsizetype pendingCount() const noexcept;

signals:
  /** @brief A write was lost: refused, or never confirmed. A null characteristic when the queue cannot tell which. */
  void writeLost( const QBluetoothUuid& characteristic );

private:
  struct Write
  {
    QBluetoothUuid characteristic;
    QByteArray value;
  };

  /** @brief Hands the stack the oldest write, when none is in flight. */
  void pump();
  /** @brief The write in flight is lost: dropped, reported, the next one written. */
  void loseFront( const char* why );
  void onTimeout();

  BluetoothGattServiceInterface& m_service;
  QString m_who;
  int m_timeoutMsecs{ 3500 };
  QList<Write> m_writes; /**< Oldest first; the first is with the stack while m_isInFlight. */
  bool m_withResponse{ false }; /**< bluetoothWriteWithResponse: each write waits for the one before to be confirmed. */
  bool m_isInFlight{ false };
  QTimer* mp_timeoutTimer;
};

#endif // MM_BLUETOOTHGATTWRITEQUEUE_H
