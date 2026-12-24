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

#ifndef MM_WINDOWGEOMETRYCONTROLLER_H
#define MM_WINDOWGEOMETRYCONTROLLER_H

#include <QElapsedTimer>
#include <QList>
#include <QMargins>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QRect>
#include <QSettings>
#include <QSize>
#include <QString>
#include <QTimer>
#include <QWindow>

#include <functional>

/**
 * @class WindowGeometryController
 * @brief QML-facing persistence of a top-level window's position, size and visibility in the settings file.
 *
 * Main.qml restores the main window on startup (or centers it on the first
 * run), then has it watched: every move or resize is saved once the window
 * settles, and the close saves it at once. **Deliberately a small object of
 * its own, not part of the application object**: no class derives from
 * `Q*Application`, and this is the only window-related thing the
 * old `Application` did.
 *
 * **Placed by its frame, never by its client area**: QML's `Window.x`/`y`
 * and `QWindow::setGeometry()` position the client area, so a window put at
 * a screen's top edge that way has its title bar above it wherever the
 * window system takes the value literally (Windows). The position saved and
 * restored is `QWindow::framePosition()`, the size the client's, and the
 * decisions over rectangles are static and pure, so the tests hand them a
 * "screen" as a plain available rectangle.
 *
 * **Saved whenever it changes, debounced**: a logoff, a shutdown, a crash
 * or a console `quit` never reach `onClosing`. The debounce reads an
 * injected monotonic clock, so a test drives it by hand instead of waiting.
 */
class WindowGeometryController : public QObject
{
  Q_OBJECT
public:
  /** @brief Milliseconds since an arbitrary fixed point, never going back. */
  using MonotonicClock = std::function<qint64()>;

  /** @brief How long a window must stay still before its geometry is saved. */
  static constexpr int c_saveDebounceMsecs = 1000;

  /** @brief How long a window that was maximized or full screen has to be back among the others before it is placed again (resetWindow()). */
  static constexpr int c_leaveLargeMsecs = 300;

  /** @brief The share of its screen's short side a window sized to its content may take at most (fitWindowToContent()). */
  static constexpr double c_contentShortSideShare = 0.8;

  /**
   * @brief Constructs the controller over settings, which must outlive it, on the real monotonic clock.
   * @param settings Where the geometry is stored, under `<group_name>/x|y|width|height|visibility`.
   * @param parent Optional QObject parent.
   */
  explicit WindowGeometryController( QSettings& settings, QObject* parent = nullptr );

  /**
   * @brief Constructs the controller on the given clock -- the test seam of the debounce.
   * @param settings Where the geometry is stored.
   * @param monotonic_msecs The clock saveIfSettled() compares against.
   * @param parent Optional QObject parent.
   */
  WindowGeometryController( QSettings& settings, MonotonicClock monotonic_msecs, QObject* parent = nullptr );

  /**
   * @brief Persists a window's frame position, client size and visibility under group_name.
   *
   * **Only a window shown normally stores its position and size**: a
   * minimized window on Windows sits at (-32000, -32000), and a maximized
   * one has the screen's size, neither of them a place to come back to. A
   * maximized or full-screen window stores only its visibility; a
   * minimized or hidden one (hidden to the tray, say) stores nothing.
   *
   * @param p_window Window whose geometry is saved; ignored if null.
   * @param group_name Settings group the values are stored under.
   */
  Q_INVOKABLE void saveWindowGeometry( QWindow* p_window, const QString& group_name );

  /** @brief Nothing saved from now on: a run that writes nothing into the data folder (CoreBootstrap::isDataFolderReadOnly()). */
  void setReadOnly( bool read_only ) noexcept;

  /**
   * @brief Restores a window's geometry saved under group_name, pulled onto a screen that still exists.
   * @param p_window Window to place and resize; ignored if null.
   * @param group_name Settings group the values were stored under.
   * @return True if a stored geometry was found and applied, false otherwise.
   */
  Q_INVOKABLE bool restoreWindowGeometry( QWindow* p_window, const QString& group_name );

  /** @brief Forgets group_name and the groups inside it; nothing on a run that writes nothing. */
  void forgetGroup( const QString& group_name );

  /** @brief Whether saveWindowGeometry() ever wrote under group_name, and nobody forgot it since. */
  [[nodiscard]] bool hasSavedGeometry( const QString& group_name ) const;

  /**
   * @brief Makes a window not shown yet maximized if it was when saved under group_name; nothing otherwise.
   *
   * Called after restoreWindowGeometry(), whose place and size stay the ones it goes back to. The window must then be shown
   * as it is (WindowShower::showAsItWas()): QWindow::show() is showNormal(). **A full-screen window comes back at its normal
   * size**: the full screen is asked for each time, not a way to keep a messenger.
   * @param p_window The window; ignored if null.
   * @param group_name Settings group the values were stored under.
   */
  Q_INVOKABLE void restoreMaximized( QWindow* p_window, const QString& group_name );

  /**
   * @brief Centers a window, frame included, on its screen's available area -- the first run's placement.
   * @param p_window Window to place; ignored if null.
   */
  Q_INVOKABLE void centerWindow( QWindow* p_window );

  /**
   * @brief Resizes a window to show content at its own proportions, as large as fittedClientSize() allows on its screen, then centers it.
   * @param p_window Window to size and place; ignored if null or content is empty.
   * @param content The content's own size: a shared screen's pixels.
   * @param chrome What the window shows besides the content, added to it: a header and a status line's height.
   */
  Q_INVOKABLE void fitWindowToContent( QWindow* p_window, const QSize& content, const QSize& chrome );

  /**
   * @brief Every window back to a clean start: forgetSavedPlaces(), then windowsReset() for those open now.
   */
  Q_INVOKABLE void resetWindows();

  /**
   * @brief Forgets every place, size and visibility saved, whatever window they are of, and the change still waiting to be saved.
   *
   * **Found by what saveWindowGeometry() writes, never from a list of
   * windows**: a window that starts keeping its place tomorrow is
   * forgotten too. The other values of such a group stay.
   */
  void forgetSavedPlaces();

  /**
   * @brief Puts an open window back as on its first day: out of maximized or full screen, at its first size, centred on its screen.
   *
   * **Placed twice when it was large**: a window system takes it out of
   * that state in its own time, and gives it back its old place and its
   * title bar meanwhile.
   * @param p_window The window; ignored if null.
   * @param first_size The client size it opens with the first time.
   * @param content The size of what it shows at its own proportions, as fitWindowToContent(): first_size does not count then. Empty for none.
   * @param chrome What it shows besides content.
   */
  Q_INVOKABLE void resetWindow( QWindow* p_window, const QSize& first_size, const QSize& content = QSize(), const QSize& chrome = QSize() );

  /**
   * @brief Saves the window's geometry under group_name whenever it moves, resizes or changes visibility, once it has been still for c_saveDebounceMsecs.
   *
   * One window at a time: a second call replaces the first. The last
   * pending change is also saved at `QCoreApplication::aboutToQuit()`.
   *
   * @param p_window Window to watch; ignored if null.
   * @param group_name Settings group its geometry is stored under.
   */
  Q_INVOKABLE void watchWindow( QWindow* p_window, const QString& group_name );

  /**
   * @brief The debounce's decision: saves the watched window if it changed and has been still long enough.
   * @return True if it saved.
   */
  bool saveIfSettled();

  /**
   * @brief Saves the watched window's pending change now, settled or not.
   * @return True if there was one to save (written or not: a hidden window writes nothing).
   */
  bool flush();

  /**
   * @brief Where a saved frame goes back: onto the available area holding most of it, moved and shrunk to fit inside.
   *
   * **A frame on no area at all goes to the first one** -- the caller puts
   * the primary screen first -- a monitor unplugged since the save being
   * the usual cause.
   *
   * @param frame The saved frame rectangle.
   * @param available_areas The screens' available geometries, the primary first; empty returns frame unchanged.
   * @return The frame rectangle to apply.
   */
  [[nodiscard]] static QRect clampedFrame( const QRect& frame, const QList<QRect>& available_areas );

  /**
   * @brief A frame of frame_size centered on available_area, shrunk to fit if larger.
   * @param frame_size The window's size, frame included.
   * @param available_area The screen's available geometry.
   * @return The frame rectangle to apply.
   */
  [[nodiscard]] static QRect centeredFrame( const QSize& frame_size, const QRect& available_area );

  /**
   * @brief The frame rectangle of a client area of client_size whose frame starts at frame_position.
   * @param frame_position The frame's top-left corner.
   * @param client_size The client area's size.
   * @param frame_margins The window system's decoration around the client area.
   * @return The frame rectangle.
   */
  [[nodiscard]] static QRect frameRect( const QPoint& frame_position, const QSize& client_size, const QMargins& frame_margins );

  /**
   * @brief The client size that shows content at its own proportions on available_area.
   *
   * **The rule** (a screen share's viewer): the window's side
   * along the screen's short side -- its height on a landscape screen, its
   * width on a portrait one -- is at most c_contentShortSideShare of that
   * side, chrome counted inside it so the whole window keeps the rule; the
   * frame stays inside the available area; and **the content is never
   * shown larger than its own size**: a small stream on a large monitor
   * opens at its pixels one for one.
   *
   * @param content The content's own size; empty returns an empty size.
   * @param chrome Added to the scaled content: the header, the status line.
   * @param frame_margins The window system's decoration, kept inside the area.
   * @param available_area The screen's available geometry.
   * @return The client size to apply.
   */
  [[nodiscard]] static QSize fittedClientSize( const QSize& content, const QSize& chrome, const QMargins& frame_margins, const QRect& available_area );

signals:
  /** @brief Emitted by resetWindows(), the places forgotten: each window open now answers with resetWindow(), its own first size in hand. */
  void windowsReset();

private:
  /** @brief The window's decoration, its platform window created first if it has none yet. */
  static QMargins knownFrameMargins( QWindow* p_window );

  /** @brief Applies frame: the frame's position, the client's size inside it (frame_margins read once by the caller, the same ones its frame was computed with). */
  static void applyFrame( QWindow* p_window, const QRect& frame, const QMargins& frame_margins );

  /** @brief Drops the pending change: saved, or its window gone. */
  void forgetPendingChange();

  /** @brief Notes a change of the watched window and arms the debounce. */
  void onWatchedWindowChanged();

  QSettings& m_settings;
  bool m_readOnly = false; /**< See setReadOnly(). */
  QElapsedTimer m_monotonicClock; /**< The real clock behind m_monotonicMsecs; unused when a clock is injected. */
  MonotonicClock m_monotonicMsecs;
  QPointer<QWindow> mp_watchedWindow;
  QString m_watchedGroupName;
  qint64 m_lastChangeMsecs; /**< When the watched window last changed, on m_monotonicMsecs; -1 when nothing waits to be saved. */
  QTimer m_debounceTimer;

};

#endif // MM_WINDOWGEOMETRYCONTROLLER_H
