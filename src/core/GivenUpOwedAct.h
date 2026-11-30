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


#ifndef MM_GIVENUPOWEDACT_H
#define MM_GIVENUPOWEDACT_H

#include "CoreTypes.h"

#include <QMetaType>
#include <QUuid>

/**
 * @struct GivenUpOwedAct
 * @brief One recipient no longer owed an act of the local user on one own message: what the waiting term's sweep gave up.
 *
 * The act is the local reaction (or its removal), the message's latest
 * edit, deletion or poll closing, or the local vote on its poll. Its row is already gone
 * from the database (DatabaseInterface::expireOwedActs()); Core drops it
 * from what it still tracks and queues.
 */
struct GivenUpOwedAct
{
  /** @brief Which act: in memory only, never stored. */
  enum class Act
  {
    Reaction, /**< The local reaction or its removal. */
    Change,   /**< An own message's edit, deletion or poll closing. */
    Vote      /**< The local vote on a poll. */
  };

  QUuid messageUuid;
  VNumber recipientId{ ID_INVALID };
  Act act{ Act::Change };
};

Q_DECLARE_METATYPE( GivenUpOwedAct )

#endif // MM_GIVENUPOWEDACT_H
