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
#ifndef MM_SEARCHRUNPROGRESS_H
#define MM_SEARCHRUNPROGRESS_H

#include <QMetaType>
#include <QtGlobal>

/**
 * @struct SearchRunProgress
 * @brief How far the unicast Announces of a network search are, as the network thread counts them for Core.
 *
 * One value per change of phase, and at most one a second while asking
 * (NetworkManager::searchRunProgressed()). **It names the search it
 * answers** (ask): the two threads talk by queued signals, so the end of
 * an older search can arrive after a new one was asked, and must not end it.
 */
struct SearchRunProgress
{
  /** @brief Where the run is. In-process only. */
  enum class Phase : quint8
  {
    None = 0,       /**< Nothing reported yet. */
    Waiting,        /**< The search's Announce has not left yet (the cooldown): nothing counted. */
    Asking,         /**< Addresses left to announce to. */
    Answers,        /**< The last address was announced to: its answer is waited for. */
    NetworkGone,    /**< We are on no network: the next one is waited for, for a bounded time. */
    Ended,          /**< Finished: everybody was asked and had the time to answer. */
    NothingToAsk,   /**< No address to announce to: no IPv4 subnet, the run turned off, or not announcing. */
    Cut,            /**< Cut short: the network stopped, or announcing did. */
    NetworkChanged, /**< Cut short because our own subnets changed: the addresses left were the old network's. */
    NumPhases
  };

  quint32 ask{ 0 };         /**< The search it answers: what NetworkManager::requestBroadcast() was given last. */
  Phase phase{ Phase::None };
  int total{ 0 };           /**< The addresses of every run going, those done included. */
  int done{ 0 };            /**< Of them, the ones behind: announced to, or skipped (ours, linked already, announced to already in this round). */
  int sent{ 0 };            /**< Of them, the ones really announced to. */
  qint64 msecsLeft{ 0 };    /**< About how long until the end, the answers' wait included. */

  /** @brief Nothing more will come from this run. */
  [[nodiscard]] constexpr bool isOver() const noexcept { return phase >= Phase::Ended; }

  [[nodiscard]] friend constexpr bool operator==( const SearchRunProgress&, const SearchRunProgress& ) noexcept = default;
};

Q_DECLARE_METATYPE( SearchRunProgress )

#endif // MM_SEARCHRUNPROGRESS_H
