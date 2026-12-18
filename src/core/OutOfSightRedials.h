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


#ifndef MM_OUTOFSIGHTREDIALS_H
#define MM_OUTOFSIGHTREDIALS_H

#include "LinkDeclaration.h"
#include "NetworkAddress.h"

#include <QByteArray>
#include <QList>
#include <QSet>
#include <QString>
#include <QUuid>

#include <functional>
#include <optional>

/**
 * @class OutOfSightRedials
 * @brief The peers a link found out of sight with no network password, kept to be dialed again when our circles bring them into sight.
 *
 * Without a network password an Announce carries no circle tokens, so once
 * a link closed two peers out of each other's sight nothing they hear
 * changes when one of them joins a circle the other is in: no Announce
 * says so. Each entry is what that peer's link declared, the address it
 * listens at and the network it was learned on; when our circles change,
 * the entries now in sight are taken out to be dialed, once. Under a
 * password the Announce's tokens do this, and nothing is kept here.
 *
 * **What the peer declared is kept opaque**: whether it is in sight is
 * asked of the caller's judge, the same function a link is judged by, so
 * a change of how sight is judged changes nothing here. **One entry per
 * uuid and key**: a link under a person's uuid with another key is another
 * peer's, and must neither replace nor drop what the person's own link
 * left here. **Memory only**,
 * for the run, never stored or shown; bounded, the oldest entry out first.
 */
class OutOfSightRedials
{
public:
  /**
   * @struct Entry
   * @brief One peer found out of sight.
   */
  struct Entry
  {
    QUuid uuid;                   /**< Whose it is. */
    NetworkAddress listenAddress; /**< Where its link said it listens. */
    QString networkKey;           /**< The network it was learned on: dialed only while that network is joined. */
    LinkDeclaration declared;     /**< What its link declared, judged only by the caller. */
    QByteArray e2eKey;            /**< The E2E key it declared under: its tokens are bound to it. */
  };

  /** @brief The most entries kept; 0 keeps none. A smaller bound drops the oldest at once. */
  void setMax( int max_entries );
  /** @brief Keeps entry, replacing what its uuid had under the same key; past the bound the oldest goes. */
  void note( const Entry& entry );
  /** @brief Forgets uuid under every key: it was blocked. */
  void forget( const QUuid& uuid );
  /** @brief Forgets uuid under e2e_key alone: it linked again, proving that key. */
  void forget( const QUuid& uuid, const QByteArray& e2e_key );
  /**
   * @brief Forgets every entry learned on a network not in network_keys -- the interface it came through went.
   * @return How many were forgotten.
   */
  int forgetNetworksNotIn( const QSet<QString>& network_keys );
  /**
   * @brief Takes out the entries in_sight says are in sight now, oldest first: each is dialed once.
   * @param in_sight The judge of an entry -- the one a link is judged by.
   */
  [[nodiscard]] QList<Entry> takeInSight( const std::function<bool( const Entry& )>& in_sight );
  /**
   * @brief Takes out uuid's entry under e2e_key, if one is kept: that key was replaced, so nobody declares under it again -- dialed once.
   */
  [[nodiscard]] std::optional<Entry> take( const QUuid& uuid, const QByteArray& e2e_key );
  /** @brief Forgets everything: the network password changed, or the network stopped. */
  void clear();
  /** @brief Whose entries are kept, the oldest first; a uuid once for each key it is kept under. */
  [[nodiscard]] QList<QUuid> uuids() const;
  /** @brief How many are kept. */
  [[nodiscard]] int size() const noexcept { return static_cast<int>( m_entries.size() ); }

private:
  int m_max{ 0 };
  QList<Entry> m_entries; /**< Oldest first. */
};

#endif // MM_OUTOFSIGHTREDIALS_H
