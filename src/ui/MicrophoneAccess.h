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


#ifndef MM_MICROPHONEACCESS_H
#define MM_MICROPHONEACCESS_H

#include "PermissionGate.h"
#include "WindowsMicrophoneConsent.h"

#include <QObject>

#include <functional>

/**
 * @class MicrophoneAccess
 * @brief Whether BeeBEEP may use the microphone now, and what to say and offer when it may not.
 *
 * The system's permission (QMicrophonePermission) where it has one -- a
 * phone, a Mac -- and on Windows, where a desktop program is asked
 * nothing, the privacy settings as well (WindowsMicrophoneConsent): there
 * a microphone turned off in Settings still opens and hears silence, so
 * **a call, an answer and a voice note are stopped before** they start,
 * with a line that says why. The ring's PermissionGate takes status() and
 * request() (RingController::setMicrophoneAccess()), the voice notes'
 * recorder consent() (VoiceRecorder::setMicrophoneAccess()); the Shell
 * says deniedText() in its snackbar, with canOpenSettings()'s button.
 *
 * **Read at each question, never kept**: the person turns the switch on
 * in Settings and comes back to try again at once.
 *
 * **Deliberately no button for an administrator's refusal**: the page's
 * switches are greyed there, and a button leading to them would only
 * send the person looking for a switch that is not theirs.
 *
 * **The test seam is two functions** -- the consent and the opening of
 * the settings page --, Windows' own by default (the consent allowed and
 * no page elsewhere); Qt's permission stays the gate's own seam.
 */
class MicrophoneAccess : public QObject
{
  Q_OBJECT
public:
  using ConsentFunction = std::function<WindowsMicrophoneConsent::Verdict()>;
  using OpenSettingsFunction = std::function<bool()>;

  explicit MicrophoneAccess( QObject* parent = nullptr );

  /** @brief Test seam: replaces the privacy settings' reading and the settings page's opening (a null open: no page). */
  void setSystem( ConsentFunction consent, OpenSettingsFunction open_settings );

  /** @brief What the operating system's privacy settings say now: Allowed where it has none (anywhere but Windows). */
  [[nodiscard]] WindowsMicrophoneConsent::Verdict consent() const;
  /** @brief The permission for a PermissionGate: refused by the settings, else the system's own. */
  [[nodiscard]] PermissionGate::Status status() const;
  /** @brief The system's question, for a PermissionGate: answered at once with a refusal when the settings refuse. */
  void request( QObject* context, std::function<void( bool granted )> answered ) const;

  /** @brief The line said when the microphone is refused: what is wrong and where to change it. */
  [[nodiscard]] Q_INVOKABLE QString deniedText() const;
  /** @brief Whether a button may open the page where the person allows it: Windows' privacy page, unless an administrator refused. */
  [[nodiscard]] Q_INVOKABLE bool canOpenSettings() const;
  /** @brief The button's word. */
  [[nodiscard]] Q_INVOKABLE QString settingsActionText() const;
  /** @brief Opens the page where the person allows the microphone. */
  Q_INVOKABLE void openSettings();

  /** @brief The line for verdict on this platform (the system's own refusal is Allowed's line: the settings did not refuse). */
  [[nodiscard]] static QString deniedLine( WindowsMicrophoneConsent::Verdict verdict );

private:
  ConsentFunction m_consent;
  OpenSettingsFunction m_openSettings;
};

#endif // MM_MICROPHONEACCESS_H
