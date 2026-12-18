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

#ifndef MM_MESSAGERETENTIONCURSOR_H
#define MM_MESSAGERETENTIONCURSOR_H

#include "CoreTypes.h"

#include <limits>

/**
 * @struct MessageRetentionCursor
 * @brief The last message a sweep judged, where its next batch goes on from: chats by id, then each from its oldest message.
 *
 * A message judged and kept is never judged twice by one sweep.
 */
struct MessageRetentionCursor
{
  VNumber chatId{ ID_INVALID };
  qint64 timestamp{ std::numeric_limits<qint64>::min() };
  VNumber messageId{ ID_INVALID };
};

#endif // MM_MESSAGERETENTIONCURSOR_H
