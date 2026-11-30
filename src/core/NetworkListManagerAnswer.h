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

#ifndef MM_NETWORKLISTMANAGERANSWER_H
#define MM_NETWORKLISTMANAGERANSWER_H

#include "NetworkCategory.h"

#include <QDateTime>
#include <QString>
#include <QUuid>

/**
 * @struct NetworkListManagerAnswer
 * @brief What Windows' Network List Manager says about the network one connected adapter is on, as LocalNetworkProbe_win.cpp reads it.
 *
 * Plain data holder, **deliberately portable**: NetworkListManagerRules
 * turns it into a JoinedNetwork on any platform, so the rules are
 * unit-tested everywhere from captured answers while only the COM calls
 * stay Windows-only.
 */
struct NetworkListManagerAnswer
{
  QUuid networkId;                                          /**< INetwork::GetNetworkId(); null if NLM gave none. */
  QString name;                                             /**< INetwork::GetName(), localized by Windows. */
  NetworkCategory category = NetworkCategory::Unclassified; /**< INetwork::GetCategory(), mapped: domain-authenticated counts as Private. */
  QDateTime createdStamp;                                   /**< When NLM created the network (INetwork::GetTimeCreatedAndConnected()), its FILETIME's fields as written, **never converted**: a wall-clock reading in local time as measured (see NetworkListManagerRules::isBeingIdentified()), kept with a UTC spec for arithmetic only; invalid if NLM gave none. */
};

#endif // MM_NETWORKLISTMANAGERANSWER_H
