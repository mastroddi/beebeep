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



#ifndef MM_COMMANDREPLYCODE_H
#define MM_COMMANDREPLYCODE_H

#include <QtGlobal>

/**
 * @brief The `code` of a refused command on a JSON command surface, beside its `error` text.
 *
 * **The one table of the codes**: CommandReplyCodeWords gives each its
 * word, and a reply takes this enum, never a string -- so a call site
 * cannot invent a code `help` does not list. A group command's refusal
 * carries Core's own reason instead (GroupRefusal, its word the code), and
 * `help` lists both tables. The text may be reworded, the word never
 * changes. Never serialized as a number, so the values carry no
 * compatibility promise; NumCommandReplyCodes bounds a walk.
 */
enum class CommandReplyCode : quint8
{
  NotAuthenticated,         /**< Anything but `auth` before a successful one. */
  InvalidPassword,          /**< `auth` with a password no role has. */
  NoPasswordConfigured,     /**< `auth` where the console has no password at all. */
  MalformedJson,            /**< A line that is not a JSON object. */
  UnknownCommand,           /**< A command not registered, or above the connection's scope for `help`. */
  MissingField,             /**< A required argument absent (the text names it). */
  ScopeTooLow,              /**< A command, or an argument, above the connection's scope. */
  PathNotAllowed,           /**< A path outside the console's file root. */
  UnknownEvent,             /**< `subscribe events=[...]` naming an event the connection cannot hear. */
  InvalidType,              /**< An argument of the wrong JSON type: a number for a string, a bool for an id. */
  InvalidValue,             /**< An argument of the right type outside its bounds: an enum, a range, a length, a format. */
  DefaultChatTooManyPeople, /**< `send_message` to the room of whoever is online now over its cap. */
  DefaultChatTooLong,       /**< `send_message` to the room over the bytes it may hold now (Core::maxDefaultChatTextBytes()). */
  DefaultChatTooFast,       /**< `send_message` to the room faster than its pace. */
  DefaultChatNobodyOnline,  /**< `send_message` to the room with nobody in it to receive the message. */
  DefaultChatTextOnly,      /**< `send_message` of code to the room, which takes plain text only. */
  NetworkNotStarted,        /**< `connect_to_address` before the network services are up. */
  NoWindow,                 /**< A `gui_*` command where this start has no window: the relay, `--no-gui`. */
  DebugBuildOnly,           /**< A command a released build keeps but refuses: hiding the console's own warnings, noting a Bluetooth hearing. */
  ConnectionTestRunning,    /**< `test_connection` while another connection test runs: one at a time. */
  InterfaceNotAnswering,    /**< A `gui_*` command the window did not answer within the console's GUI timeout. */
  UserNotFound,             /**< A user id no user has; the group refusals' own word. */
  LocalUser,                /**< The local user's own id where another user is needed; the group refusals' own word. */
  PublicAnnouncementsLocked, /**< `set` of a people-nearby switch the administrator's rc holds. */
  SecureDeleteLocked,        /**< `set alwaysDeleteSecurely` while the administrator's rc holds it. */
  AutoAcceptKeyChangesLocked, /**< `set autoAcceptKeyChanges` while the administrator's rc makes every changed key wait. */
  VoiceMessagesLocked,        /**< `set_preferences acceptsVoiceMessages` while the administrator's rc holds it. */
  DefaultChatReceiveOnly,     /**< `send_message` to the room while the administrator's rc lets this installation only receive there. */
  DisplayNameLocked,          /**< `set_profile` of another displayName while the administrator's rc sets it. */
  OfficeLocked,               /**< `set_office` while the administrator's rc locks Office on, in every build. */
  DefaultChat,                /**< `remove_from_list` of the default chat (BEEP), not a person. */
  AlreadyHidden,              /**< `remove_from_list` of a person hidden already, shown again only when they come back. */
  UserOnline,                 /**< `remove_from_list` of a person online now, who would be back within seconds. */
  KeepMessagesLocked,         /**< `set_keep_messages`, for every chat or for one, while the administrator's rc holds the rule. */
  Blocked,                    /**< A blocked person where one is refused; the group refusals' own word. */
  BluetoothUseLocked,         /**< `set useBluetooth` while the administrator's rc, or this system, turns Bluetooth off. */
  NumCommandReplyCodes
};

#endif // MM_COMMANDREPLYCODE_H
