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
#ifndef MM_SMARTSEARCHPROGRESS_H
#define MM_SMARTSEARCHPROGRESS_H

#include "SearchMechanisms.h"
#include "SearchProgress.h"
#include "SearchRunProgress.h"

#include <QSet>

/**
 * @class SmartSearchProgress
 * @brief Decides when each way of a search is over, when the whole search is, and what is shown of it meanwhile.
 *
 * - **Each way has its own window** and is stopped at its own end:
 *   multicast its few seconds, Bluetooth its longer ones (two people
 *   press Search seconds apart), the network as long as its addresses
 *   take. One window for all would keep Bluetooth scanning for the
 *   minutes a far search asks.
 * - **The search is over when its longest way is**, and never before the
 *   minimum: the broadcast's answers need it.
 * - **Only a search somebody asked for is shown**: one BeeBEEP starts by
 *   itself has its ways stopped here all the same, and is never
 *   "searching". Somebody asking during one makes it theirs.
 * - **What is shown never goes back**, but when there is more to ask than
 *   there was (a farther search, another network): then going back is the
 *   truth.
 *
 * **Deliberately counts ticks, one a second, no clock**: Core drives it
 * from its heartbeat, and a test by hand. Pure: it sends nothing and
 * stops nothing, it says what is due.
 */
class SmartSearchProgress
{
public:
  /** @brief The ways' windows, in ticks. */
  struct Windows
  {
    int minimum{ 0 };   /**< No search is over before this; also multicast's window. */
    int bluetooth{ 0 }; /**< Bluetooth's. */
    int silence{ 0 };   /**< The network is over after this long without a report: it reports every second. 0: never. */
  };

  /** @brief What is to be done now. */
  struct Due
  {
    bool stopBluetooth{ false }; /**< Bluetooth's window is over. */
    bool stopMulticast{ false }; /**< Multicast's window is over. */
    bool finished{ false };      /**< The search somebody asked for has just finished. */
  };

  /**
   * @brief A search starts, or joins the one running: its ways are added, no window is ever shortened.
   * @param asked True when a person or the console asked: shown from now on.
   * @param ways The ways it uses.
   * @param windows The windows, from now.
   * @param distance How far it looks; a nearer one never narrows the running search.
   * @param ask The number its network request carries (SearchRunProgress::ask); ignored without the network.
   * @param reachable The users online or reached through a relay now; kept only when a shown search begins.
   * @param one_network Only one added network is asked (SearchProgress::oneNetwork); joined to a wider search, it is part of that one.
   */
  void start( bool asked, const SearchMechanisms& ways, const Windows& windows, SearchDistance distance, quint32 ask, const QSet<VNumber>& reachable,
              bool one_network = false );

  /** @brief The network way goes on as another request, on another network: counted again from the beginning, at distance. */
  void restartNetwork( SearchDistance distance, quint32 ask );

  /** @brief The network thread reported; one about an older request is ignored. @return True when it was taken. */
  bool noteRun( const SearchRunProgress& run );

  /**
   * @brief Bluetooth went off the air: it keeps only what is left of the minimum, in which the adapter may come back.
   * @return What is due, as tick(): past the minimum its way is over now.
   */
  Due endBluetooth();

  /**
   * @brief One second passed.
   * @param reachable The users online or reached through a relay now.
   * @return What is due.
   */
  Due tick( const QSet<VNumber>& reachable );

  /** @brief Stopped by whoever asked. @return The ways to stop; finished stays false. */
  Due stop();

  /** @brief Whether a search somebody asked for is running. */
  [[nodiscard]] bool isSearching() const noexcept;

  /** @brief Whether the running search is waiting for the network's answers: a change of network restarts it. */
  [[nodiscard]] bool isNetworkRunning() const noexcept;

  /** @brief What is shown. */
  [[nodiscard]] const SearchProgress& progress() const noexcept;

  /**
   * @brief Who a search found: the one rule of the word.
   *
   * **Whoever is reachable now and was not when it began**, seen for the
   * first time or a colleague of years who has just come back: to the
   * person searching both were not there, and now are. Who was there and
   * left is not found on coming back.
   */
  [[nodiscard]] static QSet<VNumber> foundUsers( const QSet<VNumber>& reachable, const QSet<VNumber>& reachable_at_start );

private:
  /** @brief Whether the network way is over. */
  [[nodiscard]] bool isNetworkOver() const noexcept;
  /** @brief Ends the search when every way is over. */
  void finishIfOver( Due* due );
  /** @brief Nothing measured yet: another network is counted from the beginning. */
  void forgetMeasure();
  /** @brief Brings permille, secondsLeft and addressesAsked up to date. */
  void measure();

  SearchProgress m_progress;
  QSet<VNumber> m_reachableAtStart; /**< What foundUsers() is judged against. */
  SearchRunProgress m_run;      /**< The last report about m_ask. */
  quint32 m_ask{ 0 };           /**< The network request whose reports count. */
  int m_elapsedTicks{ 0 };      /**< Since the shown search began. */
  int m_minimumTicks{ 0 };      /**< Left of the minimum. */
  int m_bluetoothTicks{ 0 };    /**< Left of Bluetooth's window. */
  int m_multicastTicks{ 0 };    /**< Left of multicast's. */
  int m_silentTicks{ 0 };       /**< Since the network's last report. */
  int m_silenceWindow{ 0 };     /**< Windows::silence. */
  int m_minimumWindow{ 0 };     /**< Windows::minimum, for a restart. */
  int m_measuredTotal{ -1 };    /**< The total permille was last measured against: it may go back only when this changes. */
  bool m_network{ false };      /**< The shown search uses the network. */
};

#endif // MM_SMARTSEARCHPROGRESS_H
