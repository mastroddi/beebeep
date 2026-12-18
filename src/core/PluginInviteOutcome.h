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


#ifndef MM_PLUGININVITEOUTCOME_H
#define MM_PLUGININVITEOUTCOME_H

#include "PluginInviteCandidate.h"

#include <QList>
#include <QMetaType>
#include <QUuid>

/**
 * @struct PluginInviteOutcome
 * @brief What PluginHost::startInviting() and replaceParticipant() did: the session, who was invited, who got the invitation as a missed one, who was refused and why.
 *
 * A null sessionId means nothing was created: nobody could be invited, the
 * plugin or the mode is unknown, the count is outside the mode's players,
 * or a live session is already active here.
 */
struct PluginInviteOutcome
{
  QUuid sessionId;
  QList<QUuid> invited;
  QList<QUuid> sentAsMissed; /**< A mode that rings, contacts not reachable now: the invitation went all the same, their seat closed at once as Unavailable. */
  QList<PluginInviteCandidate> refused;
  QList<QUuid> addedAsContacts; /**< Made contacts by hand just before, to be invited (Core::addContactsToGoOn()): the toast's names. */

  [[nodiscard]] bool isValid() const noexcept { return !sessionId.isNull(); }
};

Q_DECLARE_METATYPE( PluginInviteOutcome )

#endif // MM_PLUGININVITEOUTCOME_H
