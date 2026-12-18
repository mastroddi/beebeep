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
#ifndef MM_SEARCHPROGRESS_H
#define MM_SEARCHPROGRESS_H

#include "CoreTypes.h"
#include "SearchDistance.h"

#include <QSet>
#include <QtGlobal>

/**
 * @struct SearchProgress
 * @brief What is shown of the search somebody asked for: how far it is, how long is left, how it ended and who it found.
 *
 * Core::searchProgress(), published to the interface and read by the
 * console. A search BeeBEEP starts by itself is never here.
 */
struct SearchProgress
{
  /** @brief Where the search is, or how the last one ended. In-process only. */
  enum class State : quint8
  {
    None = 0,  /**< No search asked in this run. */
    Searching, /**< Running. */
    Finished,  /**< Ran to its end: "Search finished" may be said. */
    Stopped,   /**< Stopped by whoever asked: nothing is said of it. */
    NumStates
  };

  static constexpr int c_fullPermille = 1000; /**< permille when everything is done. */
  static constexpr int c_unknown = -1;        /**< permille and secondsLeft while nothing can be measured yet. */

  State state{ State::None };
  quint32 serial{ 0 };                               /**< One more at each search begun: two ends alike are two ends. */
  SearchDistance distance{ SearchDistance::Near };   /**< How far it looks. */
  bool byNetwork{ false };                           /**< The network is one of its ways: only then is a farther search a way on. */
  bool oneNetwork{ false };                          /**< Only a network just added is asked: a farther search would widen ours, not that one. */
  int permille{ c_unknown };                         /**< Done, in thousandths; c_unknown: a bar that only moves. */
  int secondsLeft{ c_unknown };                      /**< About how long is left; c_unknown: not said. */
  int addressesAsked{ 0 };                           /**< The addresses really announced to; 0: none, and nothing is said of it. */
  QSet<VNumber> foundUsers;                          /**< Who is reachable and was not when it began; as they were at its end, once over. */

  [[nodiscard]] friend bool operator==( const SearchProgress&, const SearchProgress& ) noexcept = default;
};

#endif // MM_SEARCHPROGRESS_H
