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
// is no page of the counter, as a splash is not. **Then a wizard of two or
// three pages, one question each** (WhatsApp's and Telegram's first start,
// Back on every page, the counter under each title):
// 1. who you are: the avatar on a faint honeycomb, its letters following
//    the name as it is typed, a row of swatches, the display name Core
//    suggested (LocalUserStore::loadOrCreate()), then the first and last
//    name, both optional, with a line on who sees them;
// 2. the network password and, on a computer, "Start BeeBEEP when you log
//    in";
// 3. only where an old BeeBEEP 5.x installation holds something: its
//    import.
// **A page with nothing to show is no page**: the administrator gives the
// password on a phone, and the wizard is page 1 alone, with no counter. The
// way on is pinned at the bottom, full width, the content scrolling above
// it: "Next", "Get started" on the last page -- valid with everything
// empty, the display name never being so. **No question about the
// network**: BeeBEEP judges no network. Getting started always calls both
// updateProfile() (only actually persists/pushes what was in fact edited
// -- see Core::updateLocalProfile()'s own no-op behavior) and
// confirmLocalProfile() (unconditionally, so accepting every default as-is
// still dismisses this screen for good -- see its own doc comment on why
// that has to be a separate persisted decision), passing the network
// password typed on page 2 along: saved as Settings > Office saves it, with
// its switch on, before the profile is confirmed -- and so before anything
// is heard or sent, since CoreServices starts nothing until this screen
// confirms on a genuine first run. **Nobody chooses a database password**:
// the only password a person types by hand is the network password.
// Main.qml's Loader reacts to localProfileConfigured flipping true and
// swaps to Shell on its own; this screen does not navigate anywhere itself.
Item
{
  id: first_run_screen

  /** The first or the last name's field, staged on the screen; shown in one of page 1's two places. */
  component NameFieldRow: FieldRow
  {
    required property bool first
    required property bool shown

    visible: shown
    objectName: shown ? ( first ? "firstRunFirstNameRow" : "firstRunLastNameRow" ) : ""
    label: first ? qsTr( "First name" ) : qsTr( "Last name" )
    maximumLength: first ? appController.maxFirstNameLength : appController.maxLastNameLength
    text: first ? first_run_screen.firstName : first_run_screen.lastName
    field.onTextEdited: if( first ) first_run_screen.firstName = text; else first_run_screen.lastName = text
    field.onAccepted: if( wizard_button.enabled ) wizard_button.clicked() // Enter goes on, as from the display name
  }

  // Staged like the display-name field below, applied only once "Get
  // started" is pressed -- see AvatarPicker.qml's own comment on why
  // colorHex/colorPicked() exist instead of AvatarPicker writing straight
  // through.
  property string selectedColorHex: appController.localColorHex
  // The first and last name, staged as the colour is: empty on a genuine first run, the 5.x import's when it brought them.
  // **Deliberately the screen's, not the fields'**: the fields stand in one of two places (above or under the display name), and
  // a page left and come back to keeps what was typed.
  property string firstName: appController.localFirstName
  property string lastName: appController.localLastName
  // The display name as the person typed it, once they did: nothing proposed replaces it from then on.
  property bool displayNameTyped: false
  property string typedDisplayName: ""
  // Already on, or as the portable copy and the administrator say; applied at "Get started".
  // **Deliberately the screen's, not the row's**: page 2 may never be shown, and the default must reach the system all the same.
  property bool startAtLoginWanted: startAtLogin.defaultOn

  /** The page: 0, the first look; 1, who you are; 2, the network password; 3, the 5.x import. */
  property int step: 0

  /** The administrator's rule proposes the first and last name as the display name: it follows them, as typed, under them. */
  readonly property bool nameFromFullName: appController.displayNameSource === "fullname"
  /** Page 2 holds the password, unless the administrator gives it, and start at login where the system has it. */
  readonly property bool networkPageShown: !appController.networkPasswordFromAdministrator || startAtLogin.available
  /** The wizard's pages in order, page 1 always. */
  readonly property var pages: [ 1 ].concat( networkPageShown ? [ 2 ] : [] ).concat( legacyImportController.importOffered ? [ 3 ] : [] )
  readonly property int pageIndex: pages.indexOf( step )
  readonly property bool onLastPage: pageIndex === pages.length - 1

  // The console's gui_show reaches this screen as "first-start" (debug
  // connections only, for the screenshots): it shows a page through
  // showPage(), nothing else. Gone with this screen when the Shell replaces it.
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
  }

  /** The name the administrator's full-name rule makes, in its order: what Core makes of the same two at "Get started". */
  function fullName()
  {
    const first = first_run_screen.firstName.trim()
    const last = first_run_screen.lastName.trim()
    const parts = appController.fullNameOrder === "lastFirst" ? [ last, first ] : [ first, last ]
    return parts.filter( function( part ) { return part.length > 0 } ).join( " " )
  }

  /** The page after this one; on the last, nothing. */
  function goNext()
  {
    if( !first_run_screen.onLastPage )
      first_run_screen.step = first_run_screen.pages[ first_run_screen.pageIndex + 1 ]
  }

  /** The console's "first-start": page shows that page when this installation has it (0, the first look, always); false otherwise. */
  function showPage( page )
  {
    if( page !== 0 && first_run_screen.pages.indexOf( page ) < 0 )
      return false
    first_run_screen.step = page
    return true
  }

  /** The page before this one; from page 1, the first look. */
  function goBack()
  {
    first_run_screen.step = first_run_screen.pageIndex > 0 ? first_run_screen.pages[ first_run_screen.pageIndex - 1 ] : 0
  }

  function getStarted()
  {
    if( !appController.displayNameLocked && appController.nameProblem( display_name_row.text ).length > 0 )
      return

    if( startAtLogin.available )
      startAtLogin.setOn( first_run_screen.startAtLoginWanted )

    appController.updateProfile(
      display_name_row.text,
      first_run_screen.firstName.trim(),
      first_run_screen.lastName.trim(),
      appController.localEmail,
      appController.localPhoneNumber,
      appController.localLocation,
      appController.localInfo,
      first_run_screen.selectedColorHex,
      appController.localBirthDate
    )
    // The screen holds the value, shown or not; the administrator's password, when given, is in force already.
    appController.confirmLocalProfile( appController.networkPasswordFromAdministrator ? "" : network_password_row.text )
  }

  // The network password was not kept (the data folder's store refused it): nothing was confirmed and nothing
  // started. Back to the field, which says why -- never a start sealed by a password nobody kept.
  Connections
  {
    target: appController
    function onFirstRunNetworkPasswordNotSaved()
    {
      first_run_screen.step = 2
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
        panelHeight: 48
        folds: true
        wide: true
        kind: "filled"
        text: qsTr( "Get started" )
        onClicked: first_run_screen.step = 1
      }

      ActionButton
      {
        objectName: "firstRunRestoreButton"
        Layout.fillWidth: true
        panelHeight: 48
        folds: true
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
  // binding loop). **The way on is pinned, never scrolled away**: a long
  // language or a short window grows a page past its height, and a "Next"
  // scrolled below the edge left nothing to show there was more. The page
  // scrolls above it, a visible scroll bar on a desktop while it overflows.
  Flickable
  {
    id: flickable
    objectName: "firstRunFlickable"
    anchors.top: parent.top
    anchors.bottom: wizard_bar.top
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.leftMargin: first_run_safe_area.SafeArea.margins.left
    anchors.rightMargin: first_run_safe_area.SafeArea.margins.right
    visible: first_run_screen.step > 0
    contentWidth: width
    contentHeight: Math.max( height, content_column.implicitHeight + content_column.verticalMargins )
    boundsBehavior: Flickable.StopAtBounds
    clip: true

    ScrollBar.vertical: PageScrollBar
    {
      objectName: "firstRunScrollBar"
      flickable: flickable
    }

    /** The room kept free below the content before the avatar shrinks. */
    readonly property int fitSlack: 12

    /**
     * The avatar large while page 1 fits with it, a slack kept; smaller only when it would not
     * (a long language with the full-name rule, a short window). **Deliberately set, never bound, and measured at the
     * large size**: a small avatar's room is added back, so the measure does not move with
     * the choice, and it is read once the layout settled. Only on page 1, the one that holds it.
     */
    function fitTheAvatar()
    {
      if( first_run_screen.step !== 1 )
        return
      const added_back = first_run_avatar.large ? 0 : first_run_avatar.largeExtraHeight
      const needed = content_column.implicitHeight + content_column.verticalMargins + added_back
      first_run_avatar.large = needed + flickable.fitSlack <= flickable.height
    }

    onHeightChanged: Qt.callLater( flickable.fitTheAvatar )

    Connections
    {
      target: content_column
      function onImplicitHeightChanged() { Qt.callLater( flickable.fitTheAvatar ) }
    }

    // Each page starts at its top: the one left behind may have been scrolled.
    Connections
    {
      target: first_run_screen
      function onStepChanged() { flickable.contentY = 0; Qt.callLater( flickable.fitTheAvatar ) }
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

      // Every page: Back at the left, the title, the counter; then the page's own cards; the way on under it, pinned.
      // **Every child below either fills the width or is narrow by design**
      // (AvatarPicker, Back): a Layout pins a child without
      // Layout.fillWidth to its implicit width and treats that as the
      // column's minimum, so one label wider than the column made every
      // wrapped Label here lay out past the window's right edge.
      Item
      {
        Layout.fillWidth: true
        implicitHeight: theme.touchTargetSize

        ActionButton
        {
          id: wizard_back
          objectName: "firstRunBack"
          anchors.left: parent.left
          anchors.leftMargin: -leftPadding
          anchors.verticalCenter: parent.verticalCenter
          kind: "text"
          iconName: "chevron-left"
          mirrorInRtl: true
          text: qsTr( "Back" )
          onClicked: first_run_screen.goBack()
        }
      }

      // The page's title and, tight under it, where the person is: one heading, read as one.
      ColumnLayout
      {
        Layout.fillWidth: true
        spacing: 2

          // The page's title: the welcome itself is the first look's. Page 3's is the old program's name and version, no
          // sentence: nothing to translate.
          Label
          {
            id: page_title
            objectName: "firstRunPageTitle"
            textFormat: Text.PlainText
            Layout.fillWidth: true
            visible: text.length > 0
            text: first_run_screen.step === 1 ? qsTr( "Choose how others will see you." )
                : first_run_screen.step === 2 ? ( appController.networkPasswordFromAdministrator ? "" : qsTr( "Network password" ) )
                : first_run_screen.step === 3 ? "%1 %2".arg( Qt.application.name ).arg( legacyImportController.programVersion )
                : ""
            font.weight: Font.Bold
            font.pointSize: theme.fontSizeBody + 2
            color: theme.textPrimaryColor
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            Accessible.role: Accessible.Heading
            Accessible.name: text
          }

          // Where the person is, under the title; not on a wizard of one page.
          PlainLabel
          {
            objectName: "firstRunPageCounter"
            Layout.fillWidth: true
            visible: first_run_screen.pages.length > 1
            //: The first run's pages: %1 this one, %2 how many.
            text: qsTr( "Step %1 of %2" ).arg( first_run_screen.pageIndex + 1 ).arg( first_run_screen.pages.length )
            font.pointSize: theme.fontSizeCaption
            color: theme.textSecondaryColor
            horizontalAlignment: Text.AlignHCenter
            Accessible.role: Accessible.StaticText
            Accessible.name: text
          }
      }

      // Page 1: who you are.
      AvatarPicker
      {
        id: first_run_avatar
        objectName: "firstRunAvatarPicker"
        Layout.alignment: Qt.AlignHCenter
        visible: first_run_screen.step === 1
        avatarSize: 92
        swatchesShown: true
        spacing: 0
        displayName: display_name_row.text
        colorHex: first_run_screen.selectedColorHex
        onColorPicked: function( hex ) { first_run_screen.selectedColorHex = hex }
      }

      // Who you are, one card: the display name and, both optional, the first and last name with who sees them. The two
      // stand above the display name while the administrator makes the one of the other two, under it otherwise: in
      // the order they are read. Each pair is there twice, one shown: the rule is constant, and only the shown pair
      // carries the names the tests and the console know.
      SettingsSection
      {
        Layout.fillWidth: true
        visible: first_run_screen.step === 1

        NameFieldRow { first: true; shown: first_run_screen.nameFromFullName }
        NameFieldRow { first: false; shown: first_run_screen.nameFromFullName }

        FieldRow
        {
          id: display_name_row
          objectName: "firstRunDisplayNameRow"
          label: qsTr( "Display name" )
          // The person's as soon as they type it. Until then, the full name's follows the two fields as they are typed;
          // any other is Core's already, as is the one that stands in while the two are empty.
          text: first_run_screen.displayNameTyped ? first_run_screen.typedDisplayName
              : first_run_screen.nameFromFullName && first_run_screen.fullName().length > 0 ? first_run_screen.fullName()
              : appController.localDisplayName
          field.onTextEdited:
          {
            first_run_screen.typedDisplayName = field.text
            first_run_screen.displayNameTyped = true
          }
          field.readOnly: appController.displayNameLocked
          mandatory: !field.readOnly // the one field to fill; one the administrator or the two names fill is no one's
          errorText: appController.displayNameLocked ? "" : appController.nameProblem( text )
          field.onAccepted: if( wizard_button.enabled ) wizard_button.clicked() // Enter goes on, as the button would
        }
        // The administrator's rc sets the name: said under it, read with it.
        PlainLabel
        {
          objectName: "firstRunDisplayNameLockedLine"
          Layout.fillWidth: true
          Layout.leftMargin: 16
          Layout.rightMargin: 16
          visible: appController.displayNameLocked
          wrapMode: Text.Wrap
          color: theme.textSecondaryColor
          text: qsTranslate( "HomeScreen", "Your name is set by your administrator." )
          Accessible.role: Accessible.StaticText
          Accessible.name: text
        }

        NameFieldRow { first: true; shown: !first_run_screen.nameFromFullName }
        NameFieldRow { first: false; shown: !first_run_screen.nameFromFullName }

        // They travel with the profile's details, which Privacy gives to contacts only unless it says everyone.
        PlainLabel
        {
          objectName: "firstRunFullNameLine"
          Layout.fillWidth: true
          Layout.leftMargin: 16
          Layout.rightMargin: 16
          Layout.bottomMargin: 10
          wrapMode: Text.Wrap
          font.pointSize: theme.fontSizeCaption
          color: theme.textSecondaryColor
          text: qsTr( "Only your contacts see your first and last name, unless you choose everyone in Settings > Privacy." )
          Accessible.role: Accessible.StaticText
          Accessible.name: text
        }
      }

      // Page 2: the network password -- the one password a person types by hand -- and start at login.
      // Saved at "Get started" through Settings > Office's road, its switch on, before anything is heard or sent. Not
      // there when the administrator gives it (--network-password-file).
      SettingsSection
      {
        id: network_password_section
        Layout.fillWidth: true
        visible: first_run_screen.step === 2 && !appController.networkPasswordFromAdministrator

        FieldRow
        {
          id: network_password_row
          objectName: "firstRunNetworkPasswordRow"
          field.onAccepted: if( wizard_button.enabled ) wizard_button.clicked() // Enter goes on, as from the name
          accessibleName: qsTr( "Network password" ) // the page's title; the label is a help sentence, its description
          label: qsTr( "If every BeeBEEP in your office uses the same network password, type it here. Leave it empty otherwise: you can set it later in Settings > Office." )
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

      SettingsSection
      {
        id: start_at_login_section
        Layout.fillWidth: true
        visible: first_run_screen.step === 2 && startAtLogin.available

        StartAtLoginRow
        {
          objectName: "firstRunStartAtLoginRow"
          showDivider: false
          switchOn: first_run_screen.startAtLoginWanted
          onSwitched: function( on ) { first_run_screen.startAtLoginWanted = on }
        }
      }

      // Page 3: an old BeeBEEP 5.x installation on this computer.
      // legacyImportController already put its name, color and picture
      // into page 1's fields; the contacts and groups follow right after
      // "Get started" unless switched off here. Where the old data lives,
      // or another folder, is on the import screen in the settings. Never
      // shown on a phone or in a build without the bridge, nor for an
      // installation that holds nothing to import.
      PlainLabel
      {
        objectName: "firstRunImportExplanation"
        Layout.fillWidth: true
        visible: first_run_screen.step === 3
        wrapMode: Text.WordWrap
        //: %1 is the old version, e.g. 5.8.6.
        text: qsTr( "BeeBEEP %1 is on this computer. Bring its contacts and groups here?" ).arg( legacyImportController.programVersion )
        Accessible.role: Accessible.StaticText
        Accessible.name: text
      }

      SettingsSection
      {
        Layout.fillWidth: true
        visible: first_run_screen.step === 3

        SettingsRow
        {
          objectName: "firstRunImportRow"
          iconName: "arrow-down"
          //: %1 is '5.x'.
          title: qsTr( "Import BeeBEEP %1" ).arg( legacyImportController.programVersion )
          subtitle: qsTr( "%1, %2" )
                      .arg( qsTr( "%n user(s)", "", legacyImportController.userCount ) )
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

      Item { Layout.fillHeight: true; Layout.minimumHeight: 0 }
    }
  }

  // The way on, pinned at the bottom, full width: Next, and Get started on the last page, with the note of what the
  // system asks right after it. After the content in the tree, so Tab reaches it last, as it is seen.
  PinnedActionBar
  {
    id: wizard_bar
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    visible: first_run_screen.step > 0
    height: implicitHeight
    note: first_run_screen.onLastPage ? first_run_screen.systemQuestionNote : ""

    ActionButton
    {
      id: wizard_button
      objectName: "getStartedButton"
      Layout.fillWidth: true
      panelHeight: 48
      folds: true
      wide: true
      kind: "filled"
      text: first_run_screen.onLastPage ? qsTr( "Get started" ) : qsTr( "Next" )
      Accessible.description: wizard_bar.note
      // Everything may stay empty: only a display name that is no name, or a password typed below the minimum, stops it.
      enabled: display_name_row.errorText.length === 0 && !first_run_password_meter.belowMinimum
      onClicked: first_run_screen.onLastPage ? first_run_screen.getStarted() : first_run_screen.goNext()
    }
  }

  RestoreBackupFlow { id: first_run_restore_flow; objectName: "firstRunRestoreBackupFlow" }
}
