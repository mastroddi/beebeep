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

#ifndef MM_SYSTEMSETTINGSOPENER_H
#define MM_SYSTEMSETTINGSOPENER_H

/**
 * @class SystemSettingsOpener
 * @brief Opens the system's own settings page where a person allows what BeeBEEP may not do yet.
 *
 * iOS: Settings -> BeeBEEP (`app-settings:`), where the Bluetooth row is.
 * Android: the app's details (its permissions and its battery use), its
 * notification settings, the location settings, the system's question
 * to leave BeeBEEP out of the battery optimization, or its question to
 * switch Bluetooth on.
 * macOS: Privacy & Security -> Bluetooth, or -> Local Network. **Deliberately nothing on Linux
 * and Windows**: there Bluetooth needs no permission and no URL leads to
 * one, so canOpen() is false and no button offers it.
 */
class SystemSettingsOpener
{
public:
  /** @brief The page: explicit values, append-only. */
  enum class Page
  {
    AppPermissions = 0, /**< What BeeBEEP may use: Bluetooth among them. */
    Location = 1,       /**< The location service, which an older Android needs for a Bluetooth scan. */
    Notifications = 2,  /**< BeeBEEP's notifications: allowed or not, and their channels. */
    BatteryExemption = 3, /**< The system's question: let BeeBEEP run in the background, out of the battery optimization. */
    BluetoothEnable = 4,  /**< The system's question: switch Bluetooth on (Android's ACTION_REQUEST_ENABLE). */
    LocalNetwork = 5,     /**< Privacy & Security > Local Network (macOS): where an app refused the local network is allowed again. */
    NumPages
  };

  /** @brief Whether this platform can open page. */
  [[nodiscard]] static bool canOpen( Page page ) noexcept;

  /** @brief Opens page; false where it cannot (canOpen()) or the system refused. */
  static bool open( Page page );
};

#endif // MM_SYSTEMSETTINGSOPENER_H
