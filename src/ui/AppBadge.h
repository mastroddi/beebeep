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

#ifndef MM_APPBADGE_H
#define MM_APPBADGE_H

#include <QObject>
#include <QString>

#include <functional>

/**
 * @class AppBadge
 * @brief The one place that says outside the window what waits: the unread count and BeeBEEP's own notice standing.
 *
 * **One number everywhere**: the Chats tab's badge (ChatListModel::totalUnreadCount(), an archived chat left
 * out, a muted one counted), so the tray, the taskbar, the Dock, the launcher and the tab never disagree. A
 * state, not an alert: notifications off or do-not-disturb change nothing (Telegram Desktop's way). **The
 * attention state** is a notice about BeeBEEP itself shown and not withdrawn
 * (NotificationController::hasAppAttention()); a chat needs none, its count is its trace.
 *
 * Its outputs are given, so it runs with no tray and no session bus: the system's badge
 * (QGuiApplication::setBadgeNumber(), the count alone), the tray icon (SystemTrayController::setBadge()), and
 * toolTipLine() for the tray's tooltip, which is also what a screen reader reads of a tray icon. Each goes out
 * only when what it shows changed.
 */
class AppBadge : public QObject
{
  Q_OBJECT
public:
  /** @brief Takes the count for the system's badge: 0 clears it. */
  using NumberSink = std::function<void( int count )>;
  /** @brief Takes what the tray icon shows. */
  using TraySink = std::function<void( int count, bool attention )>;

  /**
   * @param number_sink Where the count goes (Main.cpp: QGuiApplication::setBadgeNumber()); empty, nowhere.
   * @param tray_sink Where the count and the attention go (Main.cpp: the tray icon); empty, nowhere.
   * @param parent Optional QObject parent.
   */
  AppBadge( NumberSink number_sink, TraySink tray_sink, QObject* parent = nullptr );

  /** @brief The unread count changed; below 0 is taken as 0. */
  void setUnreadCount( int count );

  /** @brief BeeBEEP's own notice began or ended standing. */
  void setAttention( bool attention );

  [[nodiscard]] int unreadCount() const noexcept { return m_count; }
  [[nodiscard]] bool hasAttention() const noexcept { return m_attention; }

  /** @brief The tooltip's lines for what waits, in words: "%n unread message(s)", then the notice's line; empty when nothing waits. */
  [[nodiscard]] QString toolTipLine() const;

signals:
  void toolTipLineChanged();

private:
  NumberSink m_numberSink;
  TraySink m_traySink;
  int m_count{ 0 };
  bool m_attention{ false };
};

#endif // MM_APPBADGE_H
