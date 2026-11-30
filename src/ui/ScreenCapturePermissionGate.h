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

#ifndef MM_SCREENCAPTUREPERMISSIONGATE_H
#define MM_SCREENCAPTUREPERMISSIONGATE_H

#include <QObject>

#include <functional>

/**
 * @class ScreenCapturePermissionGate
 * @brief Asks the system whether BeeBEEP may capture the screen before something that needs it starts: a screen share's invitation, the composer's Screenshot.
 *
 * Allowed: the action goes ahead. Not allowed: the system's own question
 * (only the first time: the system never asks twice) and denied(), one line
 * saying where the system allows it -- and nothing goes out, so a viewer
 * never accepts a share that cannot start. **Only macOS asks** (its Screen
 * Recording permission); everywhere else the answer is yes, and Wayland's
 * portal asks the user at the capture itself.
 *
 * **Synchronous, unlike the microphone's gate**: macOS answers the check at
 * once, and its request shows the question without waiting for the answer
 * -- a permission granted then takes effect once BeeBEEP is opened again,
 * which the system itself offers ("Quit & Reopen"). **Not Qt's
 * QPermission**: Qt has no permission for the screen.
 *
 * **Deliberately before, not at the capture**: refused at the capture,
 * macOS fails it at once with Qt's generic "unable to find selected
 * QScreen", after the invitation was sent and accepted.
 *
 * **The test seam is two functions** -- the check and the request --, the
 * system's by default; a test sets them and never touches the system's
 * permissions.
 */
class ScreenCapturePermissionGate : public QObject
{
  Q_OBJECT
public:
  /** @brief Whether the screen may be captured now. */
  using GrantedFunction = std::function<bool()>;
  /** @brief Asks the system (its question the first time only); whether it is granted now. */
  using RequestFunction = std::function<bool()>;

  explicit ScreenCapturePermissionGate( QObject* parent = nullptr );

  /** @brief Test seam: replaces the system's check and request. */
  void setSystem( GrantedFunction granted, RequestFunction request );

  /** @brief True when the screen may be captured; false after the system's question, when there is one, and denied(). */
  Q_INVOKABLE bool allowed();

  /** @brief The line denied() carries: where the system allows it. */
  [[nodiscard]] static QString deniedText();

signals:
  /** @brief The screen may not be captured: what needed it did not happen. */
  void denied( const QString& text );

private:
  GrantedFunction m_granted;
  RequestFunction m_request;
};

#endif // MM_SCREENCAPTUREPERMISSIONGATE_H
