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

#ifndef MM_SMARTBLUETOOTHREADQUEUE_H
#define MM_SMARTBLUETOOTHREADQUEUE_H

#include "MeshConfig.h"

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>

/**
 * @class SmartBluetoothReadQueue
 * @brief Chooses which device heard over Bluetooth is dialed next to read its presence, and when.
 *
 * Every beacon id not read yet asks for a dial (connect, read one value,
 * hang up). The dials are budgeted: one every
 * bluetoothReadIntervalMsecs, each given up after bluetoothReadTimeoutMsecs,
 * no more in flight than the links left under bluetoothMaxLinks, at most
 * bluetoothReadQueue waiting -- **the nearest first** (the strongest
 * signal: the one most likely to answer, and the one most likely still in
 * range when the read comes). A device weaker than bluetoothRssiGateDbm is
 * not queued; one not heard again for bluetoothNearbyLeaseSecs has walked
 * away and leaves the queue; a full queue drops its weakest for a
 * stronger newcomer.
 *
 * **Pure**: the caller passes the clock and the links up, dials what
 * next() gives, reports the end with finished() and cancels what
 * timedOut() gives.
 */
class SmartBluetoothReadQueue
{
public:
  /** @brief A device waiting for its read, or being read. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Candidate
  {
    QByteArray key;      /**< BluetoothBeaconMap::keyOf(). */
    QString deviceKey;   /**< Where to dial. */
    int rssi{ 0 };
    qint64 lastHeardMsecs{ 0 };
    qint64 deadlineMsecs{ 0 }; /**< In flight: given up at this. */
  };

  /** @brief Takes the read budget's numbers from config; live from the next call. */
  void setConfig( const MeshConfig& config ) noexcept;

  /**
   * @brief Asks a read for key, heard now from device_key at rssi; heard again, it only refreshes the candidate.
   * @return False when it was not queued: weaker than the gate, or weaker than everyone in a full queue.
   */
  bool offer( const QByteArray& key, const QString& device_key, int rssi, qint64 now_msecs );

  /**
   * @brief The candidate to dial now, moved in flight; none while the pace, the links or the queue say no.
   * @param links_up GATT links open now, of every kind, but those of the reads in flight: they are counted here already.
   * @param now_msecs The caller's monotonic clock in milliseconds: paces the reads and ages out stale candidates.
   */
  [[nodiscard]] std::optional<Candidate> next( int links_up, qint64 now_msecs );

  /**
   * @brief A read of key begins now on a link up already, a search's dial on sight: in flight as one next() gave, until its own deadline.
   *
   * **Deliberately outside the pace**: it costs no dial. No longer waiting, if it was.
   */
  void began( const QByteArray& key, const QString& device_key, qint64 now_msecs, qint64 deadline_msecs );

  /** @brief key's read ended, answered or failed: no longer in flight. A no-op for a key not in flight. */
  void finished( const QByteArray& key );

  /** @brief The reads in flight past their deadline, no longer in flight: the caller cancels their dials. */
  [[nodiscard]] QList<Candidate> timedOut( qint64 now_msecs );

  /** @brief Forgets key, waiting or in flight. */
  void remove( const QByteArray& key );

  /** @brief When next() or timedOut() may have something, on the caller's clock; -1 when nothing waits. links_up as next(). */
  [[nodiscard]] qint64 nextDueMsecs( int links_up, qint64 now_msecs ) const;

  /** @brief Whether key waits for its read or is being read. */
  [[nodiscard]] bool contains( const QByteArray& key ) const;

  [[nodiscard]] int waiting() const noexcept;
  [[nodiscard]] int inFlight() const noexcept;

private:
  /** @brief Drops the waiting candidates not heard for the stale time. */
  void dropStale( qint64 now_msecs );
  [[nodiscard]] bool hasRoom( int links_up ) const noexcept;

  QList<Candidate> m_waiting;  /**< In the order offered: equal signals go first come, first served. */
  QList<Candidate> m_inFlight;
  qint64 m_lastDialMsecs{ -1 };
  qint64 m_intervalMsecs{ 500 };
  qint64 m_timeoutMsecs{ 8000 };
  int m_queueSize{ 100 };
  int m_maxLinks{ 6 };
  int m_rssiGateDbm{ -90 };
  qint64 m_staleMsecs{ 30000 };
};

#endif // MM_SMARTBLUETOOTHREADQUEUE_H
