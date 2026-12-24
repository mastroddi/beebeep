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

#ifndef MM_CHATWINDOWSSETTING_H
#define MM_CHATWINDOWSSETTING_H

#include <QObject>

#include <optional>

class QSettings;

/**
 * @class ChatWindowsSetting
 * @brief Desktop-only. "Chats in their own window": whether a chat may leave the main window, and the two options under it.
 *
 * Persisted as `ChatWindows/Enabled`, `EveryChat` and `RestoreLayout`, each
 * written only when it changes. **Off by default, and to stay so**: the one
 * window is the interface people are to get used to, and who wants the
 * windows turns them on. With it off the other two count for nothing and
 * keep what the person chose.
 *
 * **The administrator's rc locks either switch** (`[ChatWindows] Enabled`,
 * `EveryChat`): its word wins over the person's, which stays saved for the
 * day the rc lets go. `EveryChat=true` locks Enabled on as well, or it
 * would count for nothing; `Enabled=false` locks EveryChat too, which then
 * counts for nothing. RestoreLayout stays the person's.
 */
class ChatWindowsSetting : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool enabled READ isEnabled WRITE setEnabled NOTIFY enabledChanged )
  /** A chat opens in a window of its own without being detached first: 5.x's way. Off by default. */
  Q_PROPERTY( bool everyChat READ isEveryChat WRITE setEveryChat NOTIFY everyChatChanged )
  /** A detached chat stays so after its window is closed or BeeBEEP restarted, and opens where it was (ChatWindowLayout). On by default. */
  Q_PROPERTY( bool restoresLayout READ restoresLayout WRITE setRestoresLayout NOTIFY restoresLayoutChanged )
  /** The administrator's rc sets whether chats may have their own window. */
  Q_PROPERTY( bool enabledLocked READ isEnabledLocked CONSTANT )
  /** The administrator's rc sets whether every chat opens in its own window. */
  Q_PROPERTY( bool everyChatLocked READ isEveryChatLocked CONSTANT )

public:
  /**
   * @param settings This installation's settings; must outlive this object.
   * @param rc_enabled The administrator's `[ChatWindows] Enabled` (RcPolicy::chatWindowsEnabled()), nullopt when it leaves the choice to the person.
   * @param rc_every_chat The administrator's `[ChatWindows] EveryChat` (RcPolicy::chatWindowsEveryChat()), nullopt likewise.
   * @param parent Optional QObject parent.
   */
  explicit ChatWindowsSetting( QSettings& settings, std::optional<bool> rc_enabled = std::nullopt, std::optional<bool> rc_every_chat = std::nullopt,
                               QObject* parent = nullptr );

  [[nodiscard]] inline bool isEnabledLocked() const noexcept;
  [[nodiscard]] inline bool isEveryChatLocked() const noexcept;
  [[nodiscard]] inline bool isEnabled() const noexcept;
  void setEnabled( bool enabled );
  [[nodiscard]] inline bool isEveryChat() const noexcept;
  void setEveryChat( bool every_chat );
  [[nodiscard]] inline bool restoresLayout() const noexcept;
  void setRestoresLayout( bool restores_layout );

signals:
  void enabledChanged();
  void everyChatChanged();
  void restoresLayoutChanged();

private:
  QSettings& m_settings;
  const std::optional<bool> m_rcEnabled;
  const std::optional<bool> m_rcEveryChat;
  bool m_enabled;
  bool m_everyChat;
  bool m_restoresLayout;
};

inline bool ChatWindowsSetting::isEnabledLocked() const noexcept { return m_rcEnabled.has_value() || m_rcEveryChat == true; }
inline bool ChatWindowsSetting::isEveryChatLocked() const noexcept { return m_rcEveryChat.has_value() || m_rcEnabled == false; }
inline bool ChatWindowsSetting::isEnabled() const noexcept { return m_rcEnabled.value_or( m_rcEveryChat == true || m_enabled ); }
inline bool ChatWindowsSetting::isEveryChat() const noexcept { return m_rcEveryChat.value_or( m_everyChat ); }
inline bool ChatWindowsSetting::restoresLayout() const noexcept { return m_restoresLayout; }

#endif // MM_CHATWINDOWSSETTING_H
