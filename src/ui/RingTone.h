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


#ifndef MM_RINGTONE_H
#define MM_RINGTONE_H

#include <QAudioDevice>
#include <QAudioFormat>
#include <QByteArray>
#include <QObject>

#include <functional>

class QAudioSink;
class QBuffer;

/**
 * @class RingTone
 * @brief BeeBEEP's own ring, generated in code: a telephone's double ring, repeated until stop().
 *
 * **No third-party file**: two bursts of 440 + 480 Hz (0.4 s each, 0.2 s
 * apart) then 2 s of silence, synthesized once into PCM and played
 * by a QAudioSink, stopped and started again each time the cycle has played. Whether it
 * plays at all -- the system's quiet, a muted chat -- is RingController's
 * decision; this class only sounds.
 *
 * **It plays on the person's speaker** (setDeviceProvider(), read at
 * each start): a speaker chosen while it is silent is the next ring's.
 * **In a format the speaker takes, on all its channels**: 16-bit at
 * c_sampleRate with the speaker's own channel count, each channel the
 * same sample, when the device says it supports it, else the device's
 * preferred format (formatFor(), AudioOutputFormat's rule), the cycle
 * synthesized in it. A sink opened on a format the device refuses plays
 * nothing, and a mono one on a speaker set up as 5.1 reaches its centre
 * channel alone: either way no error a person sees.
 *
 * **A speaker's test says in the log what became of it**: the sink's
 * states and errors, how much was played and, on Windows, the volume and
 * the mute before and after.
 *
 * **The sound is behind startSound()/stopSound()**, as NotificationSound's
 * beep is, so a test counts the rings without a sound card.
 */
class RingTone : public QObject
{
  Q_OBJECT
public:
  /** @brief The cycle's sample rate: speech-band tones need no more. */
  static constexpr int c_sampleRate = 24000;

  /** @brief Names the speaker to play on, asked at each start. */
  using DeviceProvider = std::function<QAudioDevice()>;

  explicit RingTone( QObject* parent = nullptr );
  ~RingTone() override;

  /** @brief Plays on what provider names; the system's default while none is set. */
  void setDeviceProvider( DeviceProvider provider ) { m_deviceProvider = std::move( provider ); }

  /** @brief Starts ringing; harmless while it rings. */
  void start();
  /** @brief Stops at once; harmless when silent. */
  void stop();
  [[nodiscard]] bool isRinging() const noexcept { return m_ringing; }
  /** @brief Plays the cycle once, a speaker's test; nothing while it rings. */
  void playOnce();
  [[nodiscard]] bool isPlayingOnce() const noexcept { return m_playingOnce; }

  /** @brief The ring's format where there is no speaker to ask: 16-bit mono at c_sampleRate. */
  [[nodiscard]] static QAudioFormat wantedFormat();

  /** @brief 16-bit at c_sampleRate on device's own channels when it supports it, else its preferred format; wantedFormat() for a null device. */
  [[nodiscard]] static QAudioFormat formatFor( const QAudioDevice& device );

  /**
   * @brief One cycle of the ring as PCM in format: what is played, and what a test reads.
   * @param format Its sample rate, channels (each the same sample) and sample format; native byte order.
   * @return The cycle; empty for an invalid format.
   */
  [[nodiscard]] static QByteArray cycle( const QAudioFormat& format = wantedFormat() );

protected:
  /** @brief Plays the cycle in a loop. A test overrides it. */
  virtual void startSound();
  /** @brief Stops the loop. A test overrides it. */
  virtual void stopSound();

private:
  void playCycle();
  void onSinkStateChanged();
  /** @brief Stops the sink and deletes it: the next start opens the speaker again. */
  void letSinkGo();
  /** @brief The sink's state, error and progress, and Windows' volumes, for the log of a test. */
  [[nodiscard]] QString testFacts() const;

  DeviceProvider m_deviceProvider;
  QByteArray m_cycle;
  QByteArray m_sinkDeviceId; // the device mp_sink plays on
  QAudioSink* mp_sink{ nullptr }; // a child, made at each start
  QBuffer* mp_buffer{ nullptr };  // a child
  bool m_ringing{ false };
  bool m_playingOnce{ false };
  bool m_unavailableReported{ false };
};

#endif // MM_RINGTONE_H
