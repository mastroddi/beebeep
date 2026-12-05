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


#ifndef MM_NOTIFICATIONPERMISSION_H
#define MM_NOTIFICATIONPERMISSION_H

#include <QObject>

#include <functional>

class QSettings;

/**
 * @class NotificationPermission
 * @brief Whether the system lets BeeBEEP show notifications: asked once, after the profile exists, and said in Settings when refused.
 *
 * Android 13 and later ask the person (POST_NOTIFICATIONS) before an app's
 * first notification; WhatsApp and Telegram ask at their first start. So
 * does BeeBEEP, once the profile exists -- askOnce() --, and **records
 * that it asked** (`Android/NotificationsPermissionAsked`): a refusal is
 * never asked again by BeeBEEP itself, only undone in Android's settings,
 * which openSettings() opens.
 *
 * refused is read from the system each time BeeBEEP is active again
 * (refresh()): it is "notifications off for BeeBEEP" whatever the cause --
 * the question refused, or the switch turned off later in Android's own
 * settings. **The answer is never awaited**: the system's question pauses
 * BeeBEEP and its answer is read on the return, as any change made in the
 * system's settings is.
 *
 * **macOS asks the same way** (UserNotifications: alerts, sounds and the
 * Dock's badge, which macOS hides until it is allowed), recorded as
 * `Apple/NotificationsPermissionAsked`. There the answer is read
 * asynchronously: Main.cpp gives the functions from MacUserNotifier and
 * asks only once the first answer has been read.
 *
 * **Asked only while the system has no answer** (Status::NotDetermined):
 * when it says Denied already -- refused before this profile, or turned
 * off in the system's settings --, askOnce() records the ask and puts no
 * question (macOS would show none, and the next question would wait for a
 * return that never comes); the refusal is said in Settings at once.
 * Android cannot tell "never asked" from "refused": there it is
 * NotDetermined until allowed, and Android decides whether its question
 * shows.
 *
 * **The test seam is three functions** -- the system's status, the
 * question, the settings page --, Android's own by default;
 * `available` is a constructor flag, so a test shows the Settings line on
 * a computer too.
 */
class NotificationPermission : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool available READ isAvailable CONSTANT )
  Q_PROPERTY( bool refused READ isRefused NOTIFY refusedChanged )

public:
  /** @brief Whether this platform asks at all: Android, and macOS (inside an app bundle: Main.cpp passes false outside one). */
  static constexpr bool c_availableHere =
#if defined( Q_OS_ANDROID ) || defined( Q_OS_MACOS )
    true;
#else
    false;
#endif

  /** @brief What the system says of BeeBEEP's notifications. */
  enum class Status
  {
    Allowed = 0,       /**< Allowed, or the answer not read yet: never said refused. */
    NotDetermined = 1, /**< No answer yet: the question can be put. */
    Denied = 2,        /**< Refused, or turned off in the system's settings: no question shows. */
    NumStatuses
  };

  using StatusFunction = std::function<Status()>;
  using RequestFunction = std::function<void()>;
  using OpenSettingsFunction = std::function<bool()>;

  /**
   * @param settings Where "asked" is recorded; must outlive this object.
   * @param available Whether this platform asks and Settings shows the line (c_availableHere, or true in a test).
   * @param parent Optional QObject parent.
   */
  NotificationPermission( QSettings& settings, bool available = c_availableHere, QObject* parent = nullptr );

  /** @brief Test seam: replaces the system's status, its question and its settings page. */
  void setSystem( StatusFunction status, RequestFunction request, OpenSettingsFunction open_settings );

  [[nodiscard]] bool isAvailable() const noexcept;
  /** @brief BeeBEEP asked once and notifications are off for it now. */
  [[nodiscard]] bool isRefused() const noexcept;

  /**
   * @brief The profile exists and BeeBEEP is in front: asks the system, unless it was asked before or the system has its answer already.
   * @return Whether the system's question is on screen now: another question waits for BeeBEEP's return.
   */
  bool askOnce();
  /** @brief Reads the system's answer again: BeeBEEP is active again, from the question or from the system's settings. */
  void refresh();
  /** @brief Opens Android's notification settings for BeeBEEP. */
  Q_INVOKABLE void openSettings();

signals:
  void refusedChanged();

private:
  QSettings& m_settings;
  const bool m_available;
  bool m_asked;
  bool m_refused = false;
  StatusFunction m_status;
  RequestFunction m_request;
  OpenSettingsFunction m_openSettings;
};

#endif // MM_NOTIFICATIONPERMISSION_H
