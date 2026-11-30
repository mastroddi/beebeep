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

#ifndef MM_LOCALANNOUNCE_H
#define MM_LOCALANNOUNCE_H

#include "CircleList.h"
#include "NodeClass.h"

#include <QDateTime>
#include <QMetaType>
#include <QString>

/**
 * @struct LocalAnnounce
 * @brief What of the local profile, the local circles and the node's class this node's Announce carries.
 *
 * Kept by Core, handed to the network thread by value (Core::localAnnounceChanged())
 * whenever one of them changes, which sends an immediate Announce there.
 */
struct LocalAnnounce
{
  QString displayName;
  QDateTime profileVersion; /**< UserProfile::lastModified(). */
  QDateTime avatarVersion;  /**< UserAvatar::lastModified(). */
  CircleList circles;       /**< Core::circles(). */
  NodeClass nodeClass{ NodeClass::Standard }; /**< Core::localNodeClass(). */

  friend bool operator==( const LocalAnnounce&, const LocalAnnounce& ) = default;
};

Q_DECLARE_METATYPE( LocalAnnounce )

#endif // MM_LOCALANNOUNCE_H
