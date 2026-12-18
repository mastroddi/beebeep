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

import QtQuick

// What Start does, for every place that has one: an Apps row and its menu,
// a Mini App's card, the computer's Apps menu. One way only to use it, it
// goes that way at once; more than one, it asks first -- a sheet from the
// bottom on a phone, a menu at the button elsewhere -- with a row for each:
// the ways alone by their own name ("Against the computer"), the ways with
// others by how many take part.
//
// **Deliberately never the last answer remembered**: the same button would
// do different things from one day to the next.
Item
{
  id: mini_app_starter

  /** The plugin map (pluginController.plugins) the question is about. */
  property var plugin: ( {} )
  readonly property bool asking: ways_menu.opened

  /** A way with others was chosen: the caller opens the choice of people. */
  signal inviteRequested( string plugin_id, string mode_id )

  /** Every way to use plugin: solo, its mode, and the words of its row. Empty for one turned off. */
  function waysOf( plugin )
  {
    if( plugin.turnedOff === true )
      return []
    const group_modes = plugin.groupModes || []
    const alone = ( plugin.soloModes || [] ).map( mode => ( { solo: true, modeId: mode.id, text: mode.name } ) )
    return alone.concat( group_modes.map( mode => ( { solo: false, modeId: mode.id, text: mini_app_starter.withOthersText( mode, group_modes.length > 1 ) } ) ) )
  }

  function withOthersText( mode, named )
  {
    //: How many take part in a Mini App, %1 to %2.
    const how_many = mode.minPlayers === mode.maxPlayers ? qsTr( "%n participant(s)", "", mode.maxPlayers )
      //: How many take part in a Mini App, %1 to %2.
      : qsTr( "%1 to %2 participants" ).arg( mode.minPlayers ).arg( mode.maxPlayers )
    if( named )
      //: Asked when a Mini App starts: one of its ways with other people; %1 its name ("Race"), %2 how many ("2 participants").
      return qsTr( "%1: %2" ).arg( mode.name ).arg( how_many )
    return mode.maxPlayers === 2
      //: Asked when a Mini App starts, beside the way to use it alone: with one other person.
      ? qsTr( "With another person" )
      //: Asked when a Mini App starts, beside the way to use it alone; %1 is how many take part ("2 to 4 participants").
      : qsTr( "With others: %1" ).arg( how_many )
  }

  /** Start pressed on plugin; anchor is what was pressed, for a menu under it. */
  function start( plugin, anchor )
  {
    const ways = mini_app_starter.waysOf( plugin )
    mini_app_starter.plugin = plugin
    if( ways.length === 1 )
      mini_app_starter.go( ways[ 0 ] )
    if( ways.length < 2 )
      return
    ways_menu.ways = ways
    ways_menu.entries = ways.map( ( way, index ) => ( { action: String( index ), text: way.text, icon: way.solo ? "user" : "users" } ) )
    ways_menu.popupAt( anchor, 0, anchor.height )
  }

  function go( way )
  {
    if( way.solo )
      pluginController.playAlone( mini_app_starter.plugin.id, way.modeId )
    else
      mini_app_starter.inviteRequested( mini_app_starter.plugin.id, way.modeId )
  }

  ContextMenu
  {
    id: ways_menu
    objectName: "miniAppWaysMenu"
    property var ways: []
    onTriggered: function( action ) { mini_app_starter.go( ways_menu.ways[ Number( action ) ] ) }
  }
}
