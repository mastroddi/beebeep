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


#ifndef MM_SMARTPLUGININVITEPOLICY_H
#define MM_SMARTPLUGININVITEPOLICY_H

#include "PluginMode.h"
#include "PluginParticipantPath.h"

#include <QString>

/**
 * @class SmartPluginInvitePolicy
 * @brief Decides whether one contact can be invited to one plugin mode, and if not why.
 *
 * The one place the participant picker's rule lives: the call sites --
 * PluginHost::invitableUsers(), startInviting(), the console, the UI's
 * picker -- state facts and never repeat the order below. It decides
 * and never acts.
 *
 * **Deliberately a fixed order of reasons**, the first that holds
 * wins, so the picker shows one line per contact: blocked, not a
 * Contact, a 5.x peer of the legacy bridge (plugins exist from 6.0.0
 * on -- its own line, "uses BeeBEEP 5.x", so that a list of mixed
 * contacts says why), this side already in a live session (for a live
 * mode), the plugin known to be missing, offline (for a live mode),
 * the path too weak for the mode; then the pending-invites cap of this
 * side for the plugin; else invitable -- with the hint that the
 * capability is **unknown** when this side never received the
 * contact's preferences directly (a peer met only through a relay
 * never sends them): invited anyway, answered Unavailable by its
 * BeeBEEP if it has no plugin -- compatibility is the receiver's job,
 * as for any peer of unknown version.
 *
 * **A mode that rings is the pager's**: offline, the contact is not
 * refused but SendAsMissed -- the invitation goes all the same as the chat
 * message it is, and lands as a missed call when the contact is back.
 * **So is a 5.x contact for a mode that rings**, online or not: it has no
 * plugins, and the legacy bridge turns the missed attempt into a line of
 * text in its chat; any other mode is LegacyPeer.
 */
class SmartPluginInvitePolicy
{
public:
  /** @brief The picker's line for one contact. Local, never on the wire; named for the console by verdictName(). */
  enum class Verdict : quint8
  {
    Invitable = 0,                  /**< Has the plugin, reachable as the mode needs. */
    InvitableCapabilityUnknown = 1, /**< Invitable, but this side does not know whether the contact has the plugin. */
    NoCapability = 2,               /**< The contact announced its plugins and this one is not among them. */
    ContactToVerify = 3,            /**< Not a contact, and made one by hand would not count yet (Core::wouldCountAsContact()): a 5.x peer without a network password, a link that proves no key. Greyed, saying so. */
    Blocked = 4,
    InLiveSession = 5,              /**< A live session of this plugin is active on this side: one per plugin at a time. */
    Offline = 6,                    /**< A live mode needs the contact online now. */
    PathTooWeak = 7,                /**< Reached over a path weaker than PluginMode::requiredPath. */
    TooManyPending = 8,             /**< This side already has `[Plugins] maxPendingInvitesPerPlugin` invites pending for this plugin: nobody else until one is answered. */
    LegacyPeer = 9,                 /**< The contact runs BeeBEEP 5.x, on the legacy bridge: plugins exist from 6.0.0 on (a mode that rings is SendAsMissed instead). */
    SendAsMissed = 10,              /**< A mode that rings, to a contact not reachable now: no invitation but a missed attempt (PluginMissedAttempt) is sent, delivered when the contact comes back, where it can never ring; this side's record ends at once, Unavailable. */
    NotOfferedHere = 11,            /**< The mode is joined here only when invited (PluginMode::offeredHere false): this side never invites to it, whoever the contact. */
    KeyChangeUnconfirmed = 12,      /**< The contact's security key was replaced and the person has not confirmed it (User::isE2eKeyChangeUnconfirmed()): whoever holds it gets no call, no screen, no game. */
    NumVerdicts
  };

  /** @brief What the caller knows about one contact and about this side; the policy never looks anything up. */
  struct Facts
  {
    bool isBlocked{ false };
    bool keyChangeUnconfirmed{ false }; /**< User::isE2eKeyChangeUnconfirmed(): the contact's new key is not confirmed yet. */
    bool isContact{ false };
    bool becomesContact{ false };       /**< Not a contact, and one made by hand would count at once: the picker's "add and go on". The host's own sending never sets it -- nothing reaches a non-contact before the add. */
    bool isLegacy{ false };             /**< A 5.x peer of the legacy bridge (Core::isLegacyPeer()), online or not. */
    bool capabilitiesKnown{ false };    /**< This side received the contact's preferences directly at least once. */
    bool hasPlugin{ false };            /**< The plugin's id is in the contact's announced capabilities. */
    bool online{ false };               /**< User::status() == Online. */
    PluginParticipantPath::Kind pathKind{ PluginParticipantPath::Kind::None };
    bool localLiveSessionActive{ false }; /**< A live session of this plugin is Active on this side (PluginHost::hasActiveLiveSession()). */
    int pendingInvitesForPlugin{ 0 };   /**< How many invites this side has pending for the plugin, every session counted. */
    int maxPendingInvitesPerPlugin{ 0 }; /**< `[Plugins] maxPendingInvitesPerPlugin`; 0 or less means no cap. */
    bool missedInvitationWaiting{ false }; /**< An invitation of this plugin already waits for the contact as a missed one: one is enough until it connects. */
  };

  /** @brief The verdict for one contact and one mode, in the class comment's order. */
  [[nodiscard]] static Verdict verdict( const PluginMode& mode, const Facts& facts ) noexcept;

  /** @brief True for the two verdicts an invite may follow. */
  [[nodiscard]] static bool isInvitable( Verdict verdict ) noexcept;

  /** @brief True when a missed attempt goes in the invitation's place, to be read later (SendAsMissed). */
  [[nodiscard]] static bool isSentAsMissed( Verdict verdict ) noexcept;

  /** @brief True when the mode's pace wants everybody at the table now (LiveTurnBased, RealTime). */
  [[nodiscard]] static bool isLiveMode( const PluginMode& mode ) noexcept;

  /**
   * @brief True for a mode for one person (maxPlayers 1): a game played alone, never on the wire.
   *
   * **Deliberately no manifest field of its own**: the player count already
   * says it. Such a session invites nobody, sends nothing, lives in no chat
   * and is not "a live session" for the one-per-plugin rule, which is about
   * people at a table (a game played alone never stops a game with others).
   */
  [[nodiscard]] static bool isSoloMode( const PluginMode& mode ) noexcept;

  /** @brief True when path_kind is at least as strong as the mode requires; Kind::None passes only for a correspondence mode (nothing reaches the contact now, but nothing has to). */
  [[nodiscard]] static bool pathIsStrongEnough( const PluginMode& mode, PluginParticipantPath::Kind path_kind ) noexcept;

  /** @brief A stable lower-case name for verdict, for the console ("invitable", "capabilityUnknown", "noCapability", ...). */
  [[nodiscard]] static QString verdictName( Verdict verdict );
};

#endif // MM_SMARTPLUGININVITEPOLICY_H
