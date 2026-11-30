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

#ifndef MM_AUDIODEVICECHOICE_H
#define MM_AUDIODEVICECHOICE_H

#include <QAudioDevice>
#include <QByteArray>
#include <QList>
#include <QString>

/**
 * @class AudioDeviceChoice
 * @brief The person's microphone or speaker, as the settings keep it, turned into the device to open.
 *
 * A choice is kept as the device's own id (`QAudioDevice::id()`) in
 * base64url, empty for "the system's default"; settingValue() and
 * deviceId() are the two directions, so every reader and writer of the
 * choice agrees on its form.
 *
 * **A chosen device that is not connected opens the system's default**,
 * and the choice stays: plugged in again, it is taken again at the next
 * open, as Telegram Desktop and WhatsApp Desktop do with a headset.
 *
 * **Two system defaults, by use**: a voice (a call, a voice note's
 * recording) takes the system's default for communication where the
 * system has one, a sound (the ring, a voice note played) its default for
 * everything else -- so a ring is heard on the computer's speakers while
 * a headset waits on the desk: on Windows the default communication
 * device and the default device of the Sound settings, as Teams and Skype
 * use them. Where the system has a single default the two are the same
 * device.
 */
class AudioDeviceChoice
{
public:
  /** @brief What the device is opened for: it decides which system default "no choice" means. */
  enum class Use
  {
    Voice, /**< A call, a voice note's recording: the system's default for communication. */
    Sound  /**< The ring, a voice note played: the system's default. */
  };

  /** @brief The settings' form of a device id: base64url, no padding; empty stays empty. */
  [[nodiscard]] static QString settingValue( const QByteArray& device_id );
  /** @brief The device id a setting holds; empty for "the system's default" or a value that is not base64url. */
  [[nodiscard]] static QByteArray deviceId( const QString& setting_value );

  /**
   * @brief Which of the connected ids to open: the chosen one if connected, else the system's default, else -1.
   *
   * The whole rule, on ids alone so a test needs no sound card:
   * resolve() hands it the system's devices.
   */
  [[nodiscard]] static qsizetype pick( const QList<QByteArray>& connected_ids, const QByteArray& chosen_id,
                                       const QByteArray& default_id );

  /**
   * @brief The device to open for mode and use, from the setting's value; a null device when the system has none.
   *
   * Logs which device was taken and why, once per call: a person's "I hear
   * nothing" starts from that line.
   */
  [[nodiscard]] static QAudioDevice resolve( QAudioDevice::Mode mode, const QString& setting_value, Use use );
  /** @brief resolve() from the device id itself (empty: no choice), as the call plugin has it from the host. */
  [[nodiscard]] static QAudioDevice resolveId( QAudioDevice::Mode mode, const QByteArray& chosen_id, Use use );
  /** @brief The connected device whose id is device_id; a null device when none is. */
  [[nodiscard]] static QAudioDevice deviceById( QAudioDevice::Mode mode, const QByteArray& device_id );

  /** @brief The id of the system's default device for mode and use; empty when it has none. */
  [[nodiscard]] static QByteArray systemDefaultId( QAudioDevice::Mode mode, Use use );
};

#endif // MM_AUDIODEVICECHOICE_H
