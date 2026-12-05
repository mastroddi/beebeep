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


#ifndef MM_OWNANNOUNCESCOPE_H
#define MM_OWNANNOUNCESCOPE_H

#include <QByteArray>
#include <QList>
#include <QMetaType>
#include <QString>

/**
 * @struct OwnAnnounceScope
 * @brief One scope of this node's Announces -- a joined network's interface, or the unicast runs -- and its ids, as Core tells them on a link.
 *
 * The network thread makes and rotates the ids (SmartAnnounceIdSchedule)
 * and hands Core the public halves whenever they change
 * (PresenceAnnouncer::ownIdsChanged()); Core puts them in the
 * AnnounceBindingPayload it sends each linked peer, all of them to a
 * contact, only the current id of the link's own scope to anybody else.
 *
 * **Deliberately bare camelCase fields**: a plain data holder.
 */
struct OwnAnnounceScope
{
  QString scope;                  /**< "if:<index>:<network id>", or SmartAnnounceIdSchedule::unicastScope(). */
  int interfaceIndex{ 0 };        /**< The local interface of an "if:" scope; 0 for the unicast one. */
  QByteArray currentId;           /**< The id announced now. */
  QByteArray currentProof;        /**< currentId's proof that it is ours (AnnounceBindingPayload::proofOf()). */
  QByteArray nextId;              /**< The id that takes over at the rotation. */
  QByteArray nextProof;           /**< nextId's proof. */
  quint32 nextTakesOverInSecs{ 0 }; /**< In how many seconds from when it was told (ownIdsChanged()); Core counts them from when it got it. */

  bool operator==( const OwnAnnounceScope& ) const = default;
};

Q_DECLARE_METATYPE( OwnAnnounceScope )

#endif // MM_OWNANNOUNCESCOPE_H
