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
#ifndef MM_USERFACTS_H
#define MM_USERFACTS_H

#include "CoreTypes.h"
#include "TrustSource.h"

#include <QByteArray>
#include <QString>

/**
 * @brief What Core judged of one remote user at the end of a turn: the answers of its predicates the interface shows, kept beside the User.
 *
 * Part of CoreStateUsers, one per remote user: judged again when a signal
 * of the turn names that user, every user's on a signal that names none.
 * The interface reads a fact here instead of asking Core, so a row and
 * its tags always come from the same turn. A plain data holder: bare
 * fields, each named after the Core predicate it holds; an unknown user's
 * facts are the defaults.
 */
struct UserFacts
{
  bool effectiveContact{ false };      /**< Core::effectiveRelationship() is Contact. */
  bool addableToGroup{ false };        /**< Core::isAddableToGroup(). */
  bool invitableAsNewContact{ false }; /**< Core::isInvitableAsNewContact(). */
  bool blocked{ false };               /**< Core::isUserBlocked(). */
  bool notResponding{ false };         /**< Core::isUserNotResponding(), whatever the status. */
  bool legacy{ false };                /**< Core::isLegacyPeer(); always false in a build without the bridge. */
  QString legacyVersion;               /**< Core::legacyPeerVersion(). */
  bool legacyPreNative{ false };       /**< Core::isLegacyPeerPreNative(). */
  bool legacyTooOld{ false };          /**< Core::isLegacyPeerTooOld(). */
  VNumber reportedRelayHop{ ID_INVALID }; /**< Core::announcedRelayHopFor(): the hop as userRelayHopChanged() last told it. */
  bool nearby{ false };                /**< Core::isNearby(). */
  bool overBluetooth{ false };         /**< Core::isOverBluetooth(). */
  bool meshReachable{ false };         /**< Core::isMeshReachable(). */
  bool meshOnly{ false };              /**< Core::isReachableOnlyOverMesh(). */
  bool hiddenUntilJudged{ false };     /**< Core::isHiddenUntilJudged(). */
  bool knownOutOfSight{ false };       /**< Core::isUserKnownOutOfSight(). */
  bool profileShared{ false };         /**< Core::canShareProfileWith(). */
  bool relayContact{ false };          /**< Core::isRelayContact(). */
  bool contactByPolicy{ false };       /**< Core::isContactByPolicy(): counted a contact only by the administrator's rule. */
  VNumber linkSuggestion{ ID_INVALID }; /**< Core::linkSuggestionFor(): the Contact this new identity may be. */
  QByteArray pendingE2eKey;            /**< Core::pendingE2eKey(): another key waiting for the person's decision; empty for none. */
  TrustSource pendingE2eKeySource{ TrustSource::OwnIdentity }; /**< Core::pendingE2eKeySource(); meaningless while pendingE2eKey is empty. */

  [[nodiscard]] bool operator==( const UserFacts& other ) const = default;
};

#endif // MM_USERFACTS_H
