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
#ifndef MM_SIDEBAR_H
#define MM_SIDEBAR_H

#include <QObject>

#include <optional>

class QSettings;

/**
 * @class SideBar
 * @brief "Archive in the side bar" and "BEEP in the side bar": which of the two leaves the top of the Chats list for an icon under Users, on a computer.
 *
 * **Two pairs of properties**: what the person wants (archiveWanted,
 * beepWanted) and what the window shows now (archiveShown, beepShown),
 * which the Shell sets from the wish, the window's size and what there is
 * to show. Whoever draws one of the two, the bar or the list, reads the
 * second pair, so each is in exactly one place.
 *
 * The Archive starts in the bar, BEEP in the list. Persisted as
 * `Appearance/ArchiveInSideBar` and `Appearance/BeepInSideBar`, written
 * only when the person changes them. **The administrator's start**
 * (`beebeep.rc`, the same keys) wins over them at each start and is never a
 * lock, as UserListLayout's.
 */
class SideBar : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool archiveWanted READ isArchiveWanted WRITE setArchiveWanted NOTIFY archiveWantedChanged )
  Q_PROPERTY( bool beepWanted READ isBeepWanted WRITE setBeepWanted NOTIFY beepWantedChanged )
  Q_PROPERTY( bool archiveShown READ isArchiveShown WRITE setArchiveShown NOTIFY archiveShownChanged )
  Q_PROPERTY( bool beepShown READ isBeepShown WRITE setBeepShown NOTIFY beepShownChanged )

public:
  /**
   * @param settings Where the choices are kept; must outlive this object.
   * @param rc_archive The administrator's `[Appearance] ArchiveInSideBar`, nullopt when the rc does not say.
   * @param rc_beep The administrator's `[Appearance] BeepInSideBar`, nullopt when the rc does not say.
   * @param parent Optional QObject parent.
   */
  explicit SideBar( QSettings& settings, const std::optional<bool>& rc_archive = std::nullopt,
                    const std::optional<bool>& rc_beep = std::nullopt, QObject* parent = nullptr );

  /** @brief True while the person wants the Archive in the bar. */
  [[nodiscard]] bool isArchiveWanted() const noexcept;

  /** @brief Sets the person's choice, persisted. */
  void setArchiveWanted( bool wanted );

  /** @brief True while the person wants BEEP in the bar. */
  [[nodiscard]] bool isBeepWanted() const noexcept;

  /** @brief Sets the person's choice, persisted. */
  void setBeepWanted( bool wanted );

  /** @brief True while the bar shows the Archive's icon, and the Chats list no row for it. */
  [[nodiscard]] bool isArchiveShown() const noexcept;

  /** @brief The Shell's alone: never persisted. */
  void setArchiveShown( bool shown );

  /** @brief True while the bar shows BEEP's icon, and the Chats list no row for it. */
  [[nodiscard]] bool isBeepShown() const noexcept;

  /** @brief The Shell's alone: never persisted. */
  void setBeepShown( bool shown );

  /** @brief SideBarRoom::showsBee, for a bar of that height, tabs and wanted icons. */
  [[nodiscard]] Q_INVOKABLE static bool hasRoomForBee( int height, int tab_height, int tab_count, int icon_count ) noexcept;

  /** @brief SideBarRoom::showsIcons, for a bar of that height, tabs and wanted icons. */
  [[nodiscard]] Q_INVOKABLE static bool hasRoomForIcons( int height, int tab_height, int tab_count, int icon_count ) noexcept;

signals:
  void archiveWantedChanged();
  void beepWantedChanged();
  void archiveShownChanged();
  void beepShownChanged();

private:
  QSettings& m_settings;
  bool m_archiveWanted;
  bool m_beepWanted;
  bool m_archiveShown = false;
  bool m_beepShown = false;
};

#endif // MM_SIDEBAR_H
