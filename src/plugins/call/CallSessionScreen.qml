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
import BeeBEEP

// The call's own screen: what BeeBEEP loads from
// PluginManifest::sessionScreenUrl into its generic session screen, handing
// it `session` -- the plugin's CallSession -- `sessionId` and
// `participants`. On a computer it is a window of its own beside the chats,
// on a phone the whole screen; it opens by itself when the call starts, and
// closing it leaves the call running on BeeBEEP's in-call bar, whose tap
// brings it back -- as Telegram Desktop's call panel and its bar.
//
// Top to bottom, as a phone's own call screen: who, big; the length (the
// mode's name is the header's); the connection's quality; one line saying what is not as usual, the most important first
// (nothing when all is well); the round buttons -- Mute, Hold, Hang up.
// The buttons are BeeBEEP's own (CallButton, the ring's), so a call and its
// ring look alike.
//
// **Push-to-talk** (one Bluetooth hop, or chosen by hand on a direct path):
// a big round "Hold to talk" takes Mute's place and the window's focus --
// Zello's button, as Telegram has none. Held is the pointer's press or
// Space, Return or Enter held on the focused button: the button reads its
// keys itself, ignoring the autorepeat, since a plain Button is released
// and pressed again by each X11 repeat and never pressed by Return. While
// the other person talks it reads "%1 is talking" and a press does nothing;
// it stays focusable, so a screen reader hears why. Its glyph is the
// walkie-talkie: it is that set's talk key (the microphone is Mute's). A
// change of way the path forced is said in a strip over the top for 5 s.
// While both talk at once, a phone in the middle says the way at a glance.
//
// On a computer, "Audio devices" at the top right picks the microphone and
// the speaker during the call -- Telegram Desktop's gear in its call panel.
// The choice is BeeBEEP's own (audioDevices, the one Settings shows): the
// call is asked to read it again whenever it changes, here or in Settings
// while this screen is open.
FocusScope
{
  id: call_screen

  property var session: null
  property var sessionId: ""
  property var participants: []

  readonly property var other: call_screen.participants.find( p => p.isLocal !== true ) || ( {} )
  readonly property string otherName: call_screen.other.displayName || qsTr( "Unknown" )
  readonly property bool active: call_screen.session !== null && call_screen.session.state === "active"
  /** Too low for the column (a turned phone, a short window): who beside the words. */
  readonly property bool compact: height < 520 && width > height

  /** The device that stopped, said for a while and then no longer: the call goes on with the system's default. */
  property string recentDeviceLost: ""

  /** The latest change of way the path forced, said in the top strip for a while: "weakPath", "pathBack" or nothing. */
  property string recentTalkNotice: ""

  readonly property bool pushToTalk: call_screen.session !== null && call_screen.session.pushToTalk === true
  readonly property bool canChoosePushToTalk: call_screen.session !== null && call_screen.session.canChoosePushToTalk === true

  /** Tab's order, the visual one: Audio devices, the switch, Hold to talk, Mute, Hold, Hang up -- those shown. */
  readonly property var tabChain: [ devices_button, push_to_talk_switch, talk_button, mute_column.button, hold_column.button, hang_up_column.button ]
                                   .filter( item => item.visible )
  /** The next shown in Tab's order; null for one not shown (nothing to go on from) or not in it. */
  function tabAfter( item )
  {
    const chain = call_screen.tabChain
    const index = chain.indexOf( item )
    return index < 0 ? null : chain[ ( index + 1 ) % chain.length ]
  }
  function tabBefore( item )
  {
    const chain = call_screen.tabChain
    const index = chain.indexOf( item )
    return index < 0 ? null : chain[ ( index + chain.length - 1 ) % chain.length ]
  }

  /**
   * In push-to-talk the button is where the hands and the keyboard go first. **Deliberately as Tab gives it on a computer**:
   * the focus ring shows where Space goes; a phone's finger needs none.
   */
  function focusTalkButton()
  {
    const phone = typeof formFactor !== "undefined" && formFactor.isPhone
    talk_button.forceActiveFocus( phone ? Qt.OtherFocusReason : Qt.TabFocusReason )
  }
  onPushToTalkChanged: if( call_screen.pushToTalk ) call_screen.focusTalkButton()
  Component.onCompleted: if( call_screen.pushToTalk ) call_screen.focusTalkButton()

  /** The call's last change of way as one published value, { count, notice }: each one said for a while, the same again too. */
  readonly property var talkNotice: call_screen.session && call_screen.session.talkNotice ? call_screen.session.talkNotice : ( { "count": 0, "notice": "" } )

  onTalkNoticeChanged:
  {
    if( call_screen.talkNotice.count > 0 && call_screen.talkNotice.notice.length > 0 )
    {
      call_screen.recentTalkNotice = call_screen.talkNotice.notice
      talk_notice_timer.restart()
    }
  }

  Timer
  {
    id: talk_notice_timer
    interval: 5000
    onTriggered: call_screen.recentTalkNotice = ""
  }

  /** The length, re-read on the clock's tick: CallSession's own monotonic start, the bar's to the millisecond. */
  property string lengthText: ""

  function formatLength( msecs )
  {
    const seconds = Math.max( 0, Math.floor( msecs / 1000 ) )
    const hours = Math.floor( seconds / 3600 )
    const minutes = Math.floor( ( seconds % 3600 ) / 60 )
    const rest = seconds % 60
    const two = n => ( n < 10 ? "0" : "" ) + n
    return hours > 0 ? hours + ":" + two( minutes ) + ":" + two( rest ) : minutes + ":" + two( rest )
  }

  /** From the call's published start and end on the monotonic clock: 0 before it started, frozen once it ended. */
  function lengthMsecs()
  {
    const started = call_screen.session.startedAtMsecs || 0
    if( started === 0 )
      return 0
    const ended = call_screen.session.endedAtMsecs || 0
    return ( ended > 0 ? ended : call_screen.session.monotonicMsecs() ) - started
  }

  /** The one line: the far end's hold first (nobody hears anything), then ours, a device that stopped, the far end's microphone, the path. */
  readonly property string stateText:
  {
    if( !call_screen.session )
      return ""
    if( call_screen.session.state === "ended" )
      return qsTr( "Call ended" )
    if( call_screen.session.farEndOnHold )
      //: %1 is the other person's name.
      return qsTr( "%1 put the call on hold" ).arg( call_screen.otherName )
    if( call_screen.session.onHold )
      return qsTr( "You put the call on hold" )
    if( call_screen.recentDeviceLost === "microphone" )
      return qsTr( "The microphone stopped: now the system's default" )
    if( call_screen.recentDeviceLost === "speaker" )
      return qsTr( "The speaker stopped: now the system's default" )
    if( call_screen.session.farEndMuted )
      //: %1 is the other person's name.
      return qsTr( "%1's microphone is off" ).arg( call_screen.otherName )
    if( call_screen.session.path === "tcp" )
      return qsTr( "Over the chat connection: the voice may lag" )
    // Over Bluetooth the live channel has no way, by design: the voice goes as push-to-talk, nothing to reconnect.
    if( call_screen.active && ( call_screen.session.path === "probing" || ( call_screen.session.path === "none" && !call_screen.pushToTalk ) ) )
      return qsTr( "Reconnecting" )
    return ""
  }

  onStateTextChanged: if( call_screen.stateText.length > 0 ) call_screen.Accessible.announce( call_screen.stateText, Accessible.Polite )

  /** The call's last loss as one published value, { losses, name }: each loss names its device on the state line for a while, the same one lost again too. */
  readonly property var lostDevice: call_screen.session && call_screen.session.lostDevice ? call_screen.session.lostDevice : ( { "losses": 0, "name": "" } )

  onLostDeviceChanged:
  {
    if( call_screen.lostDevice.losses > 0 && call_screen.lostDevice.name.length > 0 )
    {
      call_screen.recentDeviceLost = call_screen.lostDevice.name
      device_lost_timer.restart()
    }
  }

  Timer
  {
    id: device_lost_timer
    interval: 10000
    onTriggered: call_screen.recentDeviceLost = ""
  }

  Timer
  {
    interval: 250
    running: call_screen.session !== null
    repeat: true
    triggeredOnStart: true
    onTriggered: call_screen.lengthText = call_screen.session ? call_screen.formatLength( call_screen.lengthMsecs() ) : ""
  }

  Accessible.role: Accessible.Pane
  //: The call's screen for a screen reader: %1 is the other person's name.
  Accessible.name: qsTr( "Voice call with %1" ).arg( call_screen.otherName )

  /** One direction's card in the devices dialog: "System default" first, an unplugged choice, then each connected device. */
  component DeviceSection: SettingsSection
  {
    id: direction_section
    /** BeeBEEP's audioDevices, handed in: the card reads nothing of the screen around it. */
    property var devices: null
    property bool input: true
    readonly property string chosen: !devices ? "" : input ? devices.microphone : devices.speaker
    readonly property bool chosenConnected: !!devices && ( input ? devices.microphoneConnected : devices.speakerConnected )
    readonly property string chosenName: !devices ? "" : input ? devices.microphoneName : devices.speakerName
    function choose( value )
    {
      if( !direction_section.devices )
        return
      if( direction_section.input )
        direction_section.devices.chooseMicrophone( value )
      else
        direction_section.devices.chooseSpeaker( value )
    }
    title: input ? qsTr( "Microphone" ) : qsTr( "Speaker" )

    ChoiceRow
    {
      objectName: direction_section.input ? "callScreenMicrophoneDefault" : "callScreenSpeakerDefault"
      title: qsTr( "System default" )
      checked: direction_section.chosen === ""
      onClicked: direction_section.choose( "" )
    }

    // The chosen device, unplugged: still the choice, by the name it had.
    ChoiceRow
    {
      visible: direction_section.chosen !== "" && !direction_section.chosenConnected
      //: A microphone or speaker chosen before and unplugged now; %1 is its name, as the system gave it.
      title: qsTr( "%1 (not connected)" ).arg( direction_section.chosenName )
      checked: true
      onClicked: {} // already the choice: plugged in again, it is taken again
    }

    Repeater
    {
      model: !direction_section.devices ? [] : direction_section.input ? direction_section.devices.microphones : direction_section.devices.speakers

      delegate: ChoiceRow
      {
        required property var modelData
        title: modelData.name
        checked: direction_section.chosen === modelData.value
        onClicked: direction_section.choose( modelData.value )
      }
    }
  }

  /** BeeBEEP's device choice (its `audioDevices`), held here so every delegate reads it through the screen; null without it. */
  readonly property var devices: typeof audioDevices !== "undefined" ? audioDevices : null
  /** Absent (an older BeeBEEP) or on a phone, the screen offers no choice. */
  readonly property bool choosesDevices: call_screen.devices !== null && call_screen.devices.supported

  Connections
  {
    target: call_screen.choosesDevices ? call_screen.devices : null
    function onChoiceChanged()
    {
      if( call_screen.session !== null && call_screen.session.state !== "ended" )
        call_screen.session.invoke( "reopenDevices" )
    }
  }

  IconButton
  {
    id: devices_button
    objectName: "callScreenDevices"
    anchors.top: parent.top
    anchors.right: parent.right
    anchors.margins: 8
    z: 1
    visible: call_screen.choosesDevices
    enabled: call_screen.session !== null && call_screen.session.state !== "ended"
    name: "settings"
    //: The call window's button that opens the choice of microphone and speaker.
    text: qsTr( "Audio devices" )
    KeyNavigation.tab: call_screen.tabAfter( devices_button )
    KeyNavigation.backtab: call_screen.tabBefore( devices_button )
    onClicked: devices_dialog.open()
  }

  // A change of way the path forced, for 5 s, over the top of the screen: **deliberately never in the layout**, which
  // would move every line under it twice. The call's other notices are on the state line; this one says what to do.
  Rectangle
  {
    id: talk_notice_strip
    objectName: "callScreenTalkNotice"
    readonly property string text: call_screen.recentTalkNotice === "weakPath" ? qsTr( "Weak connection: hold to talk" )
                                 : call_screen.recentTalkNotice === "pathBack" ? qsTr( "Connection back: talk freely" ) : ""
    anchors.top: parent.top
    anchors.left: parent.left
    anchors.right: devices_button.visible ? devices_button.left : parent.right
    anchors.margins: 6 // one line stays above the window's top margin: the avatar under it is not covered
    z: 1
    implicitHeight: talk_notice_label.implicitHeight + 12
    visible: text.length > 0
    radius: 8
    color: theme.accentSoftColor
    Accessible.role: Accessible.StaticText
    Accessible.name: text
    onTextChanged: if( text.length > 0 ) call_screen.Accessible.announce( text, Accessible.Polite )

    PlainLabel
    {
      id: talk_notice_label
      anchors.fill: parent
      anchors.margins: 6
      horizontalAlignment: Text.AlignHCenter
      verticalAlignment: Text.AlignVCenter
      wrapMode: Text.Wrap
      text: talk_notice_strip.text
      color: theme.textPrimaryColor
      Accessible.ignored: true
    }
  }

  CardDialog
  {
    id: devices_dialog
    objectName: "callScreenDevicesDialog"
    anchors.centerIn: Overlay.overlay
    width: Math.min( call_screen.width - 32, 420 )
    height: Math.min( implicitHeight, call_screen.height - 32 )
    heading: qsTr( "Audio devices" )
    padding: 16
    topPadding: 8
    Component.onCompleted:
    {
      if( !header )
        return
      header.leftPadding = 16
      header.rightPadding = 16
      header.topPadding = 16
      header.bottomPadding = 0
    }

    Flickable
    {
      anchors.fill: parent
      implicitHeight: devices_column.implicitHeight
      contentHeight: devices_column.implicitHeight
      contentWidth: width
      clip: true
      boundsBehavior: Flickable.StopAtBounds

      ColumnLayout
      {
        id: devices_column
        width: parent.width
        spacing: 14

        DeviceSection
        {
          objectName: "callScreenMicrophones"
          Layout.fillWidth: true
          visible: call_screen.choosesDevices
          devices: call_screen.devices
          input: true
        }

        DeviceSection
        {
          objectName: "callScreenSpeakers"
          Layout.fillWidth: true
          visible: call_screen.choosesDevices
          devices: call_screen.devices
          input: false
        }
      }
    }

    footer: DialogButtonBox
    {
      background: null
      spacing: 6
      leftPadding: 16
      rightPadding: 16
      topPadding: 0
      bottomPadding: 16

      ActionButton
      {
        objectName: "callScreenDevicesClose"
        text: qsTr( "Close" )
        DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
      }
    }
  }

  ColumnLayout
  {
    id: call_content
    anchors.fill: parent
    anchors.topMargin: call_screen.compact ? 16 : 40
    anchors.bottomMargin: call_screen.compact ? 16 : 40
    anchors.leftMargin: 24
    anchors.rightMargin: 24
    spacing: 12

    // Who: the avatar over the words, or beside them when the screen is low.
    GridLayout
    {
      id: who_grid
      Layout.alignment: Qt.AlignHCenter
      Layout.fillWidth: false
      columns: call_screen.compact ? 2 : 1
      columnSpacing: 24
      rowSpacing: 16

      AvatarImage
      {
        readonly property int side: call_screen.compact ? theme.avatarListSize * 2 : theme.avatarProfileSize
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: side
        Layout.preferredHeight: side
        userId: call_screen.other.userId || 0
        displayName: call_screen.otherName
        colorHex: call_screen.other.colorHex || ""
        avatarVersion: call_screen.other.avatarVersion || 0
        Accessible.ignored: true
      }

      ColumnLayout
      {
        Layout.alignment: Qt.AlignHCenter
        spacing: 8

        PlainLabel
        {
          objectName: "callScreenName"
          Layout.alignment: Qt.AlignHCenter
          Layout.maximumWidth: call_screen.compact ? 320 : call_screen.width - 48
          horizontalAlignment: Text.AlignHCenter
          text: call_screen.otherName
          wrapMode: Text.Wrap
          maximumLineCount: 2
          elide: Text.ElideRight
          font.pointSize: theme.fontSizeTitle
          font.weight: Font.DemiBold
          color: theme.textPrimaryColor
        }

        // The length, or that it is still connecting: where the ring's page said "Ringing".
        Row
        {
          Layout.alignment: Qt.AlignHCenter
          spacing: 0

          PlainLabel
          {
            id: length_label
            objectName: "callScreenLength"
            text: call_screen.active ? call_screen.lengthText : qsTr( "Connecting" ) // fits: one word beside the dots, centred in the whole screen
            font.features: { "tnum": 1 } // the digits keep their width as they tick
            color: theme.textSecondaryColor
            Accessible.ignored: true
          }

          BreathingDots
          {
            visible: !call_screen.active
            font: length_label.font
            color: theme.textSecondaryColor
          }
        }

        // The connection as a person reads it (SmartCallQuality): bars and the word, never the bars or a colour alone --
        // as the signal bars of Telegram's call panel and WhatsApp's "Poor connection".
        Row
        {
          id: quality_row
          objectName: "callScreenQuality"
          readonly property string quality: call_screen.session ? call_screen.session.quality : ""
          readonly property int bars: quality === "good" ? 3 : quality === "fair" ? 2 : quality === "poor" ? 1 : 0
          Layout.alignment: Qt.AlignHCenter
          visible: call_screen.active && bars > 0
          spacing: 8
          Accessible.role: Accessible.StaticText
          Accessible.name: quality_label.text

          Row
          {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 3
            spacing: 2
            Repeater
            {
              model: 3
              Rectangle
              {
                anchors.bottom: parent.bottom
                width: 4
                height: 6 + index * 4
                radius: 1
                color: index < quality_row.bars ? theme.textPrimaryColor : theme.textDisabledColor
              }
            }
            Accessible.ignored: true
          }

          PlainLabel
          {
            id: quality_label
            text: quality_row.quality === "good" ? qsTr( "Good connection" )
                : quality_row.quality === "fair" ? qsTr( "Fair connection" )
                : qsTr( "Poor connection" ) // fits: two words beside the bars, centred in the whole screen
            color: theme.textSecondaryColor
            Accessible.ignored: true
          }
        }

        PlainLabel
        {
          id: state_label
          objectName: "callScreenState"
          Layout.alignment: Qt.AlignHCenter
          Layout.maximumWidth: call_screen.compact ? 320 : call_screen.width - 48
          Layout.topMargin: 4
          visible: text.length > 0
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.Wrap
          text: call_screen.stateText
          color: theme.accentColor
          Accessible.role: Accessible.StaticText
          Accessible.name: text
        }
      }
    }

    // While both talk at once, a phone in the room between who and the buttons: the way at a glance. In push-to-talk
    // none -- Hold to talk carries the walkie-talkie and says the way itself. Decorative: the window says the way in
    // words. Left out where the room is too low for it (a turned phone, a computer's call window with the switch).
    Item
    {
      id: way_picture
      objectName: "callScreenWayPicture"
      /** The room this item's own free space leaves, under the largest picture. */
      readonly property int side: Math.min( 112, way_picture.height - 16 )
      Layout.fillWidth: true
      Layout.fillHeight: true
      Accessible.ignored: true

      Icon
      {
        objectName: "callScreenWay-phone"
        anchors.centerIn: parent
        size: way_picture.side
        color: theme.textSecondaryColor
        name: "phone"
        opacity: call_screen.pushToTalk ? 0 : 1
        visible: opacity > 0 && way_picture.side >= 48
        Behavior on opacity
        {
          enabled: !theme.reducedMotion
          NumberAnimation { duration: 150 }
        }
      }
    }

    // Push-to-talk by hand, where the live channel reaches: over Bluetooth the call is push-to-talk whatever this says.
    WrappingSwitch
    {
      id: push_to_talk_switch
      objectName: "callScreenPushToTalk"
      Layout.alignment: Qt.AlignHCenter
      Layout.maximumWidth: call_content.width
      // Clear of Mute, Hold and Hang up: a switch touching the buttons' row reads as one of them.
      Layout.bottomMargin: theme.pageMargin
      visible: call_screen.canChoosePushToTalk
      enabled: call_screen.active
      checked: call_screen.session !== null && call_screen.session.pushToTalkChosen === true
      //: The call window's switch: one person talks at a time, holding a button, as a walkie-talkie.
      text: qsTr( "Walkie-talkie mode" )
      Accessible.name: text
      KeyNavigation.tab: call_screen.tabAfter( push_to_talk_switch )
      KeyNavigation.backtab: call_screen.tabBefore( push_to_talk_switch )
      onToggled: call_screen.session.invoke( "setPushToTalkChosen", [ checked ] )
    }

    // Hold to talk: held is the pointer's press or a key held on the focused button.
    ColumnLayout
    {
      id: talk_column
      Layout.alignment: Qt.AlignHCenter
      Layout.bottomMargin: 8
      visible: call_screen.pushToTalk
      spacing: 8

      AbstractButton
      {
        id: talk_button
        objectName: "callScreenTalk"
        /** Space, Return or Enter held on the button, its autorepeat ignored. */
        property bool keyHeld: false
        readonly property bool held: talk_button.pressed || talk_button.keyHeld
        readonly property bool talking: call_screen.session !== null && call_screen.session.talking === true
        readonly property bool farEndTalking: call_screen.session !== null && call_screen.session.farEndTalking === true
        /** A press would talk: refused while the other person does, the button still focusable to say why. */
        readonly property bool available: call_screen.active && ( talk_button.talking || ( call_screen.session !== null && call_screen.session.canTalk === true ) )
        /** What this button told the call last: the release goes only after a press that went. */
        property bool asked: false

        Layout.alignment: Qt.AlignHCenter
        implicitWidth: 120
        implicitHeight: 120
        focusPolicy: Qt.StrongFocus
        hoverEnabled: true
        display: AbstractButton.IconOnly
        text: talk_button.talking ? qsTr( "Talking…" )
            //: %1 is the other person's name: the button cannot be pressed until they let go.
            : talk_button.farEndTalking ? qsTr( "%1 is talking" ).arg( call_screen.otherName )
            : qsTr( "Hold to talk" )
        KeyNavigation.tab: call_screen.tabAfter( talk_button )
        KeyNavigation.backtab: call_screen.tabBefore( talk_button )
        Accessible.role: Accessible.Button
        Accessible.name: text
        Accessible.pressed: talk_button.talking

        onHeldChanged:
        {
          if( talk_button.held && talk_button.available && !talk_button.asked )
          {
            talk_button.asked = true
            call_screen.session.invoke( "setTalking", [ true ] )
          }
          else if( !talk_button.held && talk_button.asked )
          {
            talk_button.asked = false
            call_screen.session.invoke( "setTalking", [ false ] )
          }
        }
        // Alt+Tab or a click elsewhere while a key is down: the burst never stays open.
        onActiveFocusChanged: if( !talk_button.activeFocus ) talk_button.keyHeld = false
        onVisibleChanged: if( !talk_button.visible ) talk_button.keyHeld = false

        Keys.onPressed: event =>
        {
          if( event.key !== Qt.Key_Space && event.key !== Qt.Key_Return && event.key !== Qt.Key_Enter )
            return
          event.accepted = true
          if( !event.isAutoRepeat )
            talk_button.keyHeld = true
        }
        Keys.onReleased: event =>
        {
          if( event.key !== Qt.Key_Space && event.key !== Qt.Key_Return && event.key !== Qt.Key_Enter )
            return
          event.accepted = true
          if( !event.isAutoRepeat )
            talk_button.keyHeld = false
        }

        readonly property color tint: talk_button.available ? theme.textPrimaryColor : theme.textDisabledColor

        contentItem: Item
        {
          Icon
          {
            objectName: "callScreenTalkIcon"
            anchors.centerIn: parent
            name: talk_button.farEndTalking && !talk_button.talking ? "volume" : "walkie-talkie" // the walkie-talkie's talk key; the microphone is Mute's
            size: 48
            color: talk_button.talking ? theme.textOnAccentColor : talk_button.tint
          }
        }

        background: Rectangle
        {
          radius: width / 2
          color: talk_button.talking ? theme.accentColor
               : talk_button.available && talk_button.hovered ? Qt.alpha( talk_button.tint, 0.08 ) : "transparent"
          border.width: talk_button.visualFocus ? 4 : 2
          border.color: talk_button.talking ? theme.textPrimaryColor : talk_button.tint
        }
      }

      // The word under it: the state said, never the colour alone.
      PlainLabel
      {
        objectName: "callScreenTalkLabel"
        Layout.alignment: Qt.AlignHCenter
        Layout.maximumWidth: call_screen.width - 48
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: talk_button.text
        color: talk_button.available ? theme.textPrimaryColor : theme.textSecondaryColor
        Accessible.ignored: true
      }
    }

    // Tab goes round the buttons in their visual order, Audio devices at the top first on a computer. Three equal columns, each button in the middle of its own:
    // the columns share the width up to maxColumnWidth each, so the gap grows with the window (about 40 px on a
    // phone, 56 on a computer) and stops before the buttons drift to its edges; never narrower than the widest word.
    RowLayout
    {
      id: call_buttons_row
      readonly property real maxColumnWidth: 128
      readonly property real columnWidth: Math.max( mute_column.visible ? mute_column.implicitWidth : 0, hold_column.implicitWidth, hang_up_column.implicitWidth,
                                                    Math.min( call_content.width / 3, call_buttons_row.maxColumnWidth ) )
      Layout.alignment: Qt.AlignHCenter
      spacing: 0

      CallButton
      {
        id: mute_column
        objectName: "callScreenMute"
        Layout.preferredWidth: call_buttons_row.columnWidth
        checkable: true
        checked: call_screen.session !== null && call_screen.session.muted
        visible: !call_screen.pushToTalk // nothing leaves unless held: the big button says it all
        enabled: call_screen.active
        iconName: checked ? "mic-off" : "mic"
        //: A button: the verb.
        text: qsTr( "Mute" )
        tabTarget: call_screen.tabAfter( mute_column.button )
        backtabTarget: call_screen.tabBefore( mute_column.button )
        onClicked: call_screen.session.invoke( "toggleMuted" )
      }

      CallButton
      {
        id: hold_column
        objectName: "callScreenHold"
        Layout.preferredWidth: call_buttons_row.columnWidth
        checkable: true
        checked: call_screen.session !== null && call_screen.session.onHold
        enabled: call_screen.active
        iconName: "pause" // the state is the fill and a screen reader's checked, as a phone's own call screen: never a "play" under "Hold"
        //: Puts the call on hold: neither side hears the other until it is taken back.
        text: qsTr( "Hold" )
        tabTarget: call_screen.tabAfter( hold_column.button )
        backtabTarget: call_screen.tabBefore( hold_column.button )
        onClicked: call_screen.session.invoke( "toggleOnHold" )
      }

      CallButton
      {
        id: hang_up_column
        objectName: "callScreenHangUp"
        Layout.preferredWidth: call_buttons_row.columnWidth
        danger: true
        enabled: call_screen.session !== null && call_screen.session.state !== "ended"
        iconName: "phone-off"
        text: qsTr( "Hang up" )
        tabTarget: call_screen.tabAfter( hang_up_column.button )
        backtabTarget: call_screen.tabBefore( hang_up_column.button )
        onClicked: call_screen.session.invoke( "hangUp" )
      }
    }
  }
}
