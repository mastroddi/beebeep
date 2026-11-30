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

#ifndef MM_WAITINGLINE_H
#define MM_WAITINGLINE_H

#include "CoreTypes.h"
#include "WaitingReason.h"

#include <QDateTime>
#include <QList>

/** @brief What a chat's line above the composer says about its own messages waiting -- SmartWaitingLine::summarize()'s answer. */
struct WaitingLine
{
  int messageCount{ 0 };
  WaitingReason reason{ WaitingReason::Leaving }; /**< Leaving: nothing to say, the messages are on their way. */
  QList<VNumber> namedIds;                        /**< The recipients the line names, at most SmartWaitingLine::c_namedRecipientsMax, oldest message's first. */
  int othersCount{ 0 };                           /**< The recipients waited for beyond the named ones ("and 3 others"). */
  QDateTime offlineSince;                         /**< One offline recipient's last connection; invalid otherwise. */

  /** @brief True when there is a line to show at all. */
  [[nodiscard]] bool isShown() const noexcept { return messageCount > 0 && reason != WaitingReason::Leaving; }
};

#endif // MM_WAITINGLINE_H
