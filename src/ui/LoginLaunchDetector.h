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

#ifndef MM_LOGINLAUNCHDETECTOR_H
#define MM_LOGINLAUNCHDETECTOR_H

#include <QObject>

/**
 * @class LoginLaunchDetector
 * @brief macOS: whether the session's login item started this run, from the open Apple Event the launch brings.
 *
 * LaunchServices opens a login item with the open-application event
 * carrying `keyAEPropData` `keyAELaunchedAsLogInItem` ('lgit'); a click, the
 * Dock or a terminal bring none. AppKit announces the end of the launch
 * while it still handles that event, so the observer of
 * `NSApplicationDidFinishLaunchingNotification` reads it as the current
 * Apple Event; known() is emitted then, once.
 *
 * **Deliberately no handler of ours**: replacing AppKit's own handling of
 * the open event would drop what it does at the launch; reading the event
 * it is handling changes nothing.
 *
 * **Deliberately after the first queued call**: the end of the launch comes
 * about 35 ms after the event loop has run the calls queued before it
 * (measured with a QML window's Qt.callLater), so whoever decides by it
 * waits for known().
 *
 * With no AppKit application, or one already launched, it is known at
 * once: not started at login.
 */
class LoginLaunchDetector : public QObject
{
  Q_OBJECT
public:
  /** @brief Whose launch is read. */
  enum class Launch
  {
    AppKit, /**< This application's, through AppKit's notification. */
    Driven  /**< One its caller drives through finishLaunching(): a test's. */
  };

  explicit LoginLaunchDetector( Launch launch = Launch::AppKit, QObject* parent = nullptr );
  ~LoginLaunchDetector() override;
  LoginLaunchDetector( const LoginLaunchDetector& ) = delete;
  LoginLaunchDetector& operator=( const LoginLaunchDetector& ) = delete;

  /**
   * @brief What an open-application event says of its launch.
   * @param apple_event An `AppleEvent`, or null.
   * @return Its `keyAEPropData` four-character code; 0 when it carries none or is no open-application event.
   */
  [[nodiscard]] static quint32 launchKind( const void* apple_event );

  /** @brief Whether the answer is in: launching has finished. */
  [[nodiscard]] bool isKnown() const noexcept { return m_known; }

  /** @brief Whether the login item started this run; false until isKnown(). */
  [[nodiscard]] bool isStartedAtLogin() const noexcept { return m_startedAtLogin; }

  /**
   * @brief Launching has finished; a second call does nothing.
   * @param launch_kind What the open event said (launchKind()).
   */
  void finishLaunching( quint32 launch_kind );

signals:
  /** @brief Once, when launching has finished. */
  void known( bool started_at_login );

private:
  bool m_known = false;
  bool m_startedAtLogin = false;
  void* mp_didFinishObserver = nullptr; /**< The NSApplicationDidFinishLaunchingNotification observer, retained. */
};

#endif // MM_LOGINLAUNCHDETECTOR_H
