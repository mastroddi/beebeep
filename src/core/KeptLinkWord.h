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

#ifndef MM_KEPTLINKWORD_H
#define MM_KEPTLINKWORD_H

#include "LinkDeclaration.h"

#include <QByteArray>
#include <QList>
#include <QtGlobal>

/**
 * @struct KeptLinkWord
 * @brief What a peer's last link declared, kept once the link is gone: the latest word about its circles until a newer one comes.
 *
 * **The latest word decides, and a link's word outlives the link**: an
 * Announce heard before the link's declaration was overruled by it, and
 * stays overruled when the link closes -- otherwise a peer we closed for
 * sight would read as in sight again on an Announce it has since
 * contradicted, and every peer list naming it would dial it, to be closed
 * again. What outranks the kept word: an Announce heard after it, or a far
 * list (a hop's copy of the peer's own list) **not seen since it** -- the
 * same list again, from any hop, is not news -- and **only to say in
 * sight**: a far list is not signed, so one that says out never outvotes
 * what the link proved. Judged again when our circles
 * change, from the declaration kept here; dropped when another key is
 * confirmed the peer's, or with its row.
 */
struct KeptLinkWord
{
  /** @brief How many distinct far lists are remembered as seen: a hop either carries the peer's current list or one it held before. */
  static constexpr int c_maxFarListsSeen = 4;

  QByteArray key;                   /**< The E2E key that declared it: what its tokens are bound to. A new key not confirmed yet leaves it here. */
  LinkDeclaration declaration;      /**< What the link declared, to judge again against our circles. */
  bool inSight{ false };            /**< Its verdict against our circles of the moment. */
  qint64 arrival{ 0 };              /**< Its arrival number, the counter Announces share (Core::m_sightDeclarationsArrived). */
  QList<QByteArray> farListsSeen;   /**< The far lists noted since the verdict last changed, as their joined tokens; at most c_maxFarListsSeen, oldest out. */
  qint64 farArrival{ 0 };           /**< The arrival number of the latest far list not seen before, when it is in sight; 0: none since the word, or it is out of sight and the word stands. */
};

#endif // MM_KEPTLINKWORD_H
