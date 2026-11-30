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


#ifndef MM_WINDOWSMICROPHONECONSENT_H
#define MM_WINDOWSMICROPHONECONSENT_H

#include <QString>

/**
 * @class WindowsMicrophoneConsent
 * @brief Whether Windows lets a desktop program use the microphone, judged from its privacy settings.
 *
 * Windows gives a desktop program no permission to ask: with the
 * microphone turned off in Settings, Privacy & security, Microphone, the
 * capture still opens and hears silence, and nobody is told. Three
 * switches of that page close it to a desktop program, each a "Deny" in
 * the registry, read as Windows' Settings writes them (measured on
 * Windows 11): "Microphone access", the computer's own
 * (HKLM `...\ConsentStore\microphone`), "Let apps access your microphone"
 * (HKCU `...\ConsentStore\microphone`, which turns the desktop programs'
 * switch off with it) and "Let desktop apps access your microphone"
 * (HKCU `...\ConsentStore\microphone\NonPackaged`). An administrator's
 * policy (`LetAppsAccessMicrophone`, 2 to deny, 1 to allow) decides over
 * them all.
 *
 * **Deliberately two refusals, not four**: whichever switch of the page is
 * off, the person's way back is the same page, so it is OffInSettings;
 * only a policy is out of the person's reach (OffByPolicy), and saying so
 * keeps them from looking for a switch that is not theirs. A value that
 * is absent or not "Deny" allows: an unknown answer never blocks a
 * microphone that may well work.
 *
 * Plain Qt, compiled on every platform, so its tests run anywhere; the
 * registry is read by WindowsMicrophoneConsentReader, on Windows.
 */
class WindowsMicrophoneConsent
{
public:
  /** @brief The verdict. */
  enum class Verdict
  {
    Allowed,
    OffInSettings, /**< One of the privacy page's switches is off: the person can turn it on there. */
    OffByPolicy    /**< An administrator's policy refuses it: not the person's to change. */
  };

  /** @brief The policy's value that refuses the microphone to programs. */
  static constexpr int c_policyForceDeny = 2;
  /** @brief The policy's value that allows it whatever the switches say. */
  static constexpr int c_policyForceAllow = 1;

  WindowsMicrophoneConsent() = delete;

  /**
   * @brief Judges the settings' values as read.
   * @param device The computer's "Microphone access" (HKLM), empty when absent.
   * @param apps "Let apps access your microphone" (HKCU), empty when absent.
   * @param desktop_apps "Let desktop apps access your microphone" (HKCU, NonPackaged), empty when absent.
   * @param policy LetAppsAccessMicrophone, 0 when absent.
   */
  [[nodiscard]] static Verdict judge( const QString& device, const QString& apps, const QString& desktop_apps, int policy );
};

#endif // MM_WINDOWSMICROPHONECONSENT_H
