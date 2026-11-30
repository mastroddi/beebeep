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

#ifndef MM_RUNMARKER_H
#define MM_RUNMARKER_H

#include "RunMarkerFacts.h"

#include <QJsonObject>
#include <QString>

#include <optional>

/**
 * @class RunMarker
 * @brief The file that says a run is going: written at the start, removed when it ends; still there at the next start, the run did not end.
 *
 * **Deliberately no crash handler**: nothing runs at the moment of the death, so every kind of death is seen and nothing can go
 * wrong inside a dying process. The price is that a power cut, a forced end from the system's task manager and an installer
 * ending the app read the same, which is why the words shown to a person say "closed unexpectedly" and never "crashed".
 *
 * **Desktops and the relay only**: a phone's system ends apps as a matter of course, so a marker there would cry wolf.
 *
 * **Never in the way**: a data folder that refuses the write costs a log line, never the start.
 */
class RunMarker
{
public:
  /** @brief A marker for the run owning data_folder; nothing is read or written yet. */
  explicit RunMarker( const QString& data_folder );

  RunMarker( const RunMarker& ) = delete;
  RunMarker& operator=( const RunMarker& ) = delete;

  /** @brief False on a phone: the caller then has no marker to keep. */
  [[nodiscard]] static bool isSupported() noexcept;

  /** @brief The marker's file name in the data folder. */
  [[nodiscard]] static QString fileName();

  /**
   * @brief What the previous run left, if it did not end; call before begin().
   * @return Nothing after a clean end; the facts otherwise, unreadable ones included.
   */
  [[nodiscard]] std::optional<RunMarkerFacts> leftover() const;

  /** @brief Says this run is going, in place of whatever was there. */
  void begin( const QString& version, const QString& commit, const QDateTime& started_at );

  /**
   * @brief Says this run was asked to quit and its teardown passed its budget.
   *
   * The process is about to be ended without its last steps. The next start still makes a report of it, for us, but never
   * tells the person something closed unexpectedly: they asked it to close.
   */
  void noteTeardownOverran();

  /** @brief This run ended: the marker goes. */
  void end();

private:
  void write();

  QString m_path;
  QJsonObject m_content;
};

#endif // MM_RUNMARKER_H
