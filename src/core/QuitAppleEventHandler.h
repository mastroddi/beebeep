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

#ifndef MM_QUITAPPLEEVENTHANDLER_H
#define MM_QUITAPPLEEVENTHANDLER_H

#include <QObject>

#include <functional>

/**
 * @class QuitAppleEventHandler
 * @brief macOS: answers the quit Apple Event itself, so a logout, a restart or a shutdown reaches BeeBEEP as the system's quit, not the person's.
 *
 * loginwindow ends a session by sending every application the quit Apple
 * Event with a reason (`kAEQuitReason`: a logout, a restart, a shutdown);
 * a person's quit from the Dock or a script carries none, and Cmd+Q never
 * comes here (it is AppKit's terminate). AppKit's own handler for the event
 * asks the application delegate, and Qt's answers "cancel" even when it
 * accepts the quit (it leaves through its own event loop), which AppKit
 * passes on to loginwindow as "User canceled": loginwindow shows its
 * "interrupted logout" dialog until the process is gone.
 *
 * With a reason, this handler emits systemQuitAsked() and answers noErr;
 * without one it does what AppKit's handler would have done, the injected
 * person's quit (AppKit's terminate in production).
 *
 * **Deliberately installed once launching has finished**: AppKit installs
 * its default handlers while the application finishes launching, and the
 * last one installed is the one called. install() runs on
 * `NSApplicationDidFinishLaunchingNotification`, or at once when launching
 * is already over; with no AppKit application (`--no-gui`) it never runs
 * and nothing changes.
 *
 * **Deliberately any reason**: only the system sets one.
 *
 * **Deliberately queued**: systemQuitAsked() is emitted from the event
 * loop, after the answer has left, so the teardown never runs inside the
 * Apple Event.
 *
 * Lives on the main thread, where AppKit delivers Apple Events.
 */
class QuitAppleEventHandler : public QObject
{
  Q_OBJECT
public:
  /**
   * @param persons_quit What a quit with no reason does; empty: AppKit's terminate, as AppKit's own handler would.
   * @param parent Optional QObject parent.
   */
  explicit QuitAppleEventHandler( std::function<void()> persons_quit = {}, QObject* parent = nullptr );
  ~QuitAppleEventHandler() override;
  QuitAppleEventHandler( const QuitAppleEventHandler& ) = delete;
  QuitAppleEventHandler& operator=( const QuitAppleEventHandler& ) = delete;

  /** @brief Installs the handler for the quit Apple Event now, in place of AppKit's; a second call does nothing. */
  void install();

  /** @brief Whether install() has run. */
  [[nodiscard]] bool isInstalled() const noexcept { return mp_handler != nullptr; }

  /**
   * @brief The handler's decision, given the event's reason.
   * @param reason The `kAEQuitReason` four-character code; 0 when the event carries none.
   */
  void takeQuit( quint32 reason );

signals:
  /** @brief The system asked BeeBEEP to quit (a logout, a restart, a shutdown); emitted from the event loop. */
  void systemQuitAsked();

private:
  std::function<void()> m_personsQuit;
  void* mp_launchObserver = nullptr; /**< The NSApplicationDidFinishLaunchingNotification observer, retained; null once install() ran. */
  void* mp_handler = nullptr;        /**< The installed AEEventHandlerUPP; null before install(). */
};

#endif // MM_QUITAPPLEEVENTHANDLER_H
