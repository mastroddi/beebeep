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

#ifndef MM_BLUETOOTHNOTIFYPACER_H
#define MM_BLUETOOTHNOTIFYPACER_H

#include "MeshConfig.h"

#include <QBluetoothUuid>
#include <QByteArray>
#include <QElapsedTimer>
#include <QList>
#include <QObject>

#include <functional>

class QTimer;

/**
 * @class BluetoothNotifyPacer
 * @brief Everything a peripheral sends to its central, in order, let out by the clock: a small burst, then bluetoothNotifyPerSecond.
 *
 * **Only where the platform drops what comes too fast**
 * (BluetoothDefaults::c_platformPacesNotifications): Android takes about 27
 * notifications and refuses the next ones until the radio has sent some. Its
 * answer, and the confirmation that comes for each, stay inside Qt, which
 * writes a refusal in the log and tells nobody. So the confirmations cannot
 * be waited for, and the clock is all there is.
 *
 * **Not only a guess**: a peer that missed chunks says so as it closes
 * (notePeerMissedChunks()), and the burst and the pace halve, down to a
 * quarter; they climb back an eighth at a time, each after a long stretch
 * with nothing missed. Kept in memory, across links.
 *
 * **One queue, whatever it carries**: the Message pair's chunks, the Hello,
 * the mesh's. A second way to the radio would fill the same place behind
 * this one's back. hasRoom() is what whoever fills it asks first, so a file
 * waits in its own queue, where a text can pass it.
 */
class BluetoothNotifyPacer : public QObject
{
  Q_OBJECT

public:
  /** @brief Hands one value to the stack as a notification of characteristic. */
  using Sink = std::function<void( const QBluetoothUuid& characteristic, const QByteArray& value )>;

  explicit BluetoothNotifyPacer( Sink sink, QObject* parent = nullptr );

  /** @brief Takes bluetoothNotifyBurst and bluetoothNotifyPerSecond, from the next notification on; a pace of 0 lets everything out at once. */
  void setConfig( const MeshConfig& config );

  /** @brief Queues value for characteristic: out now if the burst allows, else in its turn. */
  void enqueue( const QBluetoothUuid& characteristic, const QByteArray& value );

  /** @brief Whether less than a burst is waiting: a frame given now goes out soon. roomMade() says when it is so again. */
  [[nodiscard]] bool hasRoom() const noexcept;
  [[nodiscard]] qsizetype waitingCount() const noexcept;

  /** @brief The link is gone: what waits was for it, never for the next one. */
  void clear();

  /**
   * @brief The link is about to close: what waits goes now, or only the last of it when it is more than a burst.
   *
   * The last is the Bye, said just before. **Deliberately ahead of the pace**,
   * into the room the pace leaves: the program may be quitting, with no later
   * turn. Its number tells the central that chunks before it are missing,
   * which ends the connection there too, and at once.
   */
  void hurryOut();

  /** @brief The central missed some of our chunks: half the burst and half the pace from now on, down to a quarter. */
  void notePeerMissedChunks();

  /** @brief The notifications a second let out now. */
  [[nodiscard]] double currentPerSecond() const noexcept;

signals:
  /** @brief hasRoom() is true again. */
  void roomMade();

private:
  struct Notification
  {
    QBluetoothUuid characteristic;
    QByteArray value;
  };

  /** @brief Lets out what the clock allows, and starts the timer for the rest. */
  void pump();
  /** @brief The notifications that may go at once now, after a rest. */
  [[nodiscard]] double currentBurst() const noexcept;
  void noteSent();

  Sink m_sink;
  QTimer* mp_timer;
  QElapsedTimer m_refillClock;
  QList<Notification> m_waiting; /**< Oldest first. */
  int m_burst;
  int m_perSecond;
  double m_share{ 1.0 };         /**< Of the burst and the pace: 1 until a peer misses chunks. */
  double m_allowance;            /**< Notifications that may go now; refilled by the clock up to the burst. */
  int m_sentSinceShareChange{ 0 };
};

#endif // MM_BLUETOOTHNOTIFYPACER_H
