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

#ifndef MM_PEERWARNONCE_H
#define MM_PEERWARNONCE_H

#include "CoreTypes.h"
#include "Message.h"

#include <QHash>

/**
 * @class PeerWarnOnce
 * @brief Which (peer, Message::Type) pairs a warning was already given for in this run.
 *
 * A peer decides how often it sends a bad payload, so a warning for each
 * one would let it fill the log; the first per (peer, type) is a warning,
 * the rest are debug lines. **Deliberately per type, not per peer**: one
 * malformed kind does not hide that the same peer later breaks another.
 * A bit per type in one word per peer, kept for the run: a few bytes for
 * every peer met, never forgotten, so a link that comes and goes does not
 * buy another warning. **Deliberately one shared bit for any value outside
 * [0, NumMessageTypes)** (Undefined, or a value no enum entry names): such
 * values never shift past the word, and they warn once together.
 */
class PeerWarnOnce
{
public:
  /** @brief True the first time for peer_id and type in this run, false every time after. */
  [[nodiscard]] bool first( VNumber peer_id, Message::Type type );

private:
  QHash<VNumber, quint64> m_warned;
};

#endif // MM_PEERWARNONCE_H
