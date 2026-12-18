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

#ifndef MM_SMARTKEYCHANGEHOLD_H
#define MM_SMARTKEYCHANGEHOLD_H

#include "Message.h"

/**
 * @brief Which messages wait for a user whose E2E key was replaced and not yet confirmed (User::isE2eKeyChangeUnconfirmed()).
 *
 * The new key may belong to someone who guessed the uuid. **The rule:
 * towards an unconfirmed key nothing the person wrote, set or did leaves
 * until they confirm; what any linked peer gets still does.** So **what the person
 * wrote** waits until they confirm: chat messages (texts, attachments'
 * offers, voice notes, polls, group and plugin invitations), their edits
 * and deletions for everyone, poll votes and closings, reactions, and the
 * file requests that would start a download. **What the person's groups
 * and photos are waits too**: a group snapshot names every member and
 * carries their identity cards, and the digest and the request that lead
 * to one say which groups there are, so the whole resync waits, our
 * answers to its GroupRequest included. **What the contact was shown
 * waits as well**: our profile, and when we read what it
 * wrote. All of it is queued, and leaves at the confirmation in the
 * order it was queued; a newer profile replaces the one still
 * waiting, and "all read" in a chat replaces that chat's earlier reads
 * (supersedes()). **Typing is dropped** (drops()): shown at the
 * confirmation it would be false; so is the presence status, told fresh
 * at the confirmation instead. **What any linked peer gets leaves**:
 * receipts, the read request, the identity and profile requests and the
 * identity exchange that lets the person verify, our preferences (the
 * link needs them), the identity cards (the ones the gossip already
 * names to that peer, as to anyone linked, and our own, which it seals
 * to us with), our photo and every transport frame. **What is written
 * to everyone leaves too** (isForEveryone()): a message of the room of
 * all the people reachable now, its edits, deletions and reactions, go
 * to any stranger on the network, so holding them from a colleague
 * still to confirm protected nobody. A plugin session's traffic and
 * a live channel's frames wait too: a game's moves can wait, and a call
 * or a screen share is refused and ended in PluginHost besides.
 *
 * **Deliberately no default** in holds(): every Message::Type is listed,
 * so a type added later is a build warning until someone decides, and
 * whatever is not listed as passing is held.
 *
 * **In a group the hold is one member's**: the outbox queues a copy per
 * recipient, so the others' copies leave and only that member's waits.
 */
class SmartKeyChangeHold
{
public:
  /** @brief Whether a reaction waits with the messages: it carries what the person chose to say. */
  static constexpr bool c_holdsReactions = true;

  /** @brief Whether a message of type waits for an unconfirmed key change. */
  [[nodiscard]] static bool holds( Message::Type type ) noexcept;

  /**
   * @brief Whether message is written to everyone: a message of the room named by room_uuid, its edit, its deletion or a reaction to it.
   *
   * Such a message leaves though holds() holds its type. **Fails closed**:
   * bytes that cannot be read, another chat's uuid, none, or a null
   * room_uuid are not the room's.
   */
  [[nodiscard]] static bool isForEveryone( const Message& message, const QUuid& room_uuid );

  /** @brief Whether a held message of type is dropped instead of queued: what is false once late (typing). */
  [[nodiscard]] static bool drops( Message::Type type ) noexcept;

  /**
   * @brief Whether newer, held, makes queued pointless: the same state told again.
   *
   * Our profile replaces the one still waiting (a person editing
   * the profile ten times queues one); "all read" in a chat replaces that
   * chat's earlier reads. A read naming messages replaces nothing: each
   * names others.
   */
  [[nodiscard]] static bool supersedes( const Message& newer, const Message& queued );
};

#endif // MM_SMARTKEYCHANGEHOLD_H
