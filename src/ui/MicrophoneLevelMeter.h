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

#ifndef MM_MICROPHONELEVELMETER_H
#define MM_MICROPHONELEVELMETER_H

#include <QAudioFormat>
#include <QElapsedTimer>
#include <QObject>

class AudioDeviceController;
class MicrophoneAccess;
class QAudioSource;
class QIODevice;

/**
 * @class MicrophoneLevelMeter
 * @brief How loud the chosen microphone hears the person, live, while its Settings page is in front.
 *
 * Published to QML as `microphoneLevelMeter`: the Microphone page sets
 * `active` while it is the page in front of a window that is shown, and
 * reads `level`, 0 to 1 -- Telegram Desktop's "Test microphone" bar and
 * WhatsApp Desktop's meter under its microphone list.
 *
 * **The microphone is open only while active**: setActive( false ) closes
 * it at once, and nothing else opens it, so the system's "microphone in
 * use" sign is never lit by a page nobody sees. The microphone's permission
 * is asked first, as every recording of BeeBEEP's does; refused, `denied`
 * says so and nothing opens.
 *
 * **The level is the loudest sample's, in decibels**: -60 dBFS and below
 * is 0, 0 dBFS is 1, so a voice at a normal distance fills about half of
 * it and silence shows nothing; it falls back slowly, as a meter's needle
 * does, so a word is seen and not only a flicker.
 */
class MicrophoneLevelMeter : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool active READ isActive WRITE setActive NOTIFY activeChanged )
  Q_PROPERTY( qreal level READ level NOTIFY levelChanged )
  Q_PROPERTY( bool denied READ isDenied NOTIFY deniedChanged )
  Q_PROPERTY( bool listening READ isListening NOTIFY listeningChanged )
public:
  /** @brief The quietest level the meter shows, in dBFS: below it the bar is empty. */
  static constexpr double c_floorDbfs = -60.0;
  /** @brief How often the level is told, at most: a bar needs no more. */
  static constexpr int c_reportIntervalMsecs = 50;
  /** @brief How much the shown level falls in one report when the voice stops (of the whole bar). */
  static constexpr double c_fallPerReport = 0.05;

  MicrophoneLevelMeter( AudioDeviceController& devices, MicrophoneAccess& access, QObject* parent = nullptr );
  ~MicrophoneLevelMeter() override;

  [[nodiscard]] bool isActive() const noexcept { return m_active; }
  /** @brief Opens the chosen microphone (after its permission) or closes it at once. */
  void setActive( bool active );
  [[nodiscard]] qreal level() const noexcept { return m_level; }
  [[nodiscard]] bool isDenied() const noexcept { return m_denied; }
  /** @brief The microphone is open and heard: false while the permission is asked, or when it would not open. */
  [[nodiscard]] bool isListening() const noexcept { return mp_source != nullptr; }

  /** @brief The meter's 0-1 for the loudest sample's magnitude (0-1 of full scale). */
  [[nodiscard]] static qreal levelForPeak( double peak ) noexcept;

signals:
  void activeChanged();
  void levelChanged();
  void deniedChanged();
  void listeningChanged();

private:
  void open();
  void close();
  void onReadyRead();
  void setLevel( qreal level );

  AudioDeviceController& m_devices;
  MicrophoneAccess& m_access;
  QAudioSource* mp_source{ nullptr }; // a child, made at each open
  QIODevice* mp_input{ nullptr };     // the source's own
  QAudioFormat m_format;
  QElapsedTimer m_sinceReport;
  double m_peak{ 0.0 };
  qreal m_level{ 0.0 };
  bool m_active{ false };
  bool m_denied{ false };
};

#endif // MM_MICROPHONELEVELMETER_H
