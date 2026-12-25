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

.pragma library
.import QtQml as QtQml

// A presence status in words, decided in one place for every row and
// header that shows it: the contacts list, the chats list, the chat's
// header and the line above its composer, the You tab. The key is
// ShownPresence's (UserListModel's and ChatListModel's "presence" role):
// "" for Available, which shows nothing.

/** The status's word: "Busy", "In a call", "Away", "Other status"; "" for Available. */
function word( key )
{
  if( key === "busy" )
    //: A contact's presence status, set by the person: do not disturb now.
    return qsTr( "Busy" )
  if( key === "inCall" )
    //: A contact's presence status while one of BeeBEEP's calls is on.
    return qsTr( "In a call" )
  if( key === "away" )
    //: A contact's presence status, set by BeeBEEP: nobody has used their computer for a while, or its screen is locked.
    return qsTr( "Away" )
  if( key === "other" )
    //: A contact's presence status that a newer BeeBEEP sent and this one cannot name.
    return qsTr( "Other status" )
  return ""
}

/** A person's picture is grey: neither online nor reached through somebody (relay_name, "" for nobody). The one rule for the lists, a chat's header and its window's icon. */
function isGrey( online, relay_name )
{
  return !online && !relay_name
}

/** The word's colour: red for Busy and In a call, amber for Away, the secondary colour for Other. Each 4.5:1 or more on the page and a card. */
function wordColor( key, theme )
{
  if( key === "busy" || key === "inCall" )
    return theme.dangerColor
  if( key === "away" )
    return theme.warningTextColor
  return theme.textSecondaryColor
}

/** The contact mark's fill: red for Busy and In a call, amber for Away, filled grey for Other, the accent for Available. */
function markColor( key, theme )
{
  if( key === "busy" || key === "inCall" )
    return theme.dangerColor
  if( key === "away" )
    return theme.warningColor
  if( key === "other" )
    return theme.textSecondaryColor
  return theme.accentColor
}

/** The mark's glyph colour on markColor(): dark on amber, where the accent's white would not read. */
function markGlyphColor( key, theme )
{
  return key === "away" ? theme.textOnWarningColor : theme.textOnAccentColor
}

/** The mark's glyph on a contact's avatar: the phone while in a call, the moon while away, the people glyph otherwise. */
function markIcon( key )
{
  if( key === "inCall" )
    return "phone"
  if( key === "away" )
    return "moon"
  return "users"
}

/** The line above the composer in a private chat: "Laura: busy", "Laura is in a call"; "" otherwise. */
function chatBarLine( key, name )
{
  if( key === "busy" )
    //: Above the message box of a private chat while the contact is busy; %1 is the contact's name.
    return qsTr( "%1: busy" ).arg( name )
  if( key === "inCall" )
    //: Above the message box of a private chat while the contact is in a call; %1 is the contact's name.
    return qsTr( "%1 is in a call" ).arg( name )
  return ""
}

/** Our own status in words: "Available", "Busy until 18:30", "In a call". ends_at: when our Busy ends, local time. */
function ownLine( key, ends_at )
{
  if( key === "busy" )
  {
    if( ends_at && !isNaN( ends_at.getTime() ) )
      //: Your own presence status; %1 is the time of day it ends, as the system writes it ("18:30").
      return qsTr( "Busy until %1" ).arg( ends_at.toLocaleTimeString( Qt.locale(), QtQml.Locale.ShortFormat ) )
    return word( key )
  }
  if( key === "inCall" || key === "away" )
    return word( key )
  //: Your own presence status when nothing else is set: the default.
  return qsTr( "Available" )
}

/** When this computer says Away by itself: "After 10 minutes", "Never". */
function awayAfter( minutes )
{
  if( minutes <= 0 )
    //: When your computer shows you as away by itself: never.
    return qsTr( "Never" )
  //: When your computer shows you as away by itself: after %n minutes nobody used it.
  return qsTr( "After %n minute(s)", "", minutes )
}

/** A choice of the status menu: "Busy for 1 hour", "Busy for 2 hours". */
function busyForHours( hours )
{
  //: A choice of your status menu: busy, ending by itself after %n hours.
  return qsTr( "Busy for %n hour(s)", "", hours )
}
