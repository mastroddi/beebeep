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

#ifndef MM_COREPUBLICATION_H
#define MM_COREPUBLICATION_H

#include "CoreState.h"

#include <QList>

#include <functional>
#include <memory>

/**
 * @struct CorePublication
 * @brief One turn of Core, as CorePublisher hands it over: the state at its end, and the turn's signals and answers to replay after it.
 *
 * **Deliberately bare camelCase fields**: a plain carrier, filled once by
 * CorePublisher and read once by CoreClient.
 */
struct CorePublication
{
  quint64 sequence{ 0 };                    /**< 1 for the first publication, one more for each. */
  std::shared_ptr<const CoreState> state;   /**< Never null: the turn's state, or the previous one when no domain changed. */
  QList<std::function<void()>> replays;     /**< The turn's signals (re-emitted on the client) and answers (continuations), in the order Core produced them. */
  bool picture{ false };                    /**< The end of a hold: the newest state, after turns the client never saw; replays holds only what the hold kept. */
};

#endif // MM_COREPUBLICATION_H
