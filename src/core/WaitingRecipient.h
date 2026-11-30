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

#ifndef MM_WAITINGRECIPIENT_H
#define MM_WAITINGRECIPIENT_H

#include "CoreTypes.h"
#include "WaitingReason.h"

#include <QDateTime>

/** @brief One recipient an own message still waits for, and why -- a row of WaitingMessages. */
struct WaitingRecipient
{
  VNumber userId{ ID_INVALID };
  WaitingReason reason{ WaitingReason::Leaving };
  QDateTime offlineSince; /**< User::lastConnection() for WaitingReason::Offline; invalid when never connected or not offline. */
};

#endif // MM_WAITINGRECIPIENT_H
