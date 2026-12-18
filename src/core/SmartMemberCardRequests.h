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

#ifndef MM_SMARTMEMBERCARDREQUESTS_H
#define MM_SMARTMEMBERCARDREQUESTS_H

#include "CoreTypes.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QUuid>

/**
 * @class SmartMemberCardRequests
 * @brief Decides whom to ask for the identity card of a group member nobody has sent us.
 *
 * **In the order given**: the caller puts the admins first, whoever signed
 * the members before the others, then the members. One person at a time for
 * each card; the next only when asked again, once the last had their time.
 * **Nobody twice for the same card** while BeeBEEP runs: who did not have it
 * is not asked at every turn, for ever.
 *
 * It knows no network: who is there to be asked, and which cards are still
 * awaited, are the caller's to say.
 */
class SmartMemberCardRequests
{
public:
  /**
   * @brief Whom to ask now for each of missing, at most most_for_each cards a person; what it returns counts as asked.
   * @param missing The members whose card is neither held nor awaited.
   * @param sources Who can be asked now, the first choice first.
   * @param most_for_each How many cards may be asked of one person at once.
   */
  [[nodiscard]] QHash<VNumber, QList<QUuid>> next( const QList<QUuid>& missing, const QList<VNumber>& sources, qsizetype most_for_each );

  /** @brief user_uuid's card has come, or it is no longer looked for: whom it was asked of is forgotten. */
  inline void forget( const QUuid& user_uuid );

private:
  QHash<QUuid, QSet<VNumber>> m_askedOf; ///< By the member whose card it is.
};

inline void SmartMemberCardRequests::forget( const QUuid& user_uuid ) { m_askedOf.remove( user_uuid ); }

#endif // MM_SMARTMEMBERCARDREQUESTS_H
