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


#ifndef MM_PLUGINMODE_H
#define MM_PLUGINMODE_H

#include "PluginSessionOption.h"

#include <QList>
#include <QMetaType>
#include <QString>

/**
 * @brief One way a plugin can be played or used: its pace, its player count, the path it needs, whether a session is persisted and whether it wants the live channel.
 *
 * Pace belongs to the session, not to the plugin -- chess is blitz as
 * much as correspondence -- so a plugin with more than one way of being
 * played declares one of these per way, and the invite names the mode.
 * A plain data holder: bare fields.
 */
struct PluginMode
{
  /** @brief How fast a move is due, which decides almost everything else. Explicit values: written by manifests. */
  enum class Pace : quint8
  {
    Correspondence = 0, /**< A move may come after days: the peers need not be online together, a lost message must never happen. */
    LiveTurnBased = 1,  /**< A play within 10-20 s: everybody at the table for the whole game. */
    RealTime = 2,       /**< Tens of milliseconds: continuous traffic, a lost message superseded by the next. */
    NumPaces            /**< Sentinel one past the last real pace -- range check only. */
  };

  /** @brief The weakest path a mode still works on: a participant reached only over a weaker one is not invitable. Explicit values: written by manifests. */
  enum class PathClass : quint8
  {
    Direct = 0,    /**< Needs a direct link: a relay hop or Bluetooth is too weak. */
    Relay = 1,     /**< A TCP relay hop is fine; Bluetooth is too weak. */
    Bluetooth = 2, /**< Works on anything, one Bluetooth hop included. */
    NumPathClasses /**< Sentinel one past the last real class -- range check only. */
  };

  QString id;                     /**< Stable within the plugin, what the invite carries (PluginSessionControlPayload::modeId()). */
  QString name;                   /**< What the user reads ("Correspondence", "Blitz"). */
  Pace pace{ Pace::Correspondence };
  int minPlayers{ 2 };            /**< The inviter included. */
  int maxPlayers{ 2 };
  PathClass requiredPath{ PathClass::Bluetooth };
  bool persistent{ false };       /**< A session survives a restart (chess yes; a call, a screen share, Tetris never touch the database). */
  bool resumable{ false };        /**< A guest that lost a running session (its page or its device ended) is offered to continue it by the host, who holds the whole state: the session waits for it `[Plugins] miniAppResumeSecs` and its page hands the seat back (the card games). Never with persistent or for one player (a manifest saying so is refused); ignored, with one warning at registration, on a mode that rings or needs the live channel: a call goes on by calling again. */
  bool needsLiveChannel{ false }; /**< The host opens a LiveChannel for the session and carries its keys in the invite and accept. */
  bool rings{ false };            /**< The invitation is an incoming call: shown above every screen with a repeating ring until answered, declined, cancelled or expired (`[Plugins] ringingInviteExpirySecs`); to a contact not reachable now a missed attempt goes instead (PluginMissedAttempt) and the session ends at once for the inviter, and a ring never taken leaves the invitee's host's own missed attempt. Generic: the host never knows a call from any other mode that rings. */
  bool headerAction{ false };     /**< The conversation's header offers a button that starts this mode with the chat's contact, where the chat's seats fit the mode and the contact has the plugin. */
  bool inChatMenu{ false };       /**< A mode for one that makes something for a chat (a drawing): the composer's "+" lists the plugin, by its name and icon, and opens this mode knowing that chat. A bundle's alone; ignored on a mode with others, which has its own place in a chat. */
  QString iconName;               /**< The theme icon of the header's button ("phone"); empty: the plugin's own icon. */
  bool needsMicrophone{ false };  /**< The interface asks the microphone permission before the invitation is sent (the inviter) and before Answer (the invitee); refused, nothing is sent / the answer is Decline. The plugin itself never asks. */
  bool offeredHere{ true };       /**< False: this build only joins the mode when invited and never offers it (SmartPluginInvitePolicy::Verdict::NotOfferedHere) -- the screen share's phone build, which can watch a screen but has none to share. */
  bool capturesScreen{ false };   /**< The inviter's side captures its own screen for the whole session, the invitees only receive it: BeeBEEP confirms before the invitation leaves, keeps "You are sharing your screen" visible with its Stop while the session runs, and `[Plugins] AllowScreenCapture=false` in the rc removes the mode (PluginPolicy). Generic: the host never knows what the plugin does with the screen. */
  bool relayAllowed{ true };      /**< False: a path through a relay is too weak however low requiredPath is -- a call talks over Bluetooth one hop but its continuous voice never goes through another user's device (SmartPluginInvitePolicy::Verdict::PathTooWeak). */
  QList<PluginSessionOption> sessionOptions; /**< The switches BeeBEEP's bar offers while a session of this mode runs here (the sharing bar, for a mode that captures the screen, on the side that shares): off at every start, passed to PluginSessionInterface::setSessionOption(). */

  [[nodiscard]] bool operator==( const PluginMode& other ) const = default;
};

Q_DECLARE_METATYPE( PluginMode )

#endif // MM_PLUGINMODE_H
