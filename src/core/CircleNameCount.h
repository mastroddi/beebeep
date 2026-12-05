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


#ifndef MM_CIRCLENAMECOUNT_H
#define MM_CIRCLENAMECOUNT_H

#include "CircleList.h"

#include <QList>
#include <QString>

/**
 * @struct CircleNameCount
 * @brief One circle the people we are linked with are in, and how many of them: what "Add a circle" offers.
 *
 * **Only from linked peers' preferences**: an Announce carries tokens,
 * never a name, so a newcomer is offered only the names of those it links
 * with.
 */
struct CircleNameCount
{
  QString text;   /**< The spelling most of them use; of two as common, the first in QString order. */
  int count{ 0 }; /**< How many of the lists name it. */

  /** @brief Every circle of lists, counted once per list, the most named first, then by spelling. */
  [[nodiscard]] static QList<CircleNameCount> countAll( const QList<CircleList>& lists );

  bool operator==( const CircleNameCount& ) const = default;
};

#endif // MM_CIRCLENAMECOUNT_H
