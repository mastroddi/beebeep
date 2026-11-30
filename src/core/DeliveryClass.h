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


#ifndef MM_DELIVERYCLASS_H
#define MM_DELIVERYCLASS_H

#include <QtGlobal>

/**
 * @brief How hard BeeBEEP tries to deliver one PluginData, chosen by the plugin per message.
 *
 * The three paces of a session want three different things from the
 * transport, and one explicit enum says which -- in place of a
 * time-to-live number whose special values (none, zero, N) would have
 * carried the same three meanings less readably. Serialized as a quint8
 * in PluginDataPayload, so explicit values, append-only, with the
 * NumDeliveryClasses sentinel for range checks; the payload itself
 * keeps an unknown value as-is and the reader refuses it.
 */
enum class DeliveryClass : quint8
{
  Durable = 0,       /**< The chess move: the persisted pending path a ChatMessage takes -- survives a restart, delivered whenever the peer is back. */
  Fresh = 1,         /**< The Tetris board: sent once now or not at all (SmartOutbox::Kind::Fresh), like a TypingIndicator. */
  Bounded = 2,       /**< The played card: retried until PluginDataPayload::deadlineMsecs() has passed, then reported through PluginSessionInterface::onDeliveryFailed(). */
  NumDeliveryClasses /**< Sentinel one past the last real class -- range check only, never sent. */
};

#endif // MM_DELIVERYCLASS_H
