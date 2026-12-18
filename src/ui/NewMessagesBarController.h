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

#ifndef MM_NEWMESSAGESBARCONTROLLER_H
#define MM_NEWMESSAGESBARCONTROLLER_H

#include <QObject>
#include <QRect>
#include <QTimer>

#include <functional>

class CoreClient;
class NotificationController;
class QWindow;
class SystemQuietProbe;

/**
 * @class NewMessagesBarController
 * @brief The small bar by the taskbar's clock that says how many new messages wait (NewMessagesBar.qml): when it shows, where, and what a click does.
 *
 * For who works in other programs all day and misses a notification that
 * went by: it stays until the messages are read. Off until chosen.
 *
 * **It counts the messages a notice was given for** (NotificationController's
 * noticedCount()), so a muted chat never raises it, and **says nothing of
 * them but their number**: it stands in sight of whoever passes by.
 *
 * Shown while such messages wait and BeeBEEP's window is not in front. Not:
 * - **with "Bring BeeBEEP to the front" on**: the window itself is brought in sight,
 *   and one thing on top of the others is enough;
 * - while the system asks for quiet -- on Windows a full-screen program, a
 *   game or a presentation, is that too -- or, where it is asked apart,
 *   while the window in use is full screen;
 * - while a ring has its own window in the same corner;
 * - once closed with its cross, until the next message;
 * - once clicked: it leads to one chat, and what waits in the others brings
 *   it back when BeeBEEP is left again.
 *
 * **Both are asked again every few seconds while messages wait**: the
 * system gives no signal of their change. No bar chosen, nothing waiting or
 * the session locked, no timer.
 */
class NewMessagesBarController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool supported READ isSupported CONSTANT )
  Q_PROPERTY( bool enabled READ isEnabled WRITE setEnabled NOTIFY enabledChanged )
  Q_PROPERTY( bool shown READ isShown NOTIFY shownChanged )
  Q_PROPERTY( int count READ count NOTIFY countChanged )

public:
  /**
   * @brief Follows notifications from now on; both must outlive this.
   * @param client Core's state, for the chats' names and counts.
   * @param notifications What it follows.
   * @param supported A computer whose desktop lets a program place its window: not a phone, nor Wayland.
   * @param parent The QObject parent.
   */
  NewMessagesBarController( CoreClient& client, NotificationController& notifications, bool supported, QObject* parent = nullptr );

  [[nodiscard]] bool isSupported() const noexcept { return m_supported; }
  /** @brief The person's choice, kept by Core ([Notifications] NewMessagesBar). */
  [[nodiscard]] bool isEnabled() const noexcept;
  void setEnabled( bool enabled );
  [[nodiscard]] bool isShown() const noexcept { return m_shown; }
  [[nodiscard]] int count() const noexcept;

  /** @brief Where the tray's icon is, asked at each placing; may answer an empty rectangle. None set: never known. */
  void setTrayGeometry( std::function<QRect()> tray_geometry );
  /** @brief The system's do-not-disturb; nullptr where nothing can be read. Not owned, must outlive this. */
  void setQuietProbe( SystemQuietProbe* p_quiet_probe );
  /** @brief Whether the window in use is full screen, where SystemQuietProbe does not say so (X11FullScreenProbe). None set: never known. */
  void setFullScreenProbe( std::function<bool()> is_full_screen_in_front );
  /** @brief The session locked, or back: nothing is asked of the system meanwhile. */
  void setSessionActive( bool active );
  /** @brief A ring has its own window now, in the same corner. */
  void setRingWindowShown( bool shown );
  /** @brief How often the quiet is asked again; the tests' own. */
  void setQuietRecheckMsecs( int msecs );

  /** @brief The bar clicked: the chat of the newest message opens, in BeeBEEP's window brought forward; the bar goes. */
  Q_INVOKABLE void open();
  /** @brief Its cross: gone until the next message. Nothing is read. */
  Q_INVOKABLE void dismiss();
  /** @brief Puts the bar's window by the clock (TrayCornerPlace), on the tray's screen or else the first one. */
  Q_INVOKABLE void place( QWindow* p_bar );

signals:
  void enabledChanged();
  void shownChanged();
  void countChanged();
  /** @brief A screen came, went or lost a strip to a taskbar: the bar's window is placed again. */
  void placeOutdated();

private:
  void update();
  [[nodiscard]] bool isDue();

  CoreClient& m_client;
  NotificationController& m_notifications;
  SystemQuietProbe* mp_quietProbe{ nullptr };
  std::function<QRect()> m_trayGeometry;
  std::function<bool()> m_isFullScreenInFront;
  QTimer m_quietTimer;
  const bool m_supported;
  bool m_shown{ false };
  bool m_dismissed{ false };
  bool m_opened{ false }; // dismissed by a click, until BeeBEEP is in front
  bool m_ringWindowShown{ false };
  bool m_sessionActive{ true };
};

#endif // MM_NEWMESSAGESBARCONTROLLER_H
