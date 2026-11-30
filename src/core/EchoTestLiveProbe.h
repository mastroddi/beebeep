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


#ifndef MM_ECHOTESTLIVEPROBE_H
#define MM_ECHOTESTLIVEPROBE_H

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QUuid>

#include <functional>

class PluginHostInterface;
class QTimer;

/**
 * @class EchoTestLiveProbe
 * @brief The test plugin's live-channel probe: synthetic frames at a steady rate one way, the delay, loss and order measured the other.
 *
 * Owned by an EchoTestPluginSession and handed out as its stateObject(),
 * which is how the console's `live_channel_probe` reaches it and how the
 * receiver's `liveChannelProbeReport` event leaves it. A frame is "BBPR",
 * the probe id, its index and the count (four big-endian quint32), padded
 * to the size asked, on stream 0. **The one-way delay is real only on one
 * machine**: the frame's timestamp is the sender's monotonic clock
 * (CLOCK_MONOTONIC, shared by every process of the machine), read again
 * at arrival -- two instances of the scenario harness share it; across two
 * machines only the spread would mean something.
 */
class EchoTestLiveProbe : public QObject
{
  Q_OBJECT
  Q_PROPERTY( quint32 framesSent READ framesSent )
  Q_PROPERTY( quint32 framesReceived READ framesReceived )
  Q_PROPERTY( quint32 framesOutOfOrder READ framesOutOfOrder )
public:
  /** The plugin stream the probe frames ride. */
  static constexpr quint8 c_streamId = 0;
  /** The smallest frame: the magic and the three numbers. */
  static constexpr int c_minFrameBytes = 16;
  /** The receiver reports this long after the last frame when the last index never came (lost): a test aid's constant, not a network number. */
  static constexpr int c_reportAfterSilenceMsecs = 1500;
  /** The most frames one probe's account keeps (the count is the sender's word): beyond it frames are ignored. A test aid's bound. */
  static constexpr quint32 c_maxRecordedFrames = 100000;

  explicit EchoTestLiveProbe( PluginHostInterface* host, QObject* parent = nullptr );

  /** @brief Test seam: the clock the delay is read on at arrival; QDeadlineTimer::current() by default (the steady clock, CLOCK_MONOTONIC on Linux), the channel's own media clock. */
  void setMediaClock( std::function<qint64()> media_msecs );

  /**
   * @brief Sends frames frames of bytes bytes at rate_hz a second to every participant the live channel reaches.
   * @return False without a live channel, with a probe already running, or for a nonsense argument.
   */
  bool start( int frames, int rate_hz, int bytes );

  /** @brief Frames of the last probe the channel took; what the console's get_plugin_session_state reads. */
  [[nodiscard]] quint32 framesSent() const noexcept { return m_framesTaken; }
  /** @brief Frames of the probe being received, or last received. */
  [[nodiscard]] quint32 framesReceived() const noexcept { return m_received; }
  [[nodiscard]] quint32 framesOutOfOrder() const noexcept { return m_outOfOrder; }

  /** @brief A live frame reached the session: a probe frame is counted, anything else ignored. */
  void onFrame( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes );

signals:
  /** @brief The receiver's account of one probe: expected, received, lost, out of order, the one-way delay's spread, the path. */
  void reportReady( const QJsonObject& report );
  /** @brief The sender's side: every frame of the probe was handed to the channel (sent counts the ones it took). */
  void sendingFinished( const QJsonObject& summary );

private slots:
  void sendNext();
  void report();

private:
  PluginHostInterface* mp_host; /**< The session's host endpoint, valid for the session's life. */
  QTimer* mp_sendTimer;
  QTimer* mp_silenceTimer;
  std::function<qint64()> m_mediaMsecs;

  // Sending
  quint32 m_probeId{ 0 };
  quint32 m_frameCount{ 0 };
  quint32 m_nextIndex{ 0 };
  quint32 m_framesTaken{ 0 };
  int m_frameBytes{ 0 };

  // Receiving: one probe at a time
  QUuid m_from;
  quint32 m_incomingProbeId{ 0 };
  quint32 m_expected{ 0 };
  quint32 m_received{ 0 };
  quint32 m_outOfOrder{ 0 };
  quint32 m_highestIndex{ 0 };
  bool m_receiving{ false };
  QList<qint64> m_delaysMsecs; /**< One per frame received: bounded by c_maxRecordedFrames. */
};

#endif // MM_ECHOTESTLIVEPROBE_H
