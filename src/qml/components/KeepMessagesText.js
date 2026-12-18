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

// "Auto-delete messages" in words, decided in one place for Settings, a chat's
// information, its notice and the question before a rule that deletes. The
// words of the rules are KeepMessagesController's: "Forever", "1Year",
// "6Months", "1Month", "UntilClose", and "AsInSettings" for a chat.
// **A duration is never inserted into a sentence**: many languages inflect
// it, so each sentence is whole for each rule.

/** The rule as a choice: under the page's question "Delete messages automatically?", and as the value of the rows that open it. */
function choiceName( rule )
{
  if( rule === "UntilClose" )
    //: A choice under "Delete messages automatically?": all the messages go when the program is closed.
    return qsTr( "When BeeBEEP closes" )
  if( rule === "1Month" )
    //: A choice under "Delete messages automatically?": the messages that old are deleted.
    return qsTr( "Older than 1 month" )
  if( rule === "6Months" )
    //: A choice under "Delete messages automatically?": the messages that old are deleted.
    return qsTr( "Older than 6 months" )
  if( rule === "1Year" )
    //: A choice under "Delete messages automatically?": the messages that old are deleted.
    return qsTr( "Older than 1 year" )
  //: A choice under "Delete messages automatically?": the messages are never deleted.
  return qsTr( "Never" )
}

/** A chat's choice that follows the general rule, with what it is now. */
function asInSettings( rule )
{
  //: A chat's choice under "Delete messages automatically?": %1 is the one in Settings, such as "Never" or "Older than 1 month".
  return qsTr( "As in Settings (%1)" ).arg( choiceName( rule ) )
}

/** The notice inside a chat; "" for a chat kept forever, which says nothing. */
function notice( rule )
{
  if( rule === "UntilClose" )
    //: A notice inside a chat: all its messages go when the program is closed.
    return qsTr( "Messages are deleted from this device when BeeBEEP closes" )
  if( rule === "1Month" )
    //: A notice inside a chat: its messages that old are deleted, by themselves, as time passes.
    return qsTr( "Messages older than 1 month are deleted from this device" )
  if( rule === "6Months" )
    //: A notice inside a chat: its messages that old are deleted, by themselves, as time passes.
    return qsTr( "Messages older than 6 months are deleted from this device" )
  if( rule === "1Year" )
    //: A notice inside a chat: its messages that old are deleted, by themselves, as time passes.
    return qsTr( "Messages older than 1 year are deleted from this device" )
  return ""
}

/** The question's body: how many messages go, and which. */
function willBeDeleted( rule, count )
{
  if( rule === "1Month" )
    return qsTr( "%n message(s) older than 1 month will be deleted from this device.", "", count )
  if( rule === "6Months" )
    return qsTr( "%n message(s) older than 6 months will be deleted from this device.", "", count )
  if( rule === "1Year" )
    return qsTr( "%n message(s) older than 1 year will be deleted from this device.", "", count )
  return qsTr( "%n message(s) will be deleted from this device when BeeBEEP closes.", "", count )
}
