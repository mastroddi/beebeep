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

#ifndef MM_NOTIFICATIONSOUND_H
#define MM_NOTIFICATIONSOUND_H

#include <QElapsedTimer>
#include <QObject>
#include <QUrl>

class CoreClient;
class QSoundEffect;
class SystemQuietProbe;

/**
 * @class NotificationSound
 * @brief BeeBEEP's own beep, played with a notification the system shows silently.
 *
 * A common system sound does not say that it is BeeBEEP, so the
 * notification asks the system for silence and this class plays BeeBEEP's
 * own `beep.wav`, as the 5.x generation did. NotificationController calls
 * play() right after a notification, and only when the notifier will not
 * sound by itself -- one sound per notification, never two.
 *
 * play() **decides**: it plays unless the person turned the beep off
 * (the published notificationSoundEnabled()), the system says quiet
 * (SystemQuietProbe: do-not-disturb, a focus mode), or the last beep is
 * less than the minimum interval old. **Coalesced**: a reconnect that
 * delivers fifty queued messages beeps once.
 *
 * **Never QApplication::beep()**: without an audio output the beep stays
 * silent, with one log line -- the system's bell would ignore both the
 * setting and the quiet. **The playing is behind playSound()**, so a test
 * counts the beeps of the decision without a sound card; a test never
 * calls load().
 */
class NotificationSound : public QObject
{
  Q_OBJECT

public:
  /** @brief How close two beeps may be; anything sooner joins the last one. */
  static constexpr qint64 c_minimumIntervalMsecs = 2000;

  /**
   * @brief Prepares the decision; load() prepares the sound itself.
   * @param core_client Whose published notificationSoundEnabled() is read at each play(); must outlive this object.
   * @param p_quiet_probe The system's quiet; null where nothing can be read (never quiet). Not owned, must outlive this object.
   * @param minimum_interval_msecs How close two beeps may be: c_minimumIntervalMsecs, shorter only in a test.
   * @param parent Optional QObject parent.
   */
  NotificationSound( CoreClient& core_client, SystemQuietProbe* p_quiet_probe, qint64 minimum_interval_msecs = c_minimumIntervalMsecs, QObject* parent = nullptr );

  /**
   * @brief Loads source once, at start, so the first beep is not late.
   * @param source The sound, e.g. "qrc:/sounds/beep.wav".
   */
  void load( const QUrl& source );

  /** @brief Beeps, unless the setting, the system's quiet or the last beep's interval say not to. */
  void play();

protected:
  /** @brief Plays the loaded sound; nothing before load(). A test overrides it to count the beeps. */
  virtual void playSound();

private:
  /** @brief Logs once that the beep cannot sound here. */
  void reportUnavailable( const char* reason );

  CoreClient& m_coreClient;
  SystemQuietProbe* mp_quietProbe;
  const qint64 m_minimumIntervalMsecs;
  QElapsedTimer m_sinceLastBeep;
  QSoundEffect* mp_effect{ nullptr }; // a child, made by load()
  bool m_unavailableReported{ false };
};

#endif // MM_NOTIFICATIONSOUND_H
