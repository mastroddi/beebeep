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
#ifndef MM_USERLISTLAYOUT_H
#define MM_USERLISTLAYOUT_H

#include <QObject>

#include <optional>

class QSettings;

/**
 * @class UserListLayout
 * @brief "Compact list" and "Show device names" in the Users list's menu: each person and group on one line, so that many more fit; the name of each one's device beside their state.
 *
 * Both off by default, on every device. Persisted as `Users/CompactList`
 * and `Users/ShowDeviceNames`, written only when the person changes them;
 * they travel in a backup with the rest of `[Users]`. **The administrator's
 * start** (`beebeep.rc`, the same keys) wins over them at each start and is
 * never a lock: the person may still change it, as the list's order and
 * pill.
 * **Deliberately not the theme's**: a theme is colours, and who wants this
 * wants it whatever the colours.
 */
class UserListLayout : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool compact READ isCompact WRITE setCompact NOTIFY compactChanged )
  Q_PROPERTY( bool deviceNames READ showsDeviceNames WRITE setDeviceNames NOTIFY deviceNamesChanged )

public:
  /**
   * @param settings Where the choice is kept; must outlive this object.
   * @param rc_start The administrator's `[Users] CompactList`, nullopt when the rc does not say.
   * @param rc_device_names The administrator's `[Users] ShowDeviceNames`, nullopt when the rc does not say.
   * @param parent Optional QObject parent.
   */
  explicit UserListLayout( QSettings& settings, const std::optional<bool>& rc_start = std::nullopt,
                           const std::optional<bool>& rc_device_names = std::nullopt, QObject* parent = nullptr );

  /** @brief True while the person asked for one line each. */
  [[nodiscard]] bool isCompact() const noexcept;

  /** @brief Sets the person's choice, persisted. */
  void setCompact( bool compact );

  /** @brief True while the person asked for the devices' names in the list. */
  [[nodiscard]] bool showsDeviceNames() const noexcept;

  /** @brief Sets the person's choice, persisted. */
  void setDeviceNames( bool shown );

signals:
  void compactChanged();
  void deviceNamesChanged();

private:
  QSettings& m_settings;
  bool m_compact;
  bool m_deviceNames;
};

#endif // MM_USERLISTLAYOUT_H
