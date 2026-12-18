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

#ifndef MM_SEARCHBANNERCONTROLLER_H
#define MM_SEARCHBANNERCONTROLLER_H

#include "CoreTypes.h"
#include "SearchDistance.h"

#include "SmartJustFound.h"

#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>

#include <optional>

class CoreClient;

/**
 * @class SearchBannerController
 * @brief What the Users list's banner says of a search somebody asked for: how far it is, how it ended, whom it found, and the two things to do about it.
 *
 * Core measures and decides when a search is over (Core::searchProgress());
 * this class decides only how long its end stays on screen:
 * - **Somebody found**: gone by itself after endShownMsecs, the people are
 *   in the list, tagged.
 * - **Nobody found**: until closed, since it offers the ways on.
 * - **Stopped by the person**: nothing is said, they know.
 *
 * A search BeeBEEP starts by itself is not here: its bar only moves
 * (AppController::isSearchingForPeers()).
 *
 * **The tag of who was found outlives the banner** and the visit to the
 * Users list: until the next search, or until its minutes are over
 * (SmartJustFound).
 */
class SearchBannerController : public QObject
{
  Q_OBJECT

  /** @brief "searching", "finished", or empty: no banner of a search somebody asked for. */
  Q_PROPERTY( QString phase READ phase NOTIFY changed )
  /** @brief Done, in thousandths; -1 while it cannot be measured: the bar only moves. */
  Q_PROPERTY( int permille READ permille NOTIFY changed )
  /** @brief About how long is left, rounded up to 5 seconds so that it does not flicker; -1 while not known. */
  Q_PROPERTY( int secondsLeft READ secondsLeft NOTIFY changed )
  /** @brief How many addresses were asked; 0: none, nothing to say. */
  Q_PROPERTY( int addressesAsked READ addressesAsked NOTIFY changed )
  /** @brief The ids of whom the search found, for the count. */
  Q_PROPERTY( QVariantList foundUsers READ foundUsers NOTIFY changed )
  /** @brief The ids of who is "Just found" now, for the rows' tag: foundUsers less those whose minutes are over. */
  Q_PROPERTY( QVariantList justFoundUsers READ justFoundUsers NOTIFY changed )
  /** @brief Whether a farther search would ask more addresses than the one just finished. */
  Q_PROPERTY( bool canSearchFarther READ canSearchFarther NOTIFY changed )

public:
  /** @brief How long "Search finished: 2 users found" stays. */
  static constexpr int c_endShownMsecs = 8000;
  /** @brief The longest wait before the tags are judged again: a timer stops while the computer sleeps, their minutes do not. */
  static constexpr int c_tagsJudgedMsecs = 60 * 1000;

  /**
   * @brief Follows core_client's search from now on.
   * @param core_client Where the search is read and asked; must outlive this object.
   * @param end_shown_msecs How long an end with somebody found stays; tests pass a short one.
   * @param just_found How long who was found is tagged.
   * @param tags_judged_msecs How often, at least, the tags are judged while somebody has one; tests pass a short one.
   * @param parent Optional QObject parent.
   */
  explicit SearchBannerController( CoreClient& core_client, int end_shown_msecs = c_endShownMsecs, SmartJustFound just_found = SmartJustFound(),
                                   int tags_judged_msecs = c_tagsJudgedMsecs, QObject* parent = nullptr );

  [[nodiscard]] QString phase() const;
  [[nodiscard]] int permille() const;
  [[nodiscard]] int secondsLeft() const;
  [[nodiscard]] int addressesAsked() const;
  [[nodiscard]] QVariantList foundUsers() const;
  [[nodiscard]] QVariantList justFoundUsers() const;
  [[nodiscard]] bool canSearchFarther() const;

  /** @brief The banner's cross while searching: the search stops. */
  Q_INVOKABLE void stop();

  /** @brief The banner's cross at the end: the banner goes, the tags stay. */
  Q_INVOKABLE void close();

  /**
   * @brief Searches the next distance that asks more addresses, this once: the distance chosen in Find users is not touched.
   *
   * **Deliberately the network alone**: only the network has a distance,
   * and Bluetooth has just had its time.
   */
  Q_INVOKABLE void searchFarther();

  /** @brief The person left the Users list: an end with somebody found is not shown again on coming back. The tags stay. */
  Q_INVOKABLE void leaveUsersList();

signals:
  /** @brief Any of the properties changed. */
  void changed();

private:
  /** @brief Core's search changed: an end with somebody found starts its time, whom it found their minutes. */
  void refresh();
  /** @brief Judges who carries the tag and waits for the next one to go. */
  void waitForNextTag();
  /** @brief The next distance with more addresses than the last search's; nothing when there is none. */
  [[nodiscard]] std::optional<SearchDistance> fartherDistance() const;

  CoreClient& m_coreClient;
  QTimer m_endTimer;
  SmartJustFound m_justFound;
  int m_tagsJudgedMsecs;
  QSet<VNumber> m_tagged;  /**< Who carried the tag when last judged. */
  QTimer m_justFoundTimer; /**< Until the next tag goes, m_tagsJudgedMsecs at most. */
  quint32 m_closedSerial{ 0 };  /**< The search whose end is not shown any more. */
};

#endif // MM_SEARCHBANNERCONTROLLER_H
