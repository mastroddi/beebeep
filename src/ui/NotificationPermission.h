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
 * @brief Whether a phone lets BeeBEEP show notifications: asked once, after the profile exists, and said in Settings when refused.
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
 * **The test seam is three functions** -- whether notifications are
 * allowed, the question, the settings page --, Android's own by default;
 * `available` is a constructor flag, so a test shows the Settings line on
 * a computer too.
 */
class NotificationPermission : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool available READ isAvailable CONSTANT )
  Q_PROPERTY( bool refused READ isRefused NOTIFY refusedChanged )

public:
  /** @brief Whether this platform asks at all: Android. */
  static constexpr bool c_availableHere =
#if defined( Q_OS_ANDROID )
    true;
#else
    false;
#endif

  using AllowedFunction = std::function<bool()>;
  using RequestFunction = std::function<void()>;
  using OpenSettingsFunction = std::function<bool()>;

  /**
   * @param settings Where "asked" is recorded; must outlive this object.
   * @param available Whether this platform asks and Settings shows the line (c_availableHere, or true in a test).
   * @param parent Optional QObject parent.
   */
  NotificationPermission( QSettings& settings, bool available = c_availableHere, QObject* parent = nullptr );

  /** @brief Test seam: replaces the system's answer, its question and its settings page. */
  void setSystem( AllowedFunction allowed, RequestFunction request, OpenSettingsFunction open_settings );

  [[nodiscard]] bool isAvailable() const noexcept;
  /** @brief BeeBEEP asked once and notifications are off for it now. */
  [[nodiscard]] bool isRefused() const noexcept;

  /**
   * @brief The profile exists and BeeBEEP is in front: asks the system, unless it was asked before or notifications are allowed already.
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
  AllowedFunction m_allowed;
  RequestFunction m_request;
  OpenSettingsFunction m_openSettings;
};

#endif // MM_NOTIFICATIONPERMISSION_H
