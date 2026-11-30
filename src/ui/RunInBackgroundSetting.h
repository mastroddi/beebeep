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

#ifndef MM_RUNINBACKGROUNDSETTING_H
#define MM_RUNINBACKGROUNDSETTING_H

#include <QObject>

class QSettings;

/**
 * @class RunInBackgroundSetting
 * @brief "Run in the background", a phone's preference: whether BeeBEEP keeps running, and reachable, while it is not in front.
 *
 * On by default: off, a phone is a client that works only while looked
 * at. Persisted as `Android/RunInBackground`, written only when it
 * changes. SmartForegroundService acts on it; the Settings page shows its
 * switch where `available` (Android) -- a constructor flag, so a test
 * shows the page on a computer too.
 */
class RunInBackgroundSetting : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool available READ isAvailable CONSTANT )
  Q_PROPERTY( bool enabled READ isEnabled WRITE setEnabled NOTIFY enabledChanged )

public:
  /** @brief Whether this platform has the preference at all: Android. */
  static constexpr bool c_availableHere =
#if defined( Q_OS_ANDROID )
    true;
#else
    false;
#endif

  /**
   * @param settings Where the preference is kept; must outlive this object.
   * @param available Whether the Settings page shows it (c_availableHere, or true in a test).
   * @param parent Optional QObject parent.
   */
  RunInBackgroundSetting( QSettings& settings, bool available = c_availableHere, QObject* parent = nullptr );

  [[nodiscard]] bool isAvailable() const noexcept;
  [[nodiscard]] bool isEnabled() const noexcept;
  void setEnabled( bool enabled );

signals:
  void enabledChanged();

private:
  QSettings& m_settings;
  const bool m_available;
  bool m_enabled;
};

#endif // MM_RUNINBACKGROUNDSETTING_H
