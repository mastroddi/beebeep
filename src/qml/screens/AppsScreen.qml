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
import QtQuick.Dialogs
import "../components"

// The Apps tab: the tools BeeBEEP has and the Mini Apps installed -- always
// shown, since the tools give it content from the first start and the tab
// bar never changes. Rows, not a grid of icons: a phone
// already has a home screen of icons; a row shows the Mini App's own icon,
// or its category's when it brings none.
//
//  - Install a Mini App first, where this BeeBEEP can: always in the same
//    place, never pushed down by the list. Under it, in its card, what the
//    last install is doing and how it went, with the new Mini App's Play
//    -- the Mini App opens from there wherever its row sits in the list.
//  - In progress (only while there is one): every session not over, with
//    its state and what may be done with it -- Start now, Open, Resume, End.
//  - Tools, each in its one home: File transfers (its dot as the Chats
//    header's, whose icon stays there for its context), Preset messages
//    (the composer's picker keeps its own way to them), Import from
//    BeeBEEP 5.x where it exists, and every utility plugin that is no Mini App.
//  - Mini Apps (absent where the administrator turned off what they can be):
//    every bundle, game or not, and every game; one row each, Play for a
//    mode for one, Play with... for a mode for several (the
//    participant picker, nothing preselected; a mode first when there are
//    several, as a chat's Play menu lists them); the row's tap opens the
//    Mini App's info card (MiniAppInfoScreen.qml), only Play plays.
//  - What the loader refused this run, one row opening the list.
//
// A tool opens in the tab's right column: beside the list on a wide window,
// where its row is lit; over the list on a narrow one. A game for one opens
// as any game: its own window on a computer, the host and its bar on a phone.
Item
{
  id: apps_screen

  readonly property CatalogueScope catalogueScope: CatalogueScope {}
  readonly property bool besideDetail: apps_screen.StackView.view?.besideDetail ?? false
  /** The objectName of the page open beside the list, "" for none (or a narrow window). */
  readonly property string openPage: apps_screen.besideDetail && apps_screen.StackView.view.detailRoot
                                     ? apps_screen.StackView.view.detailRoot.objectName : ""

  // A communication plugin (a call, a screen share) lives in a chat: never a row here.
  readonly property var miniApps: pluginController.sortedForList( pluginController.plugins.filter( function( plugin ) { return plugin.category !== "communication" && ( plugin.bundle || plugin.category === "game" ) } ) )
  readonly property var utilities: pluginController.plugins.filter( function( plugin ) { return plugin.category === "utility" && !plugin.bundle } )

  /** The last install: "" none, "installing", "done" (its outcome in installResult). */
  property string installState: ""
  /** bundleInstallFinished()'s map: ok, installed (written now, not already here), message, name, pluginId. */
  property var installResult: ( {} )
  property double installStartedAt: 0
  readonly property var installedPlugin: apps_screen.installState === "done" && apps_screen.installResult.ok
                                         ? pluginController.plugins.find( function( plugin ) { return plugin.id === apps_screen.installResult.pluginId } ) || ( {} )
                                         : ( {} )

  // The outcome is for the moment it happened: gone once the list is no longer seen (another tab, a page over it).
  onVisibleChanged: if( !apps_screen.visible && apps_screen.installState === "done" ) apps_screen.installState = ""

  /** A Mini App's Start asked by its plugin id, as its button does -- set by the console's gui_show for the screenshots. */
  property string startAsked: ""
  onStartAskedChanged:
  {
    if( apps_screen.startAsked.length === 0 )
      return
    const plugin = pluginController.plugin( apps_screen.startAsked )
    apps_screen.startAsked = ""
    if( plugin.id )
      apps_screen.start( plugin, apps_screen )
  }

  /** The question before the games are turned off, asked -- set by the console's gui_show for the screenshots. */
  property bool gamesOffAsked: false
  onGamesOffAskedChanged: apps_screen.gamesOffAsked ? games_off_dialog.open() : games_off_dialog.close()

  /**
   * @brief Installs the file chosen, the row under Install saying so until it is done.
   *
   * **Deliberately shown at least a while**: a Mini App of a few kilobytes
   * installs faster than the eye reads, and the row would only flash.
   */
  // The Catalogue row's second line once packs and styles ship, replacing the
  // one said today: worded and translated before then. **Deliberately never called
  // until then**: a function, not a property, so no instance holds the list.
  function catalogueRowWordsWithStyles()
  {
    return [
      //: The Catalogue row's second line: what the catalogue offers.
      QT_TR_NOOP( "Mini Apps, emoji, stickers and styles to install" ),
      //: The same on iOS, while the catalogue lists no Mini Apps there.
      QT_TR_NOOP( "Emoji, stickers and styles to install" )
    ]
  }

  function installFile( file )
  {
    apps_screen.installResult = ( {} )
    apps_screen.installState = "installing"
    apps_screen.installStartedAt = Date.now()
    pluginController.startBundleInstall( file )
  }

  /** A tool's page, resolved here, in the right column (or over the list). */
  function openTool( source, props )
  {
    apps_screen.StackView.view.showDetail( Qt.resolvedUrl( source ), props === undefined ? {} : props )
  }

  /** Start: the Mini App at once, or the ways to use it asked first. */
  function start( plugin, anchor ) { mini_app_starter.start( plugin, anchor ) }

  function stateText( session )
  {
    switch( session.state )
    {
    case "inviting":  return qsTr( "Waiting for the invitations to be answered" )
    case "active":    return qsTr( "In progress" )
    case "suspended": return qsTr( "Paused" )
    default: return ""
    }
  }

  function seatStateText( state )
  {
    switch( state )
    {
    //: The state of an invited person, shown in brackets after their name.
    case "pending":     return qsTr( "waiting" )
    //: The state of an invited person, shown in brackets after their name.
    case "accepted":    return qsTr( "accepted" )
    //: The state of an invited person, shown in brackets after their name.
    case "declined":    return qsTr( "declined" )
    //: The state of an invited person, shown in brackets after their name.
    case "busy":        return qsTr( "busy" )
    //: The state of an invited person, shown in brackets after their name.
    case "unavailable": return qsTr( "not available" )
    //: The state of an invited person, shown in brackets after their name.
    case "expired":     return qsTr( "expired" )
    default: return state
    }
  }

  /** "BeeChess with Giulia", "Card games · Briscola with Giulia, Luca", "Bee2048" alone. */
  function sessionTitle( session )
  {
    const name = session.modeName && session.modeName !== session.pluginName ? qsTr( "%1 · %2", "plugin name · mode name" ).arg( session.pluginName ).arg( session.modeName )
                                                                              : session.pluginName
    const others = ( session.state === "inviting" ? session.seats : session.participants.filter( function( p ) { return !p.isLocal } ) )
                   .map( function( p ) { return p.displayName } )
    //: A game or a tool in progress and who else takes part: %1 the game ("BeeChess"), %2 the names ("Giulia, Luca").
    return others.length > 0 ? qsTr( "%1 with %2" ).arg( name ).arg( others.join( ", " ) ) : name
  }

  // The header is the title alone: its height lines up the page's header beside it.
  Binding
  {
    when: apps_screen.StackView.view !== null
    target: apps_screen.StackView.view
    property: "listHeaderHeight"
    value: apps_header.height
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    ScreenHeader
    {
      id: apps_header
      Layout.fillWidth: true
      title: qsTr( "Apps" )
    }

    Flickable
    {
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 28
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, apps_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 12
        spacing: 18

        SettingsSection
        {
          objectName: "appsInstallSection"
          Layout.fillWidth: true
          visible: pluginController.canInstallBundles && pluginController.miniAppsAllowed

          // What the file is on top, then a centred button with its "+": a
          // row with a "+" tile looked like one more of the tools below it.
          Item
          {
            objectName: "appsInstallRow"
            property bool showDivider: true
            property bool firstInCard: false
            property bool dividerHooked: false
            Layout.fillWidth: true
            implicitHeight: install_column.implicitHeight + 28

            ColumnLayout
            {
              id: install_column
              anchors.left: parent.left
              anchors.right: parent.right
              anchors.verticalCenter: parent.verticalCenter
              anchors.leftMargin: 14
              anchors.rightMargin: 14
              spacing: 12

              Label
              {
                id: install_line
                objectName: "appsInstallLine"
                textFormat: Text.PlainText
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: qsTr( "A file ending in .beebundle, checked before it is installed in BeeBEEP." )
                font.pointSize: theme.fontSizeCaption
                color: theme.textSecondaryColor
                // Said once, as the button's description.
                Accessible.ignored: true
              }

              ActionButton
              {
                objectName: "appsInstallButton"
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: install_column.width
                iconName: "plus"
                text: qsTr( "Install a Mini App" )
                Accessible.description: install_line.text
                enabled: apps_screen.installState !== "installing"
                onClicked: bundle_file_dialog.open()
              }
            }

            Rectangle
            {
              visible: parent.showDivider
              height: 1
              anchors.left: parent.left
              anchors.right: parent.right
              anchors.bottom: parent.bottom
              anchors.leftMargin: 14
              color: theme.dividerColor
            }
          }

          // While installing: the words and a bar that moves, the button above not tappable.
          Item
          {
            objectName: "appsInstallingRow"
            property bool showDivider: true
            property bool firstInCard: false
            property bool dividerHooked: false
            Layout.fillWidth: true
            visible: apps_screen.installState === "installing"
            implicitHeight: installing_column.implicitHeight + 24
            Accessible.role: Accessible.StaticText
            Accessible.name: installing_label.text

            ColumnLayout
            {
              id: installing_column
              anchors.left: parent.left
              anchors.right: parent.right
              anchors.verticalCenter: parent.verticalCenter
              anchors.leftMargin: 14
              anchors.rightMargin: 14
              spacing: 8

              Label
              {
                id: installing_label
                textFormat: Text.PlainText
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr( "Installing the Mini App…" )
                color: theme.textPrimaryColor
              }

              ProgressBar
              {
                Layout.fillWidth: true
                indeterminate: true
              }
            }
          }

          // Installed (or already here): the message and the new Mini App's own buttons.
          AppPluginRow
          {
            objectName: "appsInstalledRow"
            Layout.fillWidth: true
            visible: apps_screen.installState === "done" && apps_screen.installResult.ok === true
            plugin: apps_screen.installedPlugin
            title: apps_screen.installResult.message || ""
            checked: apps_screen.installResult.installed === true
            iconName: "check"
            iconSource: "" // what happened, not which app: the row below names it with its own icon
            onStartRequested: function( anchor ) { apps_screen.start( apps_screen.installedPlugin, anchor ) }
          }

          SettingsRow
          {
            objectName: "appsInstallRefusedRow"
            visible: apps_screen.installState === "done" && apps_screen.installResult.ok !== true
            iconName: "alert"
            destructive: true
            title: qsTr( "Not installed" )
            subtitle: apps_screen.installResult.message || ""
          }
        }

        SettingsSection
        {
          objectName: "appsCatalogueSection"
          Layout.fillWidth: true
          // Absent, never greyed, where it lists no Mini Apps: no catalogue here, or the games off, whoever turned them off.
          visible: apps_screen.catalogueScope.offersMiniApps

          SettingsRow
          {
            objectName: "appsCatalogueRow"
            iconName: "apps"
            //: The list of Mini Apps and packs that BeeBEEP's site offers to install.
            title: qsTr( "Catalogue" )
            //: The Catalogue row's second line: what the catalogue offers.
            subtitle: qsTr( "Mini Apps to install" )
            //: A mark beside "Catalogue": how many of the Mini Apps installed here have a newer version to install.
            tag: apps_screen.catalogueScope.updateCount > 0 ? qsTr( "%n update(s)", "", apps_screen.catalogueScope.updateCount ) : ""
            navigates: true
            showDivider: false
            onClicked: apps_screen.openTool( "CatalogueScreen.qml" )
          }
        }

        SettingsSection
        {
          objectName: "appsInProgressSection"
          Layout.fillWidth: true
          visible: pluginController.sessions.length > 0
          title: qsTr( "In progress" )

          Repeater
          {
            model: pluginController.sessions

            delegate: ColumnLayout
            {
              id: session_row
              required property var modelData
              objectName: "appsSessionRow"
              Layout.fillWidth: true
              Layout.margins: 12
              spacing: 6

              RowLayout
              {
                Layout.fillWidth: true
                spacing: 12

                Rectangle
                {
                  Layout.preferredWidth: 32
                  Layout.preferredHeight: 32
                  Layout.alignment: Qt.AlignTop
                  radius: theme.iconTileRadius
                  color: theme.accentSoftColor

                  Icon
                  {
                    anchors.centerIn: parent
                    name: session_row.modelData.rings === true ? "phone" : "ball"
                    size: 18
                    color: theme.accentColor
                  }
                }

                ColumnLayout
                {
                  Layout.fillWidth: true
                  spacing: 2

                  PlainLabel
                  {
                    Layout.fillWidth: true
                    font.bold: true
                    wrapMode: Text.WordWrap
                    text: apps_screen.sessionTitle( session_row.modelData )
                  }

                  PlainLabel
                  {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: theme.textSecondaryColor
                    font.pointSize: theme.fontSizeCaption
                    text: apps_screen.stateText( session_row.modelData )
                  }

                  // While inviting: each seat and what became of it.
                  PlainLabel
                  {
                    Layout.fillWidth: true
                    visible: session_row.modelData.state === "inviting" && session_row.modelData.seats.length > 0
                    wrapMode: Text.WordWrap
                    color: theme.textSecondaryColor
                    font.pointSize: theme.fontSizeCaption
                    text: session_row.modelData.seats.map( function( seat ) { return seat.displayName + " (" + apps_screen.seatStateText( seat.state ) + ")" } ).join( ", " )
                  }
                }
              }

              Flow
              {
                Layout.fillWidth: true
                Layout.leftMargin: 44
                spacing: 8

                ActionButton
                {
                  objectName: "sessionStartNowButton"
                  visible: session_row.modelData.canStartNow === true
                  kind: "filled"
                  iconName: "play"
                  text: qsTr( "Start now" )
                  onClicked: pluginController.startWithAccepted( session_row.modelData.sessionId )
                }

                ActionButton
                {
                  objectName: "sessionOpenButton"
                  visible: session_row.modelData.state === "active" && session_row.modelData.hasScreen === true
                  iconName: "arrow-up-right"
                  //: A button: the verb.
                  text: qsTr( "Open" )
                  onClicked: pluginController.requestOpenSession( session_row.modelData.sessionId )
                }

                ActionButton
                {
                  objectName: "sessionResumeButton"
                  visible: session_row.modelData.state === "suspended" && session_row.modelData.hasPlugin === true
                  kind: "filled"
                  iconName: "play"
                  text: qsTr( "Resume" )
                  onClicked: pluginController.resumeSession( session_row.modelData.sessionId )
                }

                // A game for one ends with no question, nobody else at the table, but where it would be lost.
                ActionButton
                {
                  objectName: "sessionEndButton"
                  kind: "danger"
                  iconName: "stop"
                  //: A button: the verb.
                  text: qsTr( "End" )
                  onClicked:
                  {
                    if( session_row.modelData.endLosesGame === true )
                    {
                      leave_alone_dialog.sessionId = session_row.modelData.sessionId
                      leave_alone_dialog.gameName = session_row.modelData.pluginName
                      leave_alone_dialog.open()
                      return
                    }
                    if( session_row.modelData.solo === true )
                    {
                      pluginController.endSession( session_row.modelData.sessionId )
                      return
                    }
                    end_dialog.sessionId = session_row.modelData.sessionId
                    end_dialog.open()
                  }
                }
              }
            }
          }
        }

        SettingsSection
        {
          objectName: "appsToolsSection"
          Layout.fillWidth: true
          title: qsTr( "Tools" )

          SettingsRow
          {
            objectName: "appsTransfersRow"
            iconName: "transfer"
            title: qsTr( "File transfers" )
            subtitle: fileTransferListModel.count > 0 ? qsTr( "%n in progress", "", fileTransferListModel.count ) : ""
            navigates: true
            showsChevron: !apps_screen.besideDetail
            selected: apps_screen.openPage === "fileTransfersScreen"
            onClicked: apps_screen.openTool( "FileTransfersScreen.qml" )
            // The Chats header's honey dot, for the same thing: something pending or moving.
            trailing: Rectangle
            {
              visible: fileTransferListModel.count > 0
              width: 8
              height: 8
              radius: 4
              color: theme.honeyColor
            }
          }

          SettingsRow
          {
            objectName: "appsPresetMessagesRow"
            iconName: "preset-message"
            title: qsTr( "Preset messages" )
            subtitle: qsTr( "%n preset message(s)", "", presetMessageListModel.count )
            navigates: true
            showsChevron: !apps_screen.besideDetail
            selected: apps_screen.openPage === "presetMessagesScreen"
            onClicked: apps_screen.openTool( "PresetMessagesScreen.qml" )
          }

          // The import of an old installation, on demand: desktop only, the old generation never ran on a phone.
          SettingsRow
          {
            objectName: "appsImportRow"
            visible: legacyImportController.available
            iconName: "arrow-down"
            title: qsTr( "Import from BeeBEEP 5.x" )
            subtitle: qsTr( "Contacts, groups, profile and saved chats from an old installation." )
            navigates: true
            showsChevron: !apps_screen.besideDetail
            selected: apps_screen.openPage === "legacyImportScreen"
            onClicked: apps_screen.openTool( "LegacyImportScreen.qml" )
          }

          Repeater
          {
            model: apps_screen.utilities

            delegate: AppPluginRow
            {
              required property var modelData
              Layout.fillWidth: true
              plugin: modelData
              iconName: "settings"
              onStartRequested: function( anchor ) { apps_screen.start( modelData, anchor ) }
            }
          }
        }

        SettingsSection
        {
          objectName: "appsMiniAppsSection"
          Layout.fillWidth: true
          // With no Games row (the games turned off by somebody above the person) and nothing to list, no title over nothing.
          visible: pluginController.hasGamesSwitch || ( pluginController.miniAppsAllowed && apps_screen.miniApps.length > 0 )
          title: qsTr( "Mini Apps" )

          // All the games at once, always first: where somebody with none looks for them.
          SettingsRow
          {
            id: games_row
            objectName: "appsGamesRow"
            visible: pluginController.hasGamesSwitch
            iconName: "ball"
            //: The Apps tab's switch for all the games at once.
            title: qsTr( "Games" )
            subtitle: qsTr( "Recharge your mind with a game of chess or cards, with your contacts too." )
            lockedByAdministrator: pluginController.gamesSwitchLocked
            trailing: ToggleSwitch
            {
              id: games_switch
              objectName: "appsGamesSwitch"
              Accessible.name: games_row.title // the row's title: the switch has no text of its own
              checked: pluginController.gamesOn
              onToggled:
              {
                const turn_on = games_switch.checked
                // What it shows follows the registry, never the click: back to the binding, the change comes with pluginsChanged().
                games_switch.checked = Qt.binding( function() { return pluginController.gamesOn } )
                if( !turn_on && pluginController.gamesUnderWay > 0 )
                  games_off_dialog.open() // only when something would end
                else
                  pluginController.setGamesOn( turn_on )
              }
            }
          }

          Label
          {
            objectName: "appsNoMiniAppsLabel"
            textFormat: Text.PlainText
            Layout.fillWidth: true
            Layout.margins: 14
            visible: apps_screen.miniApps.length === 0 && pluginController.miniAppsAllowed && pluginController.turnedOffPlugins.length === 0
                     && pluginController.gamesOn // off, the Games row says it
            wrapMode: Text.WordWrap
            color: theme.textSecondaryColor
            text: qsTr( "No Mini Apps installed." )
          }

          Repeater
          {
            model: apps_screen.miniApps

            delegate: AppPluginRow
            {
              required property var modelData
              Layout.fillWidth: true
              plugin: modelData
              iconName: modelData.category === "game" ? "ball" : "settings"
              opensInfo: true
              showsChevron: !apps_screen.besideDetail
              selected: apps_screen.openPage === "miniAppInfoScreen" && apps_screen.StackView.view.detailRoot.pluginId === modelData.id
              onStartRequested: function( anchor ) { apps_screen.start( modelData, anchor ) }
              onInfoRequested: apps_screen.openTool( "MiniAppInfoScreen.qml", { pluginId: modelData.id } )
              onMenuRequested: function( x, y ) { row_menu.openFor( modelData, this, x, y ) }
            }
          }
        }

        // The Mini Apps a person turned off: apart, as if not installed, each row opening its card to turn it on again.
        SettingsSection
        {
          objectName: "appsTurnedOffSection"
          Layout.fillWidth: true
          visible: pluginController.miniAppsAllowed && pluginController.turnedOffPlugins.length > 0
          //: The Apps tab: the section of the Mini Apps the person turned off.
          title: qsTr( "Turned off" )

          Repeater
          {
            model: pluginController.sortedForList( pluginController.turnedOffPlugins )

            delegate: AppPluginRow
            {
              required property var modelData
              Layout.fillWidth: true
              plugin: modelData
              iconName: modelData.category === "game" ? "ball" : "settings"
              opensInfo: true
              showsChevron: !apps_screen.besideDetail
              selected: apps_screen.openPage === "miniAppInfoScreen" && apps_screen.StackView.view.detailRoot.pluginId === modelData.id
              onInfoRequested: apps_screen.openTool( "MiniAppInfoScreen.qml", { pluginId: modelData.id } )
              onMenuRequested: function( x, y ) { row_menu.openFor( modelData, this, x, y ) }
            }
          }
        }

        // What the loader refused this run: one row, the list behind it.
        SettingsSection
        {
          Layout.fillWidth: true
          visible: pluginController.loadNotices.length > 0

          SettingsRow
          {
            objectName: "appsLoadNoticesRow"
            iconName: "alert"
            title: qsTr( "%n plugin(s) could not be loaded", "", pluginController.loadNotices.length )
            navigates: true
            showsChevron: !apps_screen.besideDetail
            selected: apps_screen.openPage === "pluginLoadNoticesScreen"
            onClicked: apps_screen.openTool( "PluginLoadNoticesScreen.qml" )
          }
        }
      }
    }
  }

  MiniAppStarter
  {
    id: mini_app_starter
    anchors.fill: parent
    onInviteRequested: function( plugin_id, mode_id ) { apps_screen.openTool( "PluginInviteScreen.qml", { pluginId: plugin_id, modeId: mode_id } ) }
  }

  // A Mini App's row menu (a right click, a long press): its card first, then what its button does.
  ContextMenu
  {
    id: row_menu
    objectName: "appRowMenu"
    property var plugin: ( {} )
    property Item row: null

    function openFor( plugin, row, x, y )
    {
      row_menu.plugin = plugin
      row_menu.row = row
      let entries = [ { action: "info", text: qsTr( "Info" ), icon: "info" } ]
      if( mini_app_starter.waysOf( plugin ).length > 0 )
        //: A button: the verb.
        entries.push( { action: "start", text: qsTr( "Start" ), icon: "play" } )
      row_menu.entries = entries
      row_menu.popupAt( row, x, y )
    }

    onTriggered: function( action )
    {
      if( action === "info" )
        apps_screen.openTool( "MiniAppInfoScreen.qml", { pluginId: row_menu.plugin.id } )
      else if( action === "start" )
        apps_screen.start( row_menu.plugin, row_menu.row )
    }
  }

  ConfirmDialog
  {
    id: games_off_dialog
    objectName: "appsGamesOffDialog"
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min( parent.width * 0.9, 340 )
    //: The question before all the games are turned off while some are in progress.
    heading: qsTr( "Turn games off?" )
    actions: ConfirmAction
    {
      text: qsTr( "Turn off" )
      accessibleName: qsTr( "Turn games off" )
      destructive: true
      onTriggered: pluginController.setGamesOn( false )
    }

    PlainLabel
    {
      objectName: "appsGamesOffQuestion"
      width: parent.width
      wrapMode: Text.WordWrap
      text: qsTr( "The games in progress end for everybody." )
    }
  }

  FileDialog
  {
    id: bundle_file_dialog
    title: qsTr( "Choose a Mini App" )
    nameFilters: [ qsTr( "BeeBEEP Mini Apps (*.beebundle)" ) ]
    onAccepted: apps_screen.installFile( selectedFile )
  }

  Connections
  {
    target: pluginController
    function onBundleInstallFinished( result )
    {
      if( apps_screen.installState !== "installing" )
        return
      apps_screen.installResult = result
      install_reveal_timer.interval = Math.max( 0, 600 - ( Date.now() - apps_screen.installStartedAt ) )
      install_reveal_timer.start()
    }
  }

  Timer
  {
    id: install_reveal_timer
    onTriggered:
    {
      apps_screen.installState = "done"
      const said = apps_screen.installResult.ok ? apps_screen.installResult.message
                                                : qsTr( "Not installed" ) + ". " + apps_screen.installResult.message
      apps_screen.Accessible.announce( said, Accessible.Polite )
    }
  }

  LeaveGameDialog
  {
    id: leave_alone_dialog
    property string sessionId: ""
    anchors.centerIn: parent
    width: Math.min( apps_screen.width * 0.9, 340 )
    alone: true
    onLeft: pluginController.endSession( leave_alone_dialog.sessionId )
  }

  ConfirmDialog
  {
    id: end_dialog
    property string sessionId: ""
    anchors.centerIn: parent
    width: Math.min( apps_screen.width * 0.9, 320 )
    heading: qsTr( "End session" )
    actions: ConfirmAction
    {
      text: qsTr( "End session" )
      accessibleName: qsTr( "End the session for everybody" )
      destructive: true
      onTriggered: pluginController.endSession( end_dialog.sessionId )
    }

    Label
    {
      textFormat: Text.PlainText
      width: parent.width
      wrapMode: Text.WordWrap
      text: qsTr( "End this session for everybody?" )
    }
  }
}
