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

#ifndef MM_SESSIONACTIVITYWATCHER_H
#define MM_SESSIONACTIVITYWATCHER_H

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

#include <functional>
#include <utility>

class QEvent;
class QQuickWindow;
class SessionActivityProbe;

/**
 * @class SessionActivityWatcher
 * @brief Draws nothing while the desktop session is inactive: every window is put away at the lock and given back at the return
 * (**on Wayland they stay where they are**, windowsOn() says why).
 *
 * Only the drawing stops: the network, the deliveries, the relaying for
 * others, a ring's sound and timers go on as before -- a locked screen is
 * a short absence, not a suspend. **The one place** that keeps the
 * windows away: at the probe's first word every visible QQuickWindow is
 * hidden, and while the session stays inactive an application event
 * filter swallows the expose of any window shown meanwhile (a ring, a
 * session's window) and hides it a turn later; each one is given back at
 * the return, in the state it had.
 *
 * **Deliberately hide(), not a minimise nor a stopped animation**: a
 * hidden window is the one state in which Qt Quick's render loop is sure
 * to stop asking for frames, so no GL call reaches a display that has
 * stopped answering -- which would block this thread inside the swap. A
 * frame already on its way when the word arrives is the residual risk.
 * **The expose swallowed, not the show**: a window hidden from its own
 * show event is exposed all the same and draws its first frames, while a
 * window whose expose never arrives draws none. **Nor its update
 * requests**: Qt already counts such a window exposed, so an update its
 * show asked for drew one frame before the hide (1 in about 400 shows on
 * Windows under load); a window being put away gets none of them, and
 * the expose of its return asks for the next frame.
 * **Only QQuickWindows**: a widget's window -- the tray's menu, a file
 * dialog -- paints on the CPU and never waits on the GPU, and one given
 * back through its QWindow would bypass its widget.
 * **Never the focus**: the return shows each window and neither raises
 * nor activates it, so nothing counts as seen (a chat's messages Read)
 * until the window manager or the person makes it active, as a return
 * to the desk always did. A window that was already hidden (in the tray)
 * is not touched, and stays hidden.
 *
 * **No new window while inactive** (the gate before creation): the X
 * server of a locked session leaves some requests unanswered until the
 * return, and a new window makes them before any event a filter could
 * catch -- the GLX probe of the render loop at a process's first
 * QQuickWindow, and the XInput2 event selection of every new platform
 * window (QWindow::create(), which setVisible( true ) and winId() call
 * ahead of the Show). A window object made hidden costs nothing; so
 * whatever opens a top-level window asks first: QML binds to `sessionActive` (context property
 * `sessionActivity`), C++ goes through whenActive(); what follows state
 * (a ring) waits by its binding, and at the return opens only what is
 * still live.
 */
class SessionActivityWatcher : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool sessionActive READ isSessionActive NOTIFY sessionActiveChanged )

public:
  /** @brief What becomes of the windows while the session is inactive. */
  enum class Windows
  {
    PutAway, ///< hidden, and shown again at the return
    LeftInPlace, ///< not touched: the platform itself asks them for no frame
  };

  /**
   * @brief What platform_name (QGuiApplication::platformName()) needs: LeftInPlace on Wayland, PutAway elsewhere.
   *
   * **Wayland**: there a hidden window is gone for the compositor, and the
   * one shown at the return is new to it: it goes where the compositor
   * likes, on another screen too, and a program cannot ask for its old
   * place. Nor is hiding needed: Qt draws the next frame only once the
   * compositor has asked for it, and a compositor whose screen is locked
   * or switched away asks for none, so nothing waits on the display.
   */
  [[nodiscard]] static Windows windowsOn( const QString& platform_name );

  /**
   * @brief Follows probe from now on: a session already inactive puts the windows away at once.
   * @param probe The session's state; not owned, must outlive this.
   * @param windows What becomes of the windows meanwhile; everything else (isSessionActive(), whenActive()) is the same for both.
   * @param parent Optional QObject parent.
   */
  explicit SessionActivityWatcher( SessionActivityProbe& probe, Windows windows = Windows::PutAway, QObject* parent = nullptr );
  ~SessionActivityWatcher() override;

  /** @brief False from the probe's first word of inactivity to its return. */
  [[nodiscard]] bool isSessionActive() const noexcept;

  /** @brief How many windows are put away now, waiting for the return. */
  [[nodiscard]] int putAwayCount() const noexcept;

  /**
   * @brief Runs act at once while the session is active and the probe settled; otherwise at the return (or the probe's first answer),
   * after the windows are given back, in the order asked.
   *
   * **Deliberately settled too** (the probe's isSettled()): a start on a
   * session already away must not make its first window on the probe's
   * default of "active" before the system has answered -- the window's
   * first GL request would wait for good.
   *
   * For what opens or raises a top-level window from C++ (the main
   * window's load, a later launch's raise). act captures nothing that may
   * be gone by the return: the context's end drops it.
   * @param context Whose end drops act; must not be null.
   * @param act Run on the thread that called whenActive().
   */
  void whenActive( QObject* context, std::function<void()> act );

signals:
  /** @brief The session became inactive (windows put away) or active again (given back); reason is the probe's word. */
  void sessionActivityChanged( bool active, const QString& reason );
  /** @brief isSessionActive() changed: emitted after the windows are given back and whenActive()'s acts have run. */
  void sessionActiveChanged();

protected:
  /** @brief While inactive: swallows the expose of a QQuickWindow being shown, and puts it away; and the update requests of a window put away. */
  bool eventFilter( QObject* watched, QEvent* event ) override;

private:
  /** @brief The probe changed: puts the windows away or gives them back, then tells. */
  void onProbeActiveChanged();

  /** @brief The probe's first answer is known: the acts waiting for it run if the session is active. */
  void onProbeSettled();

  /** @brief Runs whenActive()'s waiting acts, in the order asked, those whose context still exists. */
  void runWaitingActs();

  /** @brief Hides every visible QQuickWindow and starts swallowing new exposes. */
  void putAwayWindows();

  /**
   * @brief Remembers window and hides it a turn later.
   *
   * **Queued, not at once**: the window is still inside its own show and
   * expose; the hide runs once the platform's code delivering them has
   * returned.
   */
  void putAwayLater( QQuickWindow* window );

  /** @brief Stops swallowing exposes and shows again each window put away that still exists. */
  void giveBackWindows();

  SessionActivityProbe& m_probe;
  const Windows m_windows;
  bool m_sessionActive{ true };
  bool m_probeSettled{ true };
  QList<QPointer<QQuickWindow>> m_putAway; ///< in the order they went; a destroyed one turns null
  /** whenActive()'s acts waiting for the return, in the order asked, each with the context whose end drops it. */
  QList<std::pair<QPointer<QObject>, std::function<void()>>> m_waitingActs;
};

#endif // MM_SESSIONACTIVITYWATCHER_H
