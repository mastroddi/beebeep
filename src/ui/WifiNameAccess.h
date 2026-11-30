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

#ifndef MM_WIFINAMEACCESS_H
#define MM_WIFINAMEACCESS_H

#include "PermissionGate.h"
#include "SystemSettingsOpener.h"

#include <QObject>
#include <QString>

#include <functional>

/**
 * @class WifiNameAccess
 * @brief Whether BeeBEEP can read the Wi-Fi's name on a phone, the one way it recognises a network there, and the question that allows it.
 *
 * Android gives the name only with the **precise** location permission
 * granted **and** the location setting on: approximate location, or the
 * setting off, reads "<unknown ssid>" (the A56, Android 16). Without the
 * name the Wi-Fi stays unidentified, so public, and is never asked about.
 * The permission is asked only after the person called a network private
 * -- public is what an unrecognised one already is --, after BeeBEEP's own
 * sentence (askText()).
 *
 * `state` is one word: `readable` (granted, the setting on), `notAsked`,
 * `refused`, `approximate` (approximate location only), `locationOff`
 * (granted, the setting off). notReadText() says each but `readable` in one
 * line, the network staying public.
 *
 * **The test seam is setSystem()**: the precise permission's status and
 * request, whether approximate location is granted, whether the location
 * setting is on, the settings pages, and what a grant restarts (the Wi-Fi
 * reader, which keeps what it was registered with); Android's own by
 * default. `available` is a constructor flag, so a test shows the welcome's
 * dialog and Settings' row on a computer.
 */
class WifiNameAccess : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool available READ isAvailable CONSTANT )
  Q_PROPERTY( QString state READ state NOTIFY stateChanged )
  /** @brief The line to say once the Shell is there (a snackbar): the welcome's Wi-Fi stays public, and why; empty when none. */
  Q_PROPERTY( QString pendingNotice READ pendingNotice NOTIFY pendingNoticeChanged )

public:
  /** @brief Whether this platform recognises its Wi-Fi by its name: Android. */
  static constexpr bool c_availableHere =
#if defined( Q_OS_ANDROID )
    true;
#else
    false;
#endif

  using FactFunction = std::function<bool()>;
  using OpenSettingsFunction = std::function<bool( SystemSettingsOpener::Page )>;
  using RestartFunction = std::function<void()>;

  /**
   * @param available Whether this platform reads the name (c_availableHere, or true in a test).
   * @param parent Optional QObject parent.
   */
  explicit WifiNameAccess( bool available = c_availableHere, QObject* parent = nullptr );

  /** @brief Test seam: the precise permission's status and request, approximate granted, the location setting on, the settings pages, the reader's restart. */
  void setSystem( PermissionGate::StatusFunction status, PermissionGate::RequestFunction request, FactFunction approximate_granted,
                  FactFunction location_on, OpenSettingsFunction open_settings, RestartFunction restart_reader );

  [[nodiscard]] bool isAvailable() const noexcept { return m_available; }
  /** @brief "readable", "notAsked", "refused", "approximate" or "locationOff"; "readable" where the name is not this platform's way. */
  [[nodiscard]] QString state() const;

  /** @brief BeeBEEP's sentence before the system's question: why the location permission. */
  [[nodiscard]] Q_INVOKABLE QString askText() const;
  /** @brief The line for a state but "readable": the Wi-Fi stays public, and why; empty for "readable". */
  [[nodiscard]] Q_INVOKABLE QString notReadText( const QString& state ) const;
  [[nodiscard]] const QString& pendingNotice() const noexcept { return m_pendingNotice; }
  /** @brief The welcome went on without the name: notReadText( state ) becomes the pending notice. */
  Q_INVOKABLE void noteNotRead( const QString& state );
  /** @brief The Shell said the pending notice. */
  Q_INVOKABLE void clearPendingNotice();
  /** @brief Asks the system for the precise location permission; answered() with the state after. Denied before: answered() at once. */
  Q_INVOKABLE void request();
  /** @brief Opens the system's page for the state: the location setting when it is off, BeeBEEP's permissions otherwise. */
  Q_INVOKABLE bool openSettings();
  /** @brief Reads the state again: BeeBEEP is in front again, maybe from the system's settings. */
  Q_INVOKABLE void refresh();

signals:
  void stateChanged();
  void pendingNoticeChanged();
  /** @brief request() is answered: the state now. */
  void answered( const QString& state );

private:
  void onAnswered();

  const bool m_available;
  PermissionGate m_gate;
  FactFunction m_approximateGranted;
  FactFunction m_locationOn;
  OpenSettingsFunction m_openSettings;
  RestartFunction m_restartReader;
  QString m_state;
  QString m_pendingNotice;
};

#endif // MM_WIFINAMEACCESS_H
