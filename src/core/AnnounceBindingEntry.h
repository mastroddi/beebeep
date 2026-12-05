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


#ifndef MM_ANNOUNCEBINDINGENTRY_H
#define MM_ANNOUNCEBINDINGENTRY_H

#include <QByteArray>
#include <QMetaType>

/**
 * @struct AnnounceBindingEntry
 * @brief One anonymous Announce id an AnnounceBindingPayload ties to its sender.
 *
 * **Proved, not claimed**: ids are public -- anyone on the network hears
 * them -- so a peer listing somebody else's would have their Announces
 * and Bye taken for its own. Each entry carries the id key's signature
 * over the sender's uuid, which only the id's holder can make.
 *
 * **Deliberately a delay, not a time**: when a next id takes over is said
 * in seconds from now, so neither side's clock has a say.
 * **Deliberately bare camelCase fields**: a plain data holder.
 */
struct AnnounceBindingEntry
{
  QByteArray id;                /**< The id: its 32-byte public key. */
  quint32 takesOverInSecs{ 0 }; /**< 0 for an id in use now; otherwise how long before this next one is. */
  QByteArray proof;             /**< The id's own signature over its owner's uuid (AnnounceBindingPayload::proofOf()): nobody binds an id it does not hold. */

  friend bool operator==( const AnnounceBindingEntry&, const AnnounceBindingEntry& ) = default;
};

Q_DECLARE_METATYPE( AnnounceBindingEntry )

#endif // MM_ANNOUNCEBINDINGENTRY_H
