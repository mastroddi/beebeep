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
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

// A Mini App's info card: what its manifest says of it, for a person -- the
// icon large, the name, the version and its date, the description, then
// the author (its link), the modes (players and pace), the licence, the
// website, where it came from and whether it is signed, and the screenshot
// with its caption, read only now (MiniAppScreenshotProvider). Opened by
// the Apps tab's row (its tap, its menu's Info, its accessible action): a
// page on a phone, the right column on a computer, as the tab's other
// pages. A game that is no bundle (a library's) shows what its manifest has:
// its name, version and modes.
//
// **Start, Start with... and Uninstall right under the description** (in
// sight as the card opens); Uninstall for a Mini App installed from a
// file only
// (`uninstallable`; one that came with BeeBEEP never is): an ActionButton
// outlined in the danger colour, then the question, name first in its
// title, with the sessions under way counted -- "session", never "game": a
// Mini App may be any kind of app. Nothing refuses it but the disk; the
// snackbar says how it went, and the card goes with the Mini App.
SettingsPage
{
  id: mini_app_info_screen
  objectName: "miniAppInfoScreen"

  property string pluginId: ""
  /** The plugin's map, following the registry: a newer copy shows at once; one turned off is found among those turned off. */
  readonly property var plugin: pluginController.plugins.find( function( p ) { return p.id === mini_app_info_screen.pluginId } )
                                ?? pluginController.turnedOffPlugins.find( function( p ) { return p.id === mini_app_info_screen.pluginId } )
                                ?? ( {} )
  /** Turned off by the person: as if not installed, so nothing plays it until it is turned on again. */
  readonly property bool turnedOff: mini_app_info_screen.plugin.turnedOff === true

  /** The Mini App's sessions not over -- inviting, in progress, put aside: what the uninstall ends. */
  readonly property int sessionsUnderWay: pluginController.sessions.filter( function( s ) { return s.pluginId === mini_app_info_screen.pluginId } ).length

  /** Play: the Mini App alone, or its mode for one chosen first when it has several -- as its row's Play. */
  function play( anchor )
  {
    const modes = mini_app_info_screen.plugin.soloModes ?? []
    if( modes.length === 1 )
      pluginController.playAlone( mini_app_info_screen.pluginId, modes[ 0 ].id )
    else
      mode_menu.openFor( modes, true, anchor )
  }

  /** Play with...: the participant picker over the card, for its mode or the one chosen first. */
  function playWith( anchor )
  {
    const modes = mini_app_info_screen.plugin.groupModes ?? []
    if( modes.length === 1 )
      mini_app_info_screen.invite( modes[ 0 ].id )
    else
      mode_menu.openFor( modes, false, anchor )
  }

  function invite( mode_id )
  {
    mini_app_info_screen.StackView.view.push( Qt.resolvedUrl( "PluginInviteScreen.qml" ), { pluginId: mini_app_info_screen.pluginId, modeId: mode_id } )
  }

  /** The locale's short date with its year whole: Italian's "29/10/26" reads "29/10/2026". */
  readonly property string dateFormat:
  {
    const format = Qt.locale().dateFormat( Locale.ShortFormat )
    return format.indexOf( "yyyy" ) >= 0 ? format : format.replace( /y+/, "yyyy" )
  }

  /** "Classic: 2 players, live" -- one line per mode; a mode for one has no pace: "Classic: 1 player". */
  function modeLine( mode )
  {
    const players = mode.minPlayers === mode.maxPlayers
      //: A Mini App's info card: how many play a mode.
      ? qsTr( "%n participant(s)", "", mode.maxPlayers )
      //: A Mini App's info card: how many play a mode, %1 to %2.
      : qsTr( "%1 to %2 participants" ).arg( mode.minPlayers ).arg( mode.maxPlayers )
    if( mode.maxPlayers <= 1 )
      //: A Mini App's info card: %1 the mode ("Classic"), %2 the players ("1 player").
      return qsTr( "%1: %2" ).arg( mode.name ).arg( players )
    //: A Mini App's info card: a mode played with moves days apart.
    const pace = mode.pace === 0 ? qsTr( "by correspondence" )
      //: A Mini App's info card: a mode played with everybody at the table now.
      : qsTr( "live" )
    //: A Mini App's info card: %1 the mode ("Classic"), %2 the players ("2 players"), %3 the pace ("live").
    return qsTr( "%1: %2, %3" ).arg( mode.name ).arg( players ).arg( pace )
  }

  /** A link as a person reads it: no scheme, no trailing slash. */
  function shownUrl( url )
  {
    return ( url || "" ).replace( /^https?:\/\//, "" ).replace( /\/$/, "" )
  }

  title: mini_app_info_screen.plugin.name ?? ""

  // The icon large, the name, the version and its date, the description.
  SettingsSection
  {
    Layout.fillWidth: true

    Item
    {
      property bool showDivider: false
      property bool firstInCard: false
      property bool dividerHooked: false
      Layout.fillWidth: true
      implicitHeight: head_column.implicitHeight + 32

      ColumnLayout
      {
        id: head_column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 6

        Item
        {
          Layout.alignment: Qt.AlignHCenter
          Layout.preferredWidth: 96
          Layout.preferredHeight: 96
          Layout.bottomMargin: 6

          // The picture decorates: the name under it says which app it is.
          Image
          {
            objectName: "miniAppInfoIcon"
            anchors.fill: parent
            visible: ( mini_app_info_screen.plugin.iconUrl ?? "" ).length > 0
            source: mini_app_info_screen.plugin.iconUrl ?? ""
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: true
            Accessible.ignored: true
          }

          Rectangle
          {
            anchors.fill: parent
            visible: ( mini_app_info_screen.plugin.iconUrl ?? "" ).length === 0
            radius: theme.iconTileRadius * 3
            color: theme.accentSoftColor

            Icon
            {
              anchors.centerIn: parent
              name: mini_app_info_screen.plugin.category === "game" ? "ball" : "settings"
              size: 48
              color: theme.accentColor
              Accessible.ignored: true
            }
          }
        }

        PlainLabel
        {
          objectName: "miniAppInfoName"
          Layout.fillWidth: true
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.WordWrap
          text: mini_app_info_screen.plugin.name ?? ""
          font.pointSize: theme.fontSizeTitle
          font.weight: Font.DemiBold
          color: theme.textPrimaryColor
        }

        PlainLabel
        {
          objectName: "miniAppInfoVersion"
          readonly property string released: ( mini_app_info_screen.plugin.released ?? "" ).length > 0
                                              ? new Date( mini_app_info_screen.plugin.released + "T12:00:00" ).toLocaleDateString( Qt.locale(), mini_app_info_screen.dateFormat )
                                              : ""
          Layout.fillWidth: true
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.WordWrap
          //: A Mini App's info card, under its name: its version number.
          text: released.length > 0 ? qsTr( "Version %1 · %2", "version, then its date" ).arg( mini_app_info_screen.plugin.version ).arg( released )
                                    : qsTr( "Version %1" ).arg( mini_app_info_screen.plugin.version ?? 0 )
          font.pointSize: theme.fontSizeCaption
          color: theme.textSecondaryColor
        }

        PlainLabel
        {
          objectName: "miniAppInfoDescription"
          Layout.fillWidth: true
          Layout.topMargin: 6
          visible: text.length > 0
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.WordWrap
          text: mini_app_info_screen.plugin.description ?? ""
          color: theme.textPrimaryColor
        }

        // What can be done with it, right under the description, in sight as the card opens: Start and Start
        // with... as its row has them, and Uninstall for what was installed from a file. Centred; a second line where
        // they do not fit, never a button cut.
        Flow
        {
          id: actions_flow
          /** The buttons on one line: Flow takes the width it is given, so it is given no more than this. */
          readonly property real oneLineWidth:
          {
            let width = 0
            let shown = 0
            for( const child of actions_flow.children )
            {
              if( !child.shown ) // never visible: the Flow's own visibility comes from this
                continue
              width += child.implicitWidth
              ++shown
            }
            return width + Math.max( 0, shown - 1 ) * actions_flow.spacing
          }
          Layout.alignment: Qt.AlignHCenter
          Layout.topMargin: 10
          Layout.preferredWidth: Math.min( actions_flow.oneLineWidth, head_column.width )
          visible: actions_flow.oneLineWidth > 0
          spacing: 8

          ActionButton
          {
            id: play_button
            objectName: "miniAppInfoPlayButton"
            readonly property bool shown: !mini_app_info_screen.turnedOff && ( mini_app_info_screen.plugin.soloModes ?? [] ).length > 0
            visible: shown
            iconName: "play"
            //: A button: the verb.
            text: qsTr( "Start" )
            //: A Mini App's info card: the button that plays it alone; %1 is the Mini App ("Bee2048").
            Accessible.name: qsTr( "Start %1" ).arg( mini_app_info_screen.plugin.name ?? "" )
            onClicked: mini_app_info_screen.play( play_button )
          }

          ActionButton
          {
            id: play_with_button
            objectName: "miniAppInfoPlayWithButton"
            readonly property bool shown: !mini_app_info_screen.turnedOff && ( mini_app_info_screen.plugin.groupModes ?? [] ).length > 0
            visible: shown
            iconName: "users"
            text: qsTr( "Start with…" )
            //: A Mini App's info card: the button that invites people to it; %1 is the Mini App ("BeeChess").
            Accessible.name: qsTr( "Start %1 with…" ).arg( mini_app_info_screen.plugin.name ?? "" )
            onClicked: mini_app_info_screen.playWith( play_with_button )
          }

          ActionButton
          {
            objectName: "miniAppUninstallButton"
            readonly property bool shown: mini_app_info_screen.plugin.uninstallable === true && pluginController.canInstallBundles
            visible: shown
            kind: "danger"
            iconName: "trash"
            //: A Mini App's info card: the button that removes it from this device.
            text: qsTr( "Uninstall" )
            onClicked: uninstall_dialog.open()
          }
        }
      }
    }
  }

  // The switch: a Mini App that came with BeeBEEP cannot be uninstalled, so it can be turned off; one installed from a file too,
  // short of uninstalling it. Off, it is as if not installed: the Apps tab lists it apart, under "Turned off".
  SettingsSection
  {
    Layout.fillWidth: true
    visible: mini_app_info_screen.plugin.canTurnOff === true

    SettingsRow
    {
      objectName: "miniAppTurnedOnRow"
      iconName: "apps"
      //: A Mini App's info card: the switch that keeps it in BeeBEEP (on) or makes it as if not installed (off).
      title: qsTr( "Turned on" )
      //: Under the switch of a Mini App's info card; %1 the Mini App ("Bee2048").
      subtitle: qsTr( "When off, %1 is not in your Apps nor in a chat's Mini Apps, and to others it is as if not installed." ).arg( mini_app_info_screen.plugin.name ?? "" )
      trailing: ToggleSwitch
      {
        id: turned_on_switch
        objectName: "miniAppTurnedOnSwitch"
        Accessible.name: qsTr( "Turned on" ) // the row's title: the switch has no text of its own
        checked: !mini_app_info_screen.turnedOff
        onToggled:
        {
          const turn_off = !turned_on_switch.checked
          // What it shows follows the registry, never the click: back to the binding, the change comes with pluginsChanged().
          turned_on_switch.checked = Qt.binding( function() { return !mini_app_info_screen.turnedOff } )
          if( !turn_off )
            pluginController.setTurnedOff( mini_app_info_screen.pluginId, false )
          else if( mini_app_info_screen.sessionsUnderWay > 0 )
            turn_off_dialog.open() // only when something would end: off is undone by the same switch
          else
            pluginController.setTurnedOff( mini_app_info_screen.pluginId, true )
        }
      }
    }
  }

  // What it is: who made it, how it is played, under which licence, where it came from.
  SettingsSection
  {
    Layout.fillWidth: true

    SettingsRow
    {
      objectName: "miniAppInfoAuthor"
      visible: value.length > 0
      //: A Mini App's info card: who made it.
      title: qsTr( "Author" )
      value: mini_app_info_screen.plugin.authorName ?? ""
      navigates: ( mini_app_info_screen.plugin.authorUrl ?? "" ).length > 0
      onClicked: Qt.openUrlExternally( mini_app_info_screen.plugin.authorUrl ) // own: an installed app's manifest, https by HttpsAddress
    }

    InfoRow
    {
      objectName: "miniAppInfoModes"
      //: A Mini App's info card: its ways of playing, one per line.
      label: qsTr( "Modes" )
      value: ( mini_app_info_screen.plugin.modes ?? [] ).map( function( mode ) { return mini_app_info_screen.modeLine( mode ) } ).join( "\n" )
    }

    InfoRow
    {
      objectName: "miniAppInfoLicense"
      //: A Mini App's info card: its licence, as an SPDX name ("GPL-3.0-only").
      label: qsTr( "License" )
      value: mini_app_info_screen.plugin.license ?? ""
    }

    SettingsRow
    {
      objectName: "miniAppInfoHomepage"
      visible: value.length > 0
      //: A Mini App's info card: its web page.
      title: qsTr( "Website" )
      value: mini_app_info_screen.shownUrl( mini_app_info_screen.plugin.homepage )
      navigates: true
      onClicked: Qt.openUrlExternally( mini_app_info_screen.plugin.homepage ) // own: an installed app's manifest, https by HttpsAddress
    }

    InfoRow
    {
      objectName: "miniAppInfoSource"
      //: A Mini App's info card: where it came from.
      label: qsTr( "Source" )
      value: mini_app_info_screen.plugin.bundle !== true ? ""
             //: A Mini App's info card, its source: put in the data folder from a .beebundle file.
             : mini_app_info_screen.plugin.installedFromFile === true ? qsTr( "Installed from a file" )
             //: A Mini App's info card, its source: part of BeeBEEP's own package.
             : qsTr( "Came with BeeBEEP" )
    }

    InfoRow
    {
      objectName: "miniAppInfoSigned"
      //: A Mini App's info card: whether BeeBEEP's key signed it.
      label: qsTr( "Signature" )
      value: mini_app_info_screen.plugin.bundle !== true ? ""
             : mini_app_info_screen.plugin.signed === true ? qsTr( "Signed by BeeBEEP" )
             : qsTr( "Not signed" )
    }
  }

  // The screenshot, with its caption as its name: read from the bundle only now.
  ColumnLayout
  {
    Layout.fillWidth: true
    visible: screenshot.shown
    spacing: 8

    Image
    {
      id: screenshot
      /** Read and checked: the column shows only then (a file changed since it was installed shows nothing). */
      readonly property bool shown: ( mini_app_info_screen.plugin.screenshotUrl ?? "" ).length > 0 && status === Image.Ready
      objectName: "miniAppInfoScreenshot"
      Layout.alignment: Qt.AlignHCenter
      Layout.preferredWidth: Math.min( 270, mini_app_info_screen.width - 32 )
      Layout.preferredHeight: implicitWidth > 0 ? Layout.preferredWidth * implicitHeight / implicitWidth : 0
      source: mini_app_info_screen.plugin.screenshotUrl ?? ""
      fillMode: Image.PreserveAspectFit
      smooth: true
      Accessible.role: Accessible.Graphic
      Accessible.name: mini_app_info_screen.plugin.screenshotCaption ?? ""
    }

    PlainLabel
    {
      Layout.fillWidth: true
      visible: text.length > 0
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.WordWrap
      text: mini_app_info_screen.plugin.screenshotCaption ?? ""
      font.pointSize: theme.fontSizeCaption
      color: theme.textSecondaryColor
      Accessible.ignored: true // the picture's name already
    }
  }

  // The modes of the Mini App to choose from, when Start or Start with... has more than one.
  ContextMenu
  {
    id: mode_menu
    property bool solo: false

    function openFor( modes, solo, anchor )
    {
      mode_menu.solo = solo
      mode_menu.entries = modes.map( function( mode ) { return { action: mode.id, text: mode.name, icon: "play" } } )
      mode_menu.popupAt( anchor, 0, anchor.height )
    }

    onTriggered: function( action )
    {
      if( mode_menu.solo )
        pluginController.playAlone( mini_app_info_screen.pluginId, action )
      else
        mini_app_info_screen.invite( action )
    }
  }

  ConfirmDialog
  {
    id: uninstall_dialog
    objectName: "miniAppUninstallDialog"
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min( mini_app_info_screen.width * 0.9, 340 )
    //: The question before a Mini App is uninstalled, name first: %1 the Mini App ("Bee2048").
    heading: qsTr( "%1 - Uninstall" ).arg( mini_app_info_screen.plugin.name ?? "" )
    actions: ConfirmAction
    {
      text: qsTr( "Uninstall" )
      accessibleName: qsTr( "Uninstall %1" ).arg( mini_app_info_screen.plugin.name ?? "" )
      destructive: true
      onTriggered: pluginController.uninstallBundle( mini_app_info_screen.pluginId )
    }

    PlainLabel
    {
      objectName: "miniAppUninstallQuestion"
      width: parent.width
      wrapMode: Text.WordWrap
      //: %1 the Mini App ("Bee2048").
      text: qsTr( "Uninstall %1 from this device?" ).arg( mini_app_info_screen.plugin.name ?? "" )
    }

    PlainLabel
    {
      objectName: "miniAppUninstallSessions"
      width: parent.width
      visible: mini_app_info_screen.sessionsUnderWay > 0
      wrapMode: Text.WordWrap
      //: Under the question before a Mini App is uninstalled: its sessions not over end with it ("session", never "game").
      text: qsTr( "%n session(s) in progress will end.", "", mini_app_info_screen.sessionsUnderWay )
    }
  }

  ConfirmDialog
  {
    id: turn_off_dialog
    objectName: "miniAppTurnOffDialog"
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min( mini_app_info_screen.width * 0.9, 340 )
    //: The question before a Mini App with sessions in progress is turned off, name first: %1 the Mini App ("Bee2048").
    heading: qsTr( "%1 - Turn off" ).arg( mini_app_info_screen.plugin.name ?? "" )
    actions: ConfirmAction
    {
      text: qsTr( "Turn off" )
      accessibleName: qsTr( "Turn off %1" ).arg( mini_app_info_screen.plugin.name ?? "" )
      destructive: true
      onTriggered: pluginController.setTurnedOff( mini_app_info_screen.pluginId, true )
    }

    PlainLabel
    {
      objectName: "miniAppTurnOffQuestion"
      width: parent.width
      wrapMode: Text.WordWrap
      //: %1 the Mini App ("Bee2048").
      text: qsTr( "Turn off %1?" ).arg( mini_app_info_screen.plugin.name ?? "" )
    }

    PlainLabel
    {
      objectName: "miniAppTurnOffSessions"
      width: parent.width
      wrapMode: Text.WordWrap
      //: Under the question before a Mini App is turned off: its sessions not over end ("session", never "game").
      text: qsTr( "%n session(s) in progress will end.", "", mini_app_info_screen.sessionsUnderWay )
    }
  }

  Connections
  {
    target: pluginController
    // Uninstalled: nothing is left to show (the snackbar says it); refused, the card stays as it was.
    function onUninstallFinished( ok, text, plugin_id )
    {
      if( ok && plugin_id === mini_app_info_screen.pluginId && mini_app_info_screen.StackView.view )
        mini_app_info_screen.StackView.view.back()
    }
  }
}
