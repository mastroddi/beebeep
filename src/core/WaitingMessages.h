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

#ifndef MM_WAITINGMESSAGES_H
#define MM_WAITINGMESSAGES_H

#include "WaitingRecipient.h"

#include <QList>
#include <QMetaType>

/**
 * @brief The own messages of one chat that still wait to be sent, and for whom -- Core::waitingMessagesIn().
 *
 * A message waits while at least one recipient other than us is owed
 * its copy (Pending or Sent); the room of whoever is online now never
 * counts, its copies end within seconds. recipients holds each recipient
 * still owed a copy of any of them once, in the order first met.
 */
struct WaitingMessages
{
  int messageCount{ 0 };
  QList<WaitingRecipient> recipients;
};

Q_DECLARE_METATYPE( WaitingMessages )

#endif // MM_WAITINGMESSAGES_H
