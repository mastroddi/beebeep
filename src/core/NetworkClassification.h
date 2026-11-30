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

#ifndef MM_NETWORKCLASSIFICATION_H
#define MM_NETWORKCLASSIFICATION_H

#include "NetworkCategory.h"

#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @struct NetworkClassification
 * @brief A network this installation has joined and how it is classified; a decided one is a row of the `networks` table.
 *
 * Plain data holder, same shape as BlockedUser/KnownAddress.
 * **Deliberately keyed by a random rowId, never by networkId**: the whole
 * row is encrypted at rest (the list of gateways and network names joined
 * is a location history), and a gateway MAC hashed into a key would be
 * cheap to brute-force -- the table is small and loaded whole, so lookup by
 * networkId happens in memory.
 */
struct NetworkClassification
{
  QUuid rowId;                  /**< Random primary key, minted when the network is first seen. */
  QString networkId;            /**< JoinedNetwork::networkId this row classifies. */
  QString name;                 /**< Latest JoinedNetwork::name seen for it. */
  NetworkCategory category = NetworkCategory::Unclassified;
  bool decidedBySystem = false; /**< True while category is the operating system's answer (Windows' Private or domain network), taken to spare a question and followed until the person decides: then false, and the person's answer wins. */
  bool decidedByRule = false;   /**< True while the network's addresses are all link-local (no router): Public by rule, never asked, never set by the person and never written to the database -- the rule decides again at each refresh. */
  QDateTime firstSeen;
  QDateTime lastSeen;           /**< Updated each time the network is joined again, not on every refresh. */

  bool operator==( const NetworkClassification& ) const = default;
};

Q_DECLARE_METATYPE( NetworkClassification )

#endif // MM_NETWORKCLASSIFICATION_H
