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

#ifndef MM_MACSPACEWATCHER_H
#define MM_MACSPACEWATCHER_H

#include <QObject>

/**
 * @class MacSpaceWatcher
 * @brief macOS only. Says when another Space (a desktop, or a window in full screen) has come to the screen.
 *
 * Activating a window of another Space gives it the keyboard at once, while
 * the screen is still sliding there: this is the end of it.
 */
class MacSpaceWatcher : public QObject
{
  Q_OBJECT

public:
  explicit MacSpaceWatcher( QObject* parent = nullptr );
  ~MacSpaceWatcher() override;

signals:
  /** @brief The Space on the screen has changed. */
  void activeSpaceChanged();

private:
  void* mp_observer = nullptr; ///< What NSNotificationCenter gave, to be given back.
};

#endif // MM_MACSPACEWATCHER_H
