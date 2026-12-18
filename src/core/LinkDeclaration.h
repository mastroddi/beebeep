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

#ifndef MM_LINKDECLARATION_H
#define MM_LINKDECLARATION_H

#include "NodeClass.h"

#include <QByteArray>
#include <QList>

/**
 * @struct LinkDeclaration
 * @brief What a peer's SightDeclaration said, kept as it came: its node class and its tokens, opaque until judged.
 *
 * The tokens are bound to the pair and to both E2E keys (CircleLinkToken):
 * judged only by us, against our circles of the moment, with the key the
 * peer had when it declared.
 */
struct LinkDeclaration
{
  QByteArray salt;                            /**< What its tokens were made under. */
  QList<QByteArray> tokens;                   /**< At most CircleLinkToken::c_count, as read. */
  NodeClass nodeClass{ NodeClass::Standard }; /**< Its own claim. */
};

#endif // MM_LINKDECLARATION_H
