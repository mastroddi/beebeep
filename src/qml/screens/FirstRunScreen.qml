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

// Shown by Main.qml instead of Shell whenever
// appController.localProfileConfigured is false. **First a page of its
// own** (step 0, Signal's first start, one action per screen): the bee,
// "Welcome to BeeBEEP", a filled "Get started" and, on a computer, an
// outlined "Restore from a backup file..." under it -- a new computer's
// backup is offered before anything is chosen (RestoreBackupFlow.qml). It
// is no step of the counter, as a splash is not; Back on step 1 returns to
// it. Then in two steps where the
// network is recognised: who you are, then where you are using BeeBEEP
// (NetworkQuestion.qml in its welcome mode), counted "1 of 2" / "2 of 2"
// as the network question counts its pages. Step 1 is a blocking,
// one-time review of the identity Core auto-suggested
// (LocalUserStore::loadOrCreate(), see its own class comment), no "skip
// for now" option: the avatar on a faint honeycomb, its letters following
// the name as it is typed, a row of swatches, the name, the 5.x import,
// "Advanced options", and "Next" pinned at the bottom, full width, the
// content scrolling above it -- WhatsApp's and Telegram's first start. Step 2's answer, a place tapped (or "I don't
// know", "Later"), is "Get started"; where there is no step 2, step 1's
// button is. Getting started always calls both updateProfile() (only
// actually persists/pushes if the display name was in fact edited from the
// suggested default -- see Core::updateLocalProfile()'s own no-op
// behavior) and confirmLocalProfile() (unconditionally, so accepting every
// default as-is still dismisses this screen for good -- see its own doc
// comment on why that has to be a separate persisted decision), passing
// the network password typed under "Advanced options" along: saved as
// Settings > Network saves it, with its switch on, before the profile is
// confirmed -- and so before anything is heard or sent, since CoreServices
// starts nothing until this screen confirms on a genuine first run.
// **Nobody chooses a database password**: the only password a person types
// by hand is the network password. Main.qml's Loader reacts to localProfileConfigured
// flipping true and swaps to Shell on its own; this screen does not
// navigate anywhere itself.
Item
{
  id: first_run_screen


  // Staged like the display-name field below, applied only once "Get
  // started" is pressed -- see AvatarPicker.qml's own comment on why
  // colorHex/colorPicked() exist instead of AvatarPicker writing straight
  // through.
  property string selectedColorHex: appController.localColorHex

  // Start at login (where the system has it) and the network password live
  // under a closed "Advanced options" toggle, on every platform: rarely
  // touched -- folded away, "Get started" fits the first screenful on a
  // phone-sized window.
  property bool advancedOptionsExpanded: false
  // Already on, or as the portable copy and the administrator say; applied at "Get started".
  // **Deliberately the screen's, not the row's**: the panel is usually never opened, and the default must reach the system all the same.
  property bool startAtLoginWanted: startAtLogin.defaultOn

  /** The welcome's step: 0, the first look (no step of the counter); 1, the name; 2, where you are. */
  property int step: 0
  /** Read once as the welcome opens: the system calls every network here private (Windows), so nothing is asked. */
  property bool systemAnswered: false
  /** Two steps where the network is recognised and the system answered nothing; one otherwise. */
  readonly property int stepCount: networkController.recognisesNetworks && !first_run_screen.systemAnswered ? 2 : 1
  /** What step 2 shows of the networks, read as it opens (NetworkController::firstLook()). */
  property var firstLook: ( {} )

  onStepChanged: if( first_run_screen.step === 2 ) first_run_screen.firstLook = networkController.firstLook()

  // The console's gui_show reaches this screen as "first-start" (debug
  // connections only, for the screenshots): it sets advancedOptionsExpanded
  // above, nothing else. Gone with this screen when the Shell replaces it.
  // Windows asks about BeeBEEP at its first listen, right after this screen, and while it asks the screen is dimmed and nothing
  // else can be read: so it is said here, under the last button. In the prompt's own word for the program, not its file's.
  // macOS's line says "may": an app already answered is never asked again. It asks after "Get started", about local networks
  // and, when its firewall is on, about incoming connections -- one or two questions -- with the button "Allow".
  readonly property string systemQuestionNote: networkController.firewallPromptComes
    //: The operating system's own words: use what that system shows in this language.
    ? qsTr( "Windows will now ask whether %1 may use the network: choose Allow." ).arg( Qt.application.name )
    : networkController.localNetworkPromptComes
      //: The operating system's own words: use what that system shows in this language.
      ? qsTr( "macOS may ask one or two questions about %1, on local networks and on incoming connections: choose Allow each time, or %1 finds nobody." ).arg( Qt.application.name )
      : ""

  Component.onCompleted:
  {
    consoleGuiController.firstStartScreen = first_run_screen
    networkController.readFirewallBeforeListening()
    if( networkController.recognisesNetworks )
      first_run_screen.systemAnswered = networkController.firstLook().answeredBySystem === true
  }

  // Only the name BeeBEEP suggests gets a capital first letter -- it comes
  // from the OS account ("mastro"). Whatever the user types instead is
  // saved exactly as typed: someone who wants a lowercase name keeps it.
  function capitalizedFirstLetter( text )
  {
    return text.length > 0 ? text.charAt( 0 ).toLocaleUpperCase() + text.slice( 1 ) : text
  }

  // The network's answer first ("Private", "Public", "Later"; empty where
  // none is asked): it waits for the networks the first look finds, once
  // the profile confirmed opens the database.
  function getStarted( network_answer )
  {
    if( appController.nameProblem( display_name_row.text ).length > 0 )
      return

    if( network_answer.length > 0 )
      networkController.answerFirstRun( network_answer )

    if( startAtLogin.available )
      startAtLogin.setOn( first_run_screen.startAtLoginWanted )

    appController.updateProfile(
      display_name_row.text,
      appController.localFirstName,
      appController.localLastName,
      appController.localEmail,
      appController.localPhoneNumber,
      appController.localLocation,
      appController.localInfo,
      first_run_screen.selectedColorHex,
      appController.localBirthDate
    )
    // The screen holds the value, folded or not; the administrator's password, when given, is in force already.
    appController.confirmLocalProfile( appController.networkPasswordFromAdministrator ? "" : network_password_row.text )
  }

  // The network password was not kept (the data folder's store refused it): nothing was confirmed and nothing
  // started. Back to the field, which says why -- never a start sealed by a password nobody kept.
  Connections
  {
    target: appController
    function onFirstRunNetworkPasswordNotSaved()
    {
      first_run_screen.step = 1
      first_run_screen.advancedOptionsExpanded = true
      //: Under the first run's network password: the data folder's store refused it; nothing started.
      network_password_row.errorText = qsTr( "The network password could not be saved in the data folder. Check the free space and that the folder can be written to, then try again." )
      network_password_row.field.forceActiveFocus()
      network_password_row.Accessible.announce( network_password_row.errorText, Accessible.Assertive )
    }
  }

  // The screen's safe area, read on this full-size sibling, never on the
  // root: a reader may not be an ancestor of another (the pinned bar reads
  // its own), or the one below copies the one above's stale zero when the
  // screen enters the window.
  Item
  {
    id: first_run_safe_area
    anchors.fill: parent
  }

  // Step 0, the first look: the bee and the welcome in the middle, the two
  // ways on at the bottom, the filled one first -- read and reached by Tab
  // in that order. Get started has the focus as the page comes up, so Enter
  // goes on.
  Item
  {
    id: start_page
    objectName: "firstRunStartPage"
    anchors.fill: parent
    anchors.leftMargin: 16 + first_run_safe_area.SafeArea.margins.left
    anchors.rightMargin: 16 + first_run_safe_area.SafeArea.margins.right
    anchors.topMargin: 12 + first_run_safe_area.SafeArea.margins.top
    anchors.bottomMargin: 16 + first_run_safe_area.SafeArea.margins.bottom
    visible: first_run_screen.step === 0

    // After the step's swap, once the page left behind has let its focus go.
    onVisibleChanged: if( visible ) Qt.callLater( start_button.forceActiveFocus )
    Component.onCompleted: if( visible ) start_button.forceActiveFocus()

    ColumnLayout
    {
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.top: parent.top
      anchors.bottom: start_buttons.top
      spacing: 16

      Item { Layout.fillHeight: true }

      Image
      {
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: 96
        Layout.preferredHeight: 96
        source: theme.dark ? "qrc:/icons/beebeep-dark.svg" : "qrc:/icons/beebeep.svg"
        sourceSize: Qt.size( 96 * Screen.devicePixelRatio, 96 * Screen.devicePixelRatio )
        fillMode: Image.PreserveAspectFit
        Accessible.ignored: true
      }

      PlainLabel
      {
        objectName: "welcomeTitle"
        Layout.fillWidth: true
        text: qsTr( "Welcome to %1" ).arg( Qt.application.name )
        font.weight: Font.ExtraBold
        font.pointSize: theme.fontSizeBody + 7
        color: theme.textPrimaryColor
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        Accessible.role: Accessible.Heading
        Accessible.name: text
      }

      Item { Layout.fillHeight: true }
    }

    ColumnLayout
    {
      id: start_buttons
      anchors.horizontalCenter: parent.horizontalCenter
      anchors.bottom: parent.bottom
      width: Math.min( parent.width, 480 )
      spacing: 8

      ActionButton
      {
        id: start_button
        objectName: "firstRunStartButton"
        Layout.fillWidth: true
        implicitHeight: 48
        wide: true
        kind: "filled"
        text: qsTr( "Get started" )
        onClicked: first_run_screen.step = 1
      }

      ActionButton
      {
        objectName: "firstRunRestoreButton"
        Layout.fillWidth: true
        implicitHeight: 48
        wide: true
        kind: "outlined"
        visible: appActions.backupAvailable // a computer's: a phone's BeeBEEP has no backup yet
        iconName: appActions.restoreBackup.iconName
        text: appActions.restoreBackup.text
        onClicked: first_run_restore_flow.start()
      }
    }
  }

  // Full-screen and outside Shell, so this screen takes the safe-area
  // insets itself: left/right as a margin on the Flickable, the top inside
  // the scrolled content so the background still reaches the edge; the
  // pinned bar keeps clear of the bottom and the sides by itself. Read on
  // first_run_safe_area, never on the column the margin positions (a
  // binding loop). **The way on is pinned, never scrolled away**: an import row or
  // the database password grows the content past a short window, and a
  // "Next" scrolled below the edge left nothing to show there was more.
  // The content scrolls above it, a visible scroll bar on a desktop while
  // it overflows.
  Flickable
  {
    id: flickable
    objectName: "firstRunFlickable"
    anchors.top: parent.top
    anchors.bottom: step_one_bar.top
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.leftMargin: first_run_safe_area.SafeArea.margins.left
    anchors.rightMargin: first_run_safe_area.SafeArea.margins.right
    visible: first_run_screen.step === 1
    contentWidth: width
    contentHeight: Math.max( height, content_column.implicitHeight + content_column.verticalMargins )
    boundsBehavior: Flickable.StopAtBounds
    clip: true

    // **The options opened by a click come into sight**: below the fold they
    // showed only the top of their first card, cut by Next, and the person
    // had to guess there was more. Once the opened cards are laid out the
    // page scrolls just enough for the last of them to end above the pinned
    // bar, never so far that the toggle itself leaves the top. Only for the
    // click: a state set from outside (the screenshots) scrolls nothing.
    property bool revealAdvancedPending: false

    function revealAdvancedOptions()
    {
      const last_section = network_password_section.visible ? network_password_section : start_at_login_section
      if( !last_section.visible )
        return
      const toggle_top = advanced_options_toggle.mapToItem( content_column, 0, 0 ).y + content_column.y - 8
      const section_bottom = last_section.mapToItem( content_column, 0, last_section.height ).y + content_column.y + 12
      const most = Math.max( 0, contentHeight - height )
      const wanted = Math.min( section_bottom - height, toggle_top, most )
      if( wanted > contentY )
        contentY = wanted
    }

    onContentHeightChanged: if( revealAdvancedPending ) Qt.callLater( revealAdvancedOptions )

    // How long after the click the layout may still grow (the cards, the wrapped help line): then the page is the person's again.
    Timer
    {
      id: reveal_window
      interval: 500
      onTriggered: flickable.revealAdvancedPending = false
    }

    ScrollBar.vertical: PageScrollBar
    {
      objectName: "firstRunScrollBar"
      flickable: flickable
    }

    /**
     * The avatar large while step 1 fits with it, the network question's slack kept; smaller only when it would not
     * (a long language with the 5.x import's row, a short window). **Deliberately set, never bound, and measured at the
     * large size**, as the question's hexagon: a small avatar's room is added back, so the measure does not move with
     * the choice, and it is read once the layout settled.
     */
    function fitTheAvatar()
    {
      const added_back = first_run_avatar.large ? 0 : first_run_avatar.largeExtraHeight
      const needed = content_column.implicitHeight + content_column.verticalMargins + added_back
      first_run_avatar.large = needed + network_question.fitSlack <= flickable.height
    }

    onHeightChanged: Qt.callLater( flickable.fitTheAvatar )

    Connections
    {
      target: content_column
      function onImplicitHeightChanged() { Qt.callLater( flickable.fitTheAvatar ) }
    }

    ColumnLayout
    {
      id: content_column

      readonly property real verticalMargins: 12 + 10 + first_run_safe_area.SafeArea.margins.top

      x: 16
      y: 12 + first_run_safe_area.SafeArea.margins.top
      width: parent.width - 32
      height: flickable.contentHeight - verticalMargins
      spacing: 10

      // Step 1: Back and the counter, the title, the avatar and its colour, the name, the import, the advanced options; Next
      // under it, pinned.
      ColumnLayout
      {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 10

        // Back to the first look at the left, the counter centred, on a row as tall as step 2's: it stays put
        // between the steps.
        Item
        {
          Layout.fillWidth: true
          implicitHeight: theme.touchTargetSize

          ActionButton
          {
            id: step_one_back
            objectName: "firstRunBack"
            anchors.left: parent.left
            anchors.leftMargin: -leftPadding
            anchors.verticalCenter: parent.verticalCenter
            kind: "text"
            iconName: "chevron-left"
            mirrorInRtl: true
            text: qsTranslate( "NetworkQuestion", "Back" )
            onClicked: first_run_screen.step = 0
          }

          StepCounter
          {
            objectName: "firstRunStep"
            anchors.centerIn: parent
            visible: first_run_screen.stepCount > 1
            text: qsTr( "%1 of %2" ).arg( 1 ).arg( first_run_screen.stepCount )
            current: 0
            done: [ false, false ]
            oneColor: true
          }
        }

        // The step's title: the welcome itself is the first look's.
        Label
        {
          objectName: "firstRunProfileTitle"
          textFormat: Text.PlainText
          Layout.fillWidth: true
          text: qsTr( "Choose how others will see you." )
          font.weight: Font.Bold
          font.pointSize: theme.fontSizeBody + 2
          color: theme.textPrimaryColor
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.WordWrap
          Accessible.role: Accessible.Heading
          Accessible.name: text
        }

        AvatarPicker
        {
          id: first_run_avatar
          objectName: "firstRunAvatarPicker"
          Layout.alignment: Qt.AlignHCenter
          avatarSize: 92
          swatchesShown: true
          spacing: 0
          displayName: display_name_row.text
          colorHex: first_run_screen.selectedColorHex
          onColorPicked: function( hex ) { first_run_screen.selectedColorHex = hex }
        }

        // **Every child below either fills the width or is narrow by design**
        // (AvatarPicker, the toggle): a Layout pins a child without
        // Layout.fillWidth to its implicit width and treats that as the
        // column's minimum, so one label wider than the column made every
        // wrapped Label here lay out past the window's right edge.
        SettingsSection
        {
          Layout.fillWidth: true

          FieldRow
          {
            id: display_name_row
            objectName: "firstRunDisplayNameRow"
            label: qsTr( "Display name" )
            text: first_run_screen.capitalizedFirstLetter( appController.localDisplayName )
            errorText: appController.nameProblem( text )
            field.onAccepted: if( get_started_button.enabled ) get_started_button.clicked() // Enter goes on, as Next would
          }
        }

        // An old BeeBEEP 5.x installation on this computer:
        // legacyImportController already put its name, color and picture
        // into the fields above; the contacts and groups follow right
        // after "Get started" unless switched off here. One row, not a
        // card of its own: where the old data lives is on the import screen
        // in the settings. Never shown on a phone or in a build without the
        // bridge, nor for an installation that holds nothing to import.
        SettingsSection
        {
          Layout.fillWidth: true
          visible: legacyImportController.importOffered

          SettingsRow
          {
            objectName: "firstRunImportRow"
            iconName: "arrow-down"
            // Three short words plus the version: with the switch beside it
            // either line wraps past that, and a wrapped line costs the
            // height this row is meant to save.
            // **The version never breaks inside itself** ("5.8.6-1555-" / "p95"): a word joiner after each of its
            // hyphens, zero-width and drawn by no font, forbids the break there; the hyphen stays the font's own.
            //: %1 is '5.x'.
            title: qsTr( "Import BeeBEEP %1" ).arg( legacyImportController.programVersion.replace( /-/g, "-\u2060" ) )
            subtitle: qsTr( "%1, %2" )
                        .arg( qsTr( "%n contact(s)", "", legacyImportController.userCount ) )
                        .arg( qsTr( "%n group(s)", "", legacyImportController.groupCount ) )
            showDivider: false
            trailing: ToggleSwitch
            {
              //: %1 is '5.x'.
              Accessible.name: qsTr( "Import BeeBEEP %1" ).arg( legacyImportController.programVersion ) // the row's title: the switch has no text of its own
              checked: legacyImportController.importAtFirstStart
              onToggled: legacyImportController.importAtFirstStart = checked
            }
          }
        }

        AbstractButton
        {
          id: advanced_options_toggle
          objectName: "advancedOptionsToggle"
          Layout.alignment: Qt.AlignHCenter
          // In the Tab order, between the name and Next, as it is read: by keys alone it was out of reach.
          focusPolicy: Qt.StrongFocus
          padding: 6
          Accessible.role: Accessible.Button
          Accessible.name: qsTr( "Advanced options" )
          Accessible.checkable: true // the state said once, as checked: the name stays the same
          Accessible.checked: first_run_screen.advancedOptionsExpanded
          Accessible.focusable: true
          Accessible.onPressAction: advanced_options_toggle.clicked()
          Accessible.onToggleAction: advanced_options_toggle.clicked()
          Keys.onReturnPressed: advanced_options_toggle.clicked()
          Keys.onEnterPressed: advanced_options_toggle.clicked()
          onClicked:
          {
            first_run_screen.advancedOptionsExpanded = !first_run_screen.advancedOptionsExpanded
            if( first_run_screen.advancedOptionsExpanded )
            {
              flickable.revealAdvancedPending = true
              reveal_window.restart()
              Qt.callLater( flickable.revealAdvancedOptions ) // the content may already be tall enough: no height change to wait for
            }
            else
            {
              // Folded by the person: the click's reveal is over, and a state set from outside right after scrolls nothing.
              flickable.revealAdvancedPending = false
              reveal_window.stop()
            }
          }

          // The keyboard's focus (a tap never gives it), as on the settings rows.
          background: Rectangle
          {
            radius: 4
            color: "transparent"
            border.width: 2
            border.color: theme.accentColor
            visible: advanced_options_toggle.visualFocus
          }

          contentItem: RowLayout
          {
            spacing: 6

            Label
            {
              textFormat: Text.PlainText
              text: qsTr( "Advanced options" ) // fits: two words, on a phone too
              font.weight: Font.DemiBold
              color: advanced_options_toggle.pressed ? theme.accentStrongColor : theme.accentColor
            }

            Icon
            {
              name: "chevron-down"
              size: 16
              color: advanced_options_toggle.pressed ? theme.accentStrongColor : theme.accentColor
              rotation: first_run_screen.advancedOptionsExpanded ? 180 : 0

              Behavior on rotation { NumberAnimation { duration: 150 } }
            }
          }
        }

        SettingsSection
        {
          id: start_at_login_section
          Layout.fillWidth: true
          visible: startAtLogin.available && first_run_screen.advancedOptionsExpanded

          StartAtLoginRow
          {
            objectName: "firstRunStartAtLoginRow"
            showDivider: false
            switchOn: first_run_screen.startAtLoginWanted
            onSwitched: function( on ) { first_run_screen.startAtLoginWanted = on }
          }
        }

        // The network password: the one password a person types by hand. Saved at "Get started" through
        // Settings > Network's road, its switch on, before anything is heard or sent. Hidden when the
        // administrator gives it (--network-password-file).
        SettingsSection
        {
          id: network_password_section
          Layout.fillWidth: true
          visible: first_run_screen.advancedOptionsExpanded && !appController.networkPasswordFromAdministrator
          title: qsTr( "Network password" )

          FieldRow
          {
            id: network_password_row
            objectName: "firstRunNetworkPasswordRow"
            field.onAccepted: if( get_started_button.enabled ) get_started_button.clicked() // Enter goes on, as from the name
            accessibleName: qsTr( "Network password" ) // the card's title; the label is a help sentence
            label: qsTr( "The password shared by every BeeBEEP on your network, if it has one. Leave it empty otherwise." )
            //: The hint of a field that may stay empty.
            placeholderText: qsTr( "Optional" ) // the line above says what leaving it empty does
            secret: true

            // A new attempt is being typed: the refusal of the last one is no longer news.
            Connections
            {
              target: network_password_row.field
              function onTextChanged() { network_password_row.errorText = "" }
            }
          }

          PasswordMeter
          {
            id: first_run_password_meter
            objectName: "firstRunNetworkPasswordMeter"
            password: network_password_row.text
            wanted: network_password_row.text.trim().length > 0 // empty is "no password": no minimum to reach
          }
        }

        Item { Layout.fillHeight: true; Layout.minimumHeight: 0 }
      }
    }
  }

  // Step 1's way on, pinned at the bottom, full width: Next to the
  // question, or Get started where no network is asked. After the content
  // in the tree, so Tab reaches it last, as it is seen.
  PinnedActionBar
  {
    id: step_one_bar
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    visible: first_run_screen.step === 1
    height: implicitHeight
    note: first_run_screen.stepCount > 1 ? "" : first_run_screen.systemQuestionNote

    ActionButton
    {
      id: get_started_button
      objectName: "getStartedButton"
      Layout.fillWidth: true
      implicitHeight: 48
      wide: true
      kind: "filled"
      text: first_run_screen.stepCount > 1 ? qsTr( "Next" ) : qsTr( "Get started" )
      Accessible.description: step_one_bar.note
      enabled: display_name_row.errorText.length === 0 && !first_run_password_meter.belowMinimum
      onClicked:
      {
        if( first_run_screen.stepCount > 1 )
          first_run_screen.step = 2
        else
          first_run_screen.getStarted( "" )
      }
    }
  }

  // Step 2: where you are -- the network question, answered before
  // anything is heard or sent. A place tapped is Get started; Back at its
  // top left returns to step 1. It scrolls on its own, its ways out pinned
  // at its bottom.
  NetworkQuestion
  {
    id: network_question
    objectName: "firstRunNetworkQuestion"
    anchors.fill: parent
    anchors.leftMargin: first_run_safe_area.SafeArea.margins.left
    anchors.rightMargin: first_run_safe_area.SafeArea.margins.right
    anchors.topMargin: first_run_safe_area.SafeArea.margins.top
    anchors.bottomMargin: first_run_safe_area.SafeArea.margins.bottom
    visible: first_run_screen.step === 2
    welcome: true
    note: first_run_screen.systemQuestionNote
    stepText: qsTr( "%1 of %2" ).arg( 2 ).arg( first_run_screen.stepCount )
    stepIndex: 1
    stepsDone: [ true, false ]
    colorIndex: 0
    networkKind: first_run_screen.firstLook.kind || ""
    networkName: first_run_screen.firstLook.name || ""
    networkRange: first_run_screen.firstLook.range || ""
    onAnswered: function( category )
    {
      // A phone recognises its Wi-Fi by its name, which needs the precise location: asked only now, for a private one --
      // public is what an unrecognised network already is.
      if( category === "Private" && wifiNameAccess.available && wifiNameAccess.state !== "readable" )
        wifi_name_dialog.open()
      else
        first_run_screen.getStarted( category )
    }
    onPutOff: first_run_screen.getStarted( "Later" )
    onBackRequested:
    {
      network_question.reset()
      first_run_screen.step = 1
    }
  }

  // The name not readable after all (refused, approximate, the location off): **no answer at all**, never Public -- an
  // answer waits for the network the first look finds, and a grant later would hand it to whatever Wi-Fi the phone is on
  // then. The Wi-Fi stays unidentified, so public, and the line saying why waits for the Shell (wifiNameAccess's notice).
  function startWithoutWifiName( state )
  {
    wifiNameAccess.noteNotRead( state )
    first_run_screen.getStarted( "" )
  }

  WifiNameDialog
  {
    id: wifi_name_dialog
    objectName: "firstRunWifiNameDialog"
    /** Continue was pressed: the system's answer decides how the welcome goes on. */
    property bool waiting: false
    anchors.centerIn: parent
    width: Math.min( first_run_screen.width * 0.9, 360 )
    closePolicy: Popup.CloseOnEscape
    onContinued:
    {
      wifi_name_dialog.waiting = true
      wifiNameAccess.request()
    }
    onRejected: first_run_screen.startWithoutWifiName( "refused" )
  }

  Connections
  {
    target: wifiNameAccess
    enabled: wifi_name_dialog.waiting
    function onAnswered( state )
    {
      wifi_name_dialog.waiting = false
      if( state === "readable" )
        first_run_screen.getStarted( "Private" )
      else
        first_run_screen.startWithoutWifiName( state )
    }
  }

  RestoreBackupFlow { id: first_run_restore_flow; objectName: "firstRunRestoreBackupFlow" }
}
