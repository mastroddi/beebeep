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

#ifndef MM_AUDIODEVICECONTROLLER_H
#define MM_AUDIODEVICECONTROLLER_H

#include "AudioDeviceEntry.h"

#include <QAudioDevice>
#include <QList>
#include <QObject>
#include <QVariantList>

#include <functional>

class QMediaDevices;
class QSettings;
class RingTone;

/**
 * @class AudioDeviceController
 * @brief The person's microphone and speaker: BeeBEEP's own choice, kept in the settings, followed by every sound it makes.
 *
 * Published to QML as `audioDevices`: Settings > Preferences shows the two
 * choices and their pages, the call's window its menu. The call, the voice
 * notes (recorded and played) and the ring all open what this says, so a
 * headset picked once serves them all -- one choice for the whole
 * application, as Telegram Desktop (Settings > Advanced > Call settings)
 * and WhatsApp Desktop (Settings > Video & voice) keep it.
 *
 * Each choice is two keys of `[Audio]`: the device's id in AudioDeviceChoice's
 * form and the name it had, so a device unplugged is still shown by its name
 * ("Jabra (not connected)") while the system's default stands in for it.
 * "System default" removes both keys: nothing is kept that the person did
 * not choose.
 *
 * **Deliberately not on a phone** (supported() false on Android and iOS):
 * there the system routes a call's voice -- earpiece, speaker, a Bluetooth
 * headset -- and neither WhatsApp nor Telegram lists devices.
 */
class AudioDeviceController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool supported READ isSupported CONSTANT )
  Q_PROPERTY( QVariantList microphones READ microphones NOTIFY devicesChanged )
  Q_PROPERTY( QVariantList speakers READ speakers NOTIFY devicesChanged )
  Q_PROPERTY( QString microphone READ microphone NOTIFY choiceChanged )
  Q_PROPERTY( QString microphoneName READ microphoneName NOTIFY choiceChanged )
  Q_PROPERTY( bool microphoneConnected READ isMicrophoneConnected NOTIFY devicesChanged )
  Q_PROPERTY( bool microphoneMissing READ isMicrophoneMissing NOTIFY devicesChanged )
  Q_PROPERTY( QString speaker READ speaker NOTIFY choiceChanged )
  Q_PROPERTY( QString speakerName READ speakerName NOTIFY choiceChanged )
  Q_PROPERTY( bool speakerConnected READ isSpeakerConnected NOTIFY devicesChanged )
public:
  /** @brief The connected devices of one direction; a test hands its own. */
  using DeviceLister = std::function<QList<AudioDeviceEntry>( QAudioDevice::Mode mode )>;

  /** @brief The `[Audio]` key holding the chosen microphone's id; read by the plugin host too. */
  static constexpr const char* c_microphoneKey = "Audio/Microphone";
  /** @brief The `[Audio]` key holding the chosen speaker's id; read by the plugin host too. */
  static constexpr const char* c_speakerKey = "Audio/Speaker";

  explicit AudioDeviceController( QSettings& settings, QObject* parent = nullptr );
  ~AudioDeviceController() override;

  /** @brief Lists the devices with lister instead of Qt Multimedia's, and reads them again now. */
  void setDeviceLister( DeviceLister lister );
  /** @brief What playTestSound() plays: the ring, one cycle. Not owned. */
  void setTestSound( RingTone* ring_tone ) noexcept { mp_testSound = ring_tone; }
  /**
   * @brief Called at each choice, the setting already written, before choiceChanged() is emitted.
   *
   * **Deliberately a handler, not a connection to choiceChanged()**: what
   * must hear the choice before anyone acts on it (Core, which a call asks
   * for its devices) cannot be a C++ connection, because QML's handlers of
   * a signal run before every C++ connection to it -- the call window's
   * handler asks the call to reopen its devices, and the call would read
   * the choice before this one.
   */
  void setChoiceHandler( std::function<void()> handler ) { m_choiceHandler = std::move( handler ); }

  [[nodiscard]] static bool isSupported() noexcept;
  /** @brief The devices of one direction the system lists now, through Qt Multimedia: the lister of every run but a test's. */
  [[nodiscard]] static QList<AudioDeviceEntry> systemDeviceList( QAudioDevice::Mode mode );
  /**
   * @brief For development runs (`--no-microphone`): no microphone, and the speakers systemDeviceList() lists.
   *
   * **Deliberately a lister, not a flag of its own**: everything that
   * refuses for want of a microphone -- the call button, the voice note's,
   * the call answered by itself -- reads isMicrophoneMissing(), so a
   * screenshot of a computer with no microphone goes the way a real one
   * does.
   */
  [[nodiscard]] static QList<AudioDeviceEntry> systemDevicesWithoutMicrophones( QAudioDevice::Mode mode );
  /**
   * @brief For development runs (`--synthetic-microphone`): the system's devices and the synthetic microphone those runs record from.
   *
   * **Deliberately listed**: a run that records from a synthetic voice has a
   * microphone, so nothing refuses for want of one -- a screenshot's window
   * on a display with no sound card shows a computer that can call. Its id,
   * c_syntheticMicrophoneId, is no device's: chosen, it resolves to the
   * system's default as any device not connected does.
   */
  [[nodiscard]] static QList<AudioDeviceEntry> systemDevicesWithSyntheticMicrophone( QAudioDevice::Mode mode );
  /** @brief The synthetic microphone's id in systemDevicesWithSyntheticMicrophone(): BeeBEEP's own words, never a system's device id. */
  static constexpr const char* c_syntheticMicrophoneId = "beebeep-synthetic-microphone";

  /** @brief The connected microphones, each `{ value, name }`, `value` being the setting's form of its id. */
  [[nodiscard]] QVariantList microphones() const;
  /** @brief The connected speakers, each `{ value, name }`. */
  [[nodiscard]] QVariantList speakers() const;

  /** @brief The chosen microphone in the setting's form; empty for the system's default. */
  [[nodiscard]] QString microphone() const;
  /** @brief The chosen microphone's name, the one it had when chosen if it is not connected; empty for the default. */
  [[nodiscard]] QString microphoneName() const;
  [[nodiscard]] bool isMicrophoneConnected() const;
  /**
   * @brief True when the system lists no microphone at all: a call or a voice note cannot be made.
   *
   * **Deliberately false where nothing is listed** (a phone: isSupported()): what this side cannot see never refuses.
   */
  [[nodiscard]] bool isMicrophoneMissing() const;
  [[nodiscard]] QString speaker() const;
  [[nodiscard]] QString speakerName() const;
  [[nodiscard]] bool isSpeakerConnected() const;

  /** @brief Chooses the microphone whose setting value is value; empty for the system's default. A value not connected is refused. */
  Q_INVOKABLE void chooseMicrophone( const QString& value );
  /** @brief Chooses the speaker whose setting value is value; empty for the system's default. */
  Q_INVOKABLE void chooseSpeaker( const QString& value );
  /** @brief Plays the ring's cycle once on the chosen speaker, so the person hears where it goes. */
  Q_INVOKABLE void playTestSound();

  /** @brief The microphone to open now: the chosen one if connected, else the system's default (a voice's). */
  [[nodiscard]] QAudioDevice microphoneDevice() const;
  /** @brief The speaker to open now for a sound (the ring, a voice note): the chosen one if connected, else the system's default. */
  [[nodiscard]] QAudioDevice speakerDevice() const;

signals:
  /** @brief A device came or went. */
  void devicesChanged();
  /** @brief A choice changed, here or by another of BeeBEEP's windows. */
  void choiceChanged();

private:
  void readDevices();
  void choose( QAudioDevice::Mode mode, const QString& value );
  [[nodiscard]] static QVariantList entries( const QList<AudioDeviceEntry>& devices );
  [[nodiscard]] static bool contains( const QList<AudioDeviceEntry>& devices, const QString& value );

  QSettings& m_settings;
  DeviceLister m_lister;
  QMediaDevices* mp_mediaDevices{ nullptr }; // a child: tells a device that came or went
  RingTone* mp_testSound{ nullptr };
  std::function<void()> m_choiceHandler;
  QList<AudioDeviceEntry> m_microphones;
  QList<AudioDeviceEntry> m_speakers;
};

#endif // MM_AUDIODEVICECONTROLLER_H
