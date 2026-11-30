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

#ifndef MM_FOREGROUNDPROBEINTERFACE_H
#define MM_FOREGROUNDPROBEINTERFACE_H

/**
 * @class ForegroundProbeInterface
 * @brief One question to the system: is the window in front of the person one of this program's?
 *
 * **Qt's own answer is not enough on Windows**: a program started while
 * the person works elsewhere (at login, a slow first start, a click in
 * another program during the splash) is refused the foreground by
 * Windows' foreground lock, yet its main window is activated inside its
 * own GUI thread -- Qt takes that WM_ACTIVATE as the truth, and
 * QWindow::isActive() stays true while another program is in front, until
 * BeeBEEP's window is really activated. So "the window is in front" is
 * two facts: Qt's active, and this answer. An owned interface, since the
 * system call has no virtual seam: one real adapter (Windows), a fake in
 * the tests, **none elsewhere**, where Qt's answer alone decides, as it
 * always did. Asked at the moment of a decision, never polled.
 */
class ForegroundProbeInterface
{
public:
  ForegroundProbeInterface() = default;
  virtual ~ForegroundProbeInterface() = default;
  ForegroundProbeInterface( const ForegroundProbeInterface& ) = delete;
  ForegroundProbeInterface& operator=( const ForegroundProbeInterface& ) = delete;
  ForegroundProbeInterface( ForegroundProbeInterface&& ) = delete;
  ForegroundProbeInterface& operator=( ForegroundProbeInterface&& ) = delete;

  /** @brief Whether the system's foreground window belongs to this process; on the GUI thread, never blocks. */
  [[nodiscard]] virtual bool isForegroundOurs() = 0;
};

#endif // MM_FOREGROUNDPROBEINTERFACE_H
