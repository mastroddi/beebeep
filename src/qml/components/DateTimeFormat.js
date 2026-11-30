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

// Shared by every screen/delegate that shows a timestamp -- ChatListDelegate.qml
// (last message preview, its own shorter rule), ContactDelegate.qml/ContactDetailScreen.qml ("Last
// seen"), MessageInfoScreen.qml (created/receipt-state timestamps),
// ConversationScreen.qml (the line about messages waiting). Its own
// file so every one of them shows a time by the same three-tier rule rather
// than a copy per file.
//
// Day boundaries are compared via a whole-day difference (midnight-to-midnight),
// not raw calendar-field equality -- correct across a DST transition, where a
// naive "same getDate()" check can be off by the transition's own offset.
// A time of day, as the system writes a short time: 12 hours where the
// system's setting says so (WhatsApp and Telegram follow it too). **The
// system's locale, not BeeBEEP's language**: Qt.locale() is the system's,
// since BeeBEEP never sets the default locale. Every time of day on screen
// goes through here.
function timeOfDay( timestamp )
{
  return timestamp.toLocaleTimeString( Qt.locale(), QtQml.Locale.ShortFormat )
}

// A moment whole, its date and its time as the system writes them short
// (an archive's entry, the catalogue's copy). **Never Qt.formatDateTime(
// when, Locale.ShortFormat )**: that function takes a Qt.DateFormat, and
// Locale.ShortFormat's value is Qt.ISODate's -- "2026-11-15T09:16:06".
function dateAndTime( timestamp )
{
  if( !timestamp || isNaN( timestamp.getTime() ) ) // none, or an invalid QDateTime
    return ""
  return timestamp.toLocaleDateString( Qt.locale(), QtQml.Locale.ShortFormat ) + " " + timeOfDay( timestamp )
}

function formatSmartTimestamp( timestamp )
{
  if( !timestamp )
    return ""

  const now = new Date()
  const start_of_today = new Date( now.getFullYear(), now.getMonth(), now.getDate() )
  const start_of_timestamp_day = new Date( timestamp.getFullYear(), timestamp.getMonth(), timestamp.getDate() )
  const day_diff = Math.round( ( start_of_today - start_of_timestamp_day ) / 86400000 )

  if( day_diff === 0 )
    return timeOfDay( timestamp )

  if( day_diff === 1 )
    return qsTr( "Yesterday, %1" ).arg( timeOfDay( timestamp ) )

  return dateAndTime( timestamp )
}

// A chat row's time, as WhatsApp's chat list writes it: the time today,
// "Yesterday" alone, the weekday's name for the five days before, then the
// date in the system's short form. **Deliberately no time but today's**: the
// row says when, roughly; the message's own time is in the chat. The
// weekday is written in BeeBEEP's language (language_locale, the
// appController's languageLocale), its first letter capital as it stands
// alone; the date's digits stay the system's, as every time and number does.
function formatChatListTimestamp( timestamp, language_locale )
{
  if( !timestamp )
    return ""

  const now = new Date()
  const start_of_today = new Date( now.getFullYear(), now.getMonth(), now.getDate() )
  const start_of_timestamp_day = new Date( timestamp.getFullYear(), timestamp.getMonth(), timestamp.getDate() )
  const day_diff = Math.round( ( start_of_today - start_of_timestamp_day ) / 86400000 )

  if( day_diff === 0 )
    return timeOfDay( timestamp )

  if( day_diff === 1 )
    return qsTr( "Yesterday" )

  if( day_diff > 1 && day_diff < 7 )
  {
    const day_name = ( language_locale || Qt.locale() ).dayName( timestamp.getDay(), QtQml.Locale.LongFormat )
    return day_name.charAt( 0 ).toLocaleUpperCase() + day_name.slice( 1 )
  }

  return timestamp.toLocaleDateString( Qt.locale(), QtQml.Locale.ShortFormat )
}

// ConversationScreen.qml's own WhatsApp-style day-separator row, grouping
// ChatMessageListModel::DayKeyRole's "yyyy-MM-dd" ISO date string (its own
// ListView.section.property value) into a human label -- date-only, never a
// time component, unlike formatSmartTimestamp() above. Same today/yesterday/
// else tiering, just missing the middle "hh:mm" tier since a whole day either
// is or isn't today/yesterday.
function formatDaySeparator( day_key )
{
  if( !day_key )
    return ""

  const parts = day_key.split( "-" )
  const day_date = new Date( parseInt( parts[ 0 ], 10 ), parseInt( parts[ 1 ], 10 ) - 1, parseInt( parts[ 2 ], 10 ) )

  const now = new Date()
  const start_of_today = new Date( now.getFullYear(), now.getMonth(), now.getDate() )
  const day_diff = Math.round( ( start_of_today - day_date ) / 86400000 )

  if( day_diff === 0 )
    return qsTr( "Today" )

  if( day_diff === 1 )
    return qsTr( "Yesterday" )

  return Qt.formatDate( day_date, "dd MMMM yyyy" )
}
