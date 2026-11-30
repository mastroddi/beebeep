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

#ifndef MM_RUNMARKERFACTS_H
#define MM_RUNMARKERFACTS_H

#include <QDateTime>
#include <QString>

/**
 * @struct RunMarkerFacts
 * @brief What the marker of a run that did not end says of that run.
 *
 * **Deliberately readable may be false**: a marker torn by a power cut, or one that cannot be read, is still a run that did
 * not end, with its facts empty.
 */
struct RunMarkerFacts
{
  bool readable{ false };        /**< The file parsed: the fields below are its own. */
  QString version;               /**< The version of that run. */
  QString commit;                /**< The commit of that run. */
  QDateTime startedAt;           /**< When that run started. */
  bool teardownOverran{ false }; /**< The person or the system asked to quit, and that run's teardown passed its budget. */
};

#endif // MM_RUNMARKERFACTS_H
