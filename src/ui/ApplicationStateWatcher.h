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

#ifndef MM_APPLICATIONSTATEWATCHER_H
#define MM_APPLICATIONSTATEWATCHER_H

#include <QObject>

#include <functional>

/**
 * @class ApplicationStateWatcher
 * @brief The application's state as it really is after each change: the one place BeeBEEP hears it from.
 *
 * **Deliberately never the value the signal carries**: on Android Qt's own
 * first listener of QGuiApplication::applicationStateChanged() delivers the
 * window system's waiting events before it returns. A notification pressed
 * with the application in front pauses and resumes its activity in the same
 * millisecond, so "active" is waiting while "inactive" is announced: it is
 * announced inside it, and every later listener hears "active" first and the
 * older "inactive" last. Taken at its word, BeeBEEP was in the background
 * until the next real change: the open chat stayed unread and notified. The
 * signal only says that something changed; the state is read.
 *
 * A state already told is not told again, nor one that passed before it could
 * be read. DockReopenWatcher, which needs an Active after an Active, listens
 * to Qt itself.
 */
class ApplicationStateWatcher final : public QObject
{
  Q_OBJECT
public:
  /** @brief Follows the running QGuiApplication, which must exist. */
  explicit ApplicationStateWatcher( QObject* parent = nullptr );
  /** @brief Reads the state from read_state instead, for a test. */
  explicit ApplicationStateWatcher( std::function<Qt::ApplicationState()> read_state, QObject* parent = nullptr );

  /** @brief The state last told. */
  [[nodiscard]] Qt::ApplicationState state() const noexcept;

signals:
  /** @brief The application is in state now. */
  void stateChanged( Qt::ApplicationState state );

private:
  void onSomethingChanged();

  std::function<Qt::ApplicationState()> m_readState;
  Qt::ApplicationState m_state;
};

#endif // MM_APPLICATIONSTATEWATCHER_H
