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
#ifndef MM_USERLISTFILTER_H
#define MM_USERLISTFILTER_H

#include <QObject>
#include <QString>

#include <optional>

class PrefixFilterProxyModel;
class QSettings;

/**
 * @class UserListFilter
 * @brief The Users list's pill -- All, Contacts, Online, Favorites, Groups, Blocked -- applied to its proxy; the last of the first five kept in `[Users] Filter`.
 *
 * A blocked person is listed only under Blocked: every other pill excludes
 * the `isBlocked` rows (the proxy's excludedRoleName).
 *
 * The list starts on the pill last chosen, as WhatsApp's and Telegram's
 * folders do. **Blocked is never kept**: a start on the people one blocked
 * would read as an empty or wrong list; the pill before it stays.
 * **The administrator's start** (`beebeep.rc` `[Users] Filter`) wins over
 * the kept pill at each start, never a lock: a filter, not a ban -- the
 * person may change pill, and the change is kept for a start without the
 * rc's key.
 */
class UserListFilter : public QObject
{
  Q_OBJECT
  Q_PROPERTY( int pill READ pill WRITE setPill NOTIFY pillChanged )

public:
  /** @brief The pills in their order on screen. */
  enum Pill
  {
    All = 0,
    Contacts,
    Online,
    Favorites,
    Groups,
    Blocked,
    NumPills
  };
  Q_ENUM( Pill )

  /**
   * @brief Reads the pill to start on and applies it to proxy.
   * @param settings The process's settings file; must outlive this object.
   * @param proxy The Users list's proxy (Main.cpp's user_list_filter_model); must outlive this object.
   * @param rc_start The administrator's `all`, `contacts`, `online`, `favorites` or `groups` (RcPolicy::usersFilterStart()), over the kept pill; nullopt for none.
   * @param parent Optional QObject parent.
   */
  UserListFilter( QSettings& settings, PrefixFilterProxyModel& proxy, const std::optional<QString>& rc_start = std::nullopt, QObject* parent = nullptr );

  /** @brief The pill shown, a Pill. */
  [[nodiscard]] int pill() const noexcept;

  /**
   * @brief Shows pill's people only; kept for the next start unless it is Blocked. Out of range, nothing.
   * @param pill A Pill.
   */
  void setPill( int pill );

  /** @brief The word of a pill kept in the file and written in the rc: "all", "contacts", "online", "favorites", "groups"; empty for Blocked or out of range. */
  [[nodiscard]] static QString wordOf( int pill );

  /** @brief The pill of word, as wordOf() writes it; All for any other. */
  [[nodiscard]] static int pillOf( const QString& word );

signals:
  void pillChanged();

private:
  void apply();

  QSettings& m_settings;
  PrefixFilterProxyModel& m_proxy;
  int m_pill = All;
};

#endif // MM_USERLISTFILTER_H
