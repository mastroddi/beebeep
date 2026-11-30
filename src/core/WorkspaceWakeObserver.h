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

#ifndef MM_WORKSPACEWAKEOBSERVER_H
#define MM_WORKSPACEWAKEOBSERVER_H

#include <QObject>

/**
 * @class WorkspaceWakeObserver
 * @brief macOS's NSWorkspace word that the machine or its screens woke: a second witness of the resume, beside IOKit's.
 *
 * **Deliberately a second witness**: after a suspend's Bye BeeBEEP stays
 * off the network until a resume, and a resume IOKit never delivered
 * would leave it there for good. NSWorkspace's
 * `NSWorkspaceDidWakeNotification` and
 * `NSWorkspaceScreensDidWakeNotification` come through AppKit, not IOKit,
 * and only at a full wake, never in a DarkWake. Whoever listens decides
 * whether a resume is still missing. macOS only
 * (WorkspaceWakeObserver_apple.mm); lives on the main thread, where
 * AppKit posts them.
 */
class WorkspaceWakeObserver : public QObject
{
  Q_OBJECT

public:
  explicit WorkspaceWakeObserver( QObject* parent = nullptr );
  ~WorkspaceWakeObserver() override;

  WorkspaceWakeObserver( const WorkspaceWakeObserver& ) = delete;
  WorkspaceWakeObserver& operator=( const WorkspaceWakeObserver& ) = delete;

signals:
  /** @brief The machine or its screens woke; source names the notification. */
  void woke( const QString& source );

private:
  void* mp_didWakeToken = nullptr;        /**< The NSWorkspaceDidWakeNotification observer, retained. */
  void* mp_screensDidWakeToken = nullptr; /**< The NSWorkspaceScreensDidWakeNotification observer, retained. */
};

#endif // MM_WORKSPACEWAKEOBSERVER_H
