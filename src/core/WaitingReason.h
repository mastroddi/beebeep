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

#ifndef MM_WAITINGREASON_H
#define MM_WAITINGREASON_H

#include <QMetaType>
#include <QtGlobal>

/**
 * @brief Why an own message still waits for one recipient, as the person who wrote it understands it -- SmartWaitingReason::judge()'s answer.
 *
 * The values are compared across a version boundary by the console's
 * words, so they are explicit and only ever appended.
 */
enum class WaitingReason : quint8
{
  Leaving = 0,     /**< The recipient is reachable now (online, or through a relay): the copy is on its way. */
  Offline = 1,     /**< The recipient is offline -- since User::lastConnection(). */
  OutOfSight = 2,  /**< The recipient is known to share no circle with us now: the copy leaves if the two are ever in sight again. */
  NetworkDown = 3, /**< Our own side: no usable network, the network not started, or nobody answering on it. */
  KeyChangeUnconfirmed = 4, /**< The recipient's security key changed and the person has not confirmed it: the copy waits for them, not for the network (User::isE2eKeyChangeUnconfirmed()). */
  NumWaitingReasons
};

Q_DECLARE_METATYPE( WaitingReason )

#endif // MM_WAITINGREASON_H
