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

// One row in ContactsScreen.qml's ListView, bound to UserListModel's roles
// (see src/ui/UserListModel.h), on the same row pattern as
// ChatListDelegate.qml. Tapping a row opens the private chat with this user
// directly (chatId == userId for a private chat -- ChatListModel never
// materializes one as a separate Group row, see its own class comment), at
// every width. The user's details open from the (i) at the row's end
// (detailsRequested()), or from the row's context menu -- a right click,
// or a long press by touch (contextMenuRequested(), ContextMenu.qml) --
// and from inside the chat, via ConversationScreen.qml's tappable header.
//
// A group we are a member of is a row too (model.isGroup, from
// UserGroupRowsModel): the group's glyph, in colour while another member
// can be written to, and "N members" for its second line; it opens the
// group's chat, its (i) the group's details; the screen never lets it be
// ticked.
//
// Presence -- PresenceAvatar.qml and PresenceLine.qml, which a group's
// members share -- reads two ways at once: the avatar is desaturated (full
// grayscale, see AvatarImage.qml's own `desaturated` doc comment) while
// offline and full color while online, and the second line is either
// "Online" (green) or, offline, the last-connection date/time in secondary
// text -- never both. A peer still online whose links stopped answering
// (Core::isUserNotResponding()) keeps its colour and says "Not responding"
// in secondary text: runtime only, never "Away", nothing the peer
// declared. A peer not linked to us but reported by a relay keeps its
// colour too and says "Online through Massimo": writing to it works.
// A peer online with Bluetooth its only link says "Online via Bluetooth"
// in the online colour -- it is online, the words say how -- and its
// avatar carries the Bluetooth badge on the lower left.
// A contact recognised over Bluetooth one hop away, neither of those,
// says "Nearby over Bluetooth" after a Bluetooth glyph, in the accent and
// medium weight so it stands out from "Last seen", avatar still grey with
// the Bluetooth badge outlined: a hint that they are near, never "Online"
// (anyone can repeat what a phone puts on the air), and no distance.
// Whoever is online, or reached through somebody, has the green dot on the
// avatar too: the word is small, and a grey picture looks offline.
//
// **What the row marks is chosen in one place** (tagged): "none" today --
// nobody is tagged for not being a contact, since almost everyone met is
// not one, and the details, a group's members and the "add and go on"
// rows say it where it limits something. "nonContacts" tags them "Not a
// contact"; "contacts" would mark the contacts instead (not built). Every
// choice keeps the grey "Contact to verify", after the status, for a contact
// that does not count now (a 5.x peer without a network password, a key
// not yet proven, or a key changed), whose detail says why. A blocked
// person has its own tag only, and no "Last seen". Online or not, the tag
// is there, under the name: the status always first, then "Just found",
// then the relationship, wrapping. The name is alone on its line.
//
// A contact's presence status shows as a mark on its avatar's bottom
// corner, in the dot's place: red with the people glyph while Busy, red
// with the phone while in a call, amber with the moon while away, grey for
// a status a newer BeeBEEP sent -- and its word takes "Online"'s place:
// shape, colour and word together.
//
// **Compact** (the list's "Compact list", on every device): one line with
// the status as a small sign in the avatar's place (PresenceDot.qml), the
// name and the (i), so that many more people fit. Blocked and "Contact to
// verify" are signs too, in the same place; "Just found" stays a tag beside the
// name, and "5.x" one before the (i), as in the usual row; the
// name elides before them. The words cost
// no room there: a tooltip over the sign or the name (which in both views
// also tells the whole of a name the row cuts), the description a
// screen reader reads, the person's page. 28 high on a computer, a touch
// target's least height on a phone or a tablet, higher with larger text.
// **Deliberately the same delegate**: a second one would drift apart.
//
// **The device's name** (the list's "Show device names", or a search that
// found it) is beside the state, "Online · PC-CONTAB-03", under it when the
// line is short; compact, in grey at the row's end, where the name elides
// before it. It never shortens the name of the usual row.
ItemDelegate
{
  id: contact_delegate

  // A screen reader says whom the row opens a chat with.
  Accessible.name: model.displayName
  // What the second line and the tag after the name show, in words.
  Accessible.description: model.isGroup ? member_count_label.text
                                        : [ contact_delegate.found ? contact_delegate.foundText : "" ].concat( contact_delegate.compact ? [ contact_delegate.statusWords ]
                                                                                                       : [ presence_line.spokenText, contact_delegate.deviceText, contact_delegate.relationshipTag, model.isBlocked ? contact_delegate.blockedText : "" ] ).filter( part => part.length > 0 ).join( ", " )

  /** Whom the last search for users found: the list's to say. */
  property bool found: false

  /**
   * Beside the (i), "5.x" would leave the name and its tags less than about six letters' heights of line -- a narrow
   * phone with the system's larger text -- and they would break in the middle of a word: it goes under the name then,
   * last. From the row's width alone, so that every row of the list does the same.
   */
  readonly property bool legacyUnder: !contact_delegate.compact
    && contact_delegate.availableWidth - theme.avatarListSize - details_button.implicitWidth - legacy_tag.implicitWidth - 3 * row_layout.spacing < 6 * name_metrics.height

  //: The tag of a person the last search for users found: it goes after a while.
  readonly property string foundText: qsTr( "Just found" )
  readonly property string blockedText: qsTr( "Blocked" )

  /** The device's name is shown: the list's to say. */
  property bool showsDevice: false
  /** The name of the device they are on, or were last; "" while it is not shown or they told none. */
  readonly property string deviceText: contact_delegate.showsDevice ? model.deviceName || "" : ""

  /** One line each, for a list that shows more people: the list's to say. */
  property bool compact: false
  /** The compact row's least height: a finger's on a phone or a tablet. */
  property int compactHeight: theme.platform === "android" ? 48 : theme.platform === "ios" ? 44 : 28
  /** What the compact row says with a sign, in words: its tooltip and, the same text, a screen reader's description. */
  readonly property string statusWords: model.isGroup ? member_count_label.text
    : [ model.isBlocked ? contact_delegate.blockedText : "", contact_delegate.relationshipTag, presence_line.fullText, contact_delegate.deviceText, model.isLegacy ? "BeeBEEP 5.x" : "" ].filter( part => part.length > 0 ).join( ", " )

  /** Who carries a tag for their relationship: "none" (only a contact to verify), "nonContacts" (also "Not a contact"); "contacts" is not built. */
  readonly property string tagged: "none"

  // The tag after the name: a contact to verify, or -- as tagged says -- who is not a contact; empty for a contact and for a blocked person (its own tag).
  readonly property string relationshipTag: model.isBlocked || model.isEffectiveContact ? ""
    : model.isContact
      //: A tag after a person's name in the Users list: they are your contact, but BeeBEEP cannot yet be sure it is really them (their security key changed, no connection proved it yet, or BeeBEEP 5.x without a network password); their details say what to do.
      ? qsTr( "Contact to verify" )
      : contact_delegate.tagged === "nonContacts" ? qsTr( "Not a contact" ) : ""

  /** The list is selecting: a tap ticks the row; the (i), the swipe, the file drop are off. */
  property bool selecting: false
  /** Ticked in the list's selection. */
  property bool selected: false
  /** May be ticked: a blocked person only in the Blocked list. Dimmed while selecting otherwise. */
  property bool selectable: true

  // While selecting the system names the row selected or not, in its own words.
  Accessible.selectable: contact_delegate.selecting && contact_delegate.selectable
  Accessible.selected: contact_delegate.selecting && contact_delegate.selected

  /** The (i) pressed, or the row swiped toward its trailing side: the user's details. */
  signal detailsRequested()
  /** A right click or a long press at x, y in the row: its context menu. */
  signal contextMenuRequested( real x, real y )
  /** Files dropped on the contact: its private chat opens with them in the strip. */
  signal filesDropped( var urls )

  /** The last press by the mouse or a finger: where in the window, and when (Date.now()); a key's or a screen reader's click sets it to 0. */
  property point pointerPressPoint
  property real pointerPressTime: 0

  /** The click just made was the mouse's or a finger's, not a key's or a screen reader's. */
  function clickedByPointer()
  {
    return pointerPressTime > 0 && Date.now() - pointerPressTime < Qt.styleHints.mouseDoubleClickInterval
  }

  width: ListView.view ? ListView.view.width : implicitWidth
  padding: 0
  topPadding: contact_delegate.compact ? 2 : 10
  bottomPadding: contact_delegate.compact ? 2 : 10
  // The (i)'s own touch target is the trailing margin; padding does not
  // mirror by itself under a right-to-left layout.
  leftPadding: LayoutMirroring.enabled ? 4 : 16
  rightPadding: LayoutMirroring.enabled ? 16 : 4

  // A finger drawing the row toward the leading side's opposite -- left on a
  // left-to-right layout, right when mirrored -- uncovers the (i) behind
  // it; let go past a third of the row, the details open, as WhatsApp's
  // swipe on a message opens its Info. Touch only: a mouse has the (i) and
  // the right click. Never in place of the (i), which the keyboard, a
  // screen reader and anyone who does not guess the gesture still need.
  /** How far the row is drawn, in pixels, 0 at rest. */
  property real swipePulled: 0
  readonly property real swipeOpensAt: width / 3
  readonly property int swipeSign: LayoutMirroring.enabled ? 1 : -1

  Behavior on swipePulled { enabled: !details_swipe.active; NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

  DragHandler
  {
    id: details_swipe
    objectName: "detailsSwipe"
    target: null
    yAxis.enabled: false
    acceptedDevices: PointerDevice.TouchScreen
    enabled: !contact_delegate.selecting
    onTranslationChanged: contact_delegate.swipePulled = Math.min( contact_delegate.width / 2, Math.max( 0, translation.x * contact_delegate.swipeSign ) )
    onActiveChanged:
    {
      if( active )
        return
      const opens = contact_delegate.swipePulled >= contact_delegate.swipeOpensAt
      contact_delegate.swipePulled = 0
      if( opens )
        contact_delegate.detailsRequested()
    }
  }

  background: Rectangle
  {
    color: contact_delegate.down || contact_delegate.selected ? theme.accentSoftColor : theme.surfaceColor

    // What the swipe uncovers, on the trailing side: the (i), lit once letting go opens the details.
    Rectangle
    {
      objectName: "detailsSwipeReveal"
      visible: contact_delegate.swipePulled > 0
      width: contact_delegate.swipePulled
      anchors.top: parent.top
      anchors.bottom: parent.bottom
      anchors.right: parent.right
      color: contact_delegate.swipePulled >= contact_delegate.swipeOpensAt ? theme.accentColor : theme.accentSoftColor

      Icon
      {
        anchors.centerIn: parent
        name: "info"
        color: contact_delegate.swipePulled >= contact_delegate.swipeOpensAt ? theme.textOnAccentColor : theme.accentColor
        Accessible.ignored: true
      }
    }

    Rectangle
    {
      height: 1
      anchors.left: parent.left
      anchors.leftMargin: contact_delegate.leftPadding + ( contact_delegate.compact ? presence_dot.implicitWidth : theme.avatarListSize ) + 12
      anchors.right: parent.right
      anchors.bottom: parent.bottom
      color: theme.dividerColor
    }

    // The keyboard's focus (a tap never gives it), as on the settings rows: the row Enter opens.
    Rectangle
    {
      objectName: "rowFocusRing"
      visible: contact_delegate.visualFocus
      anchors.fill: parent
      anchors.margins: 2
      radius: 4
      color: "transparent"
      border.width: 2
      border.color: theme.accentColor
      Accessible.ignored: true
    }
  }

  contentItem: RowLayout
  {
    id: row_layout
    transform: Translate { x: contact_delegate.swipeSign * contact_delegate.swipePulled }
    spacing: 12
    opacity: contact_delegate.selecting && !contact_delegate.selectable ? 0.5 : 1

    // Selecting, a round checkbox at the row's start, as WhatsApp's and Telegram's: an empty ring, filled with a
    // check once ticked; the avatar moves aside for it. A row that cannot be ticked shows it disabled. The row
    // itself tells a screen reader selected or not.
    Item
    {
      id: selection_check
      objectName: "selectionCheck"
      property real shownWidth: contact_delegate.selecting ? 24 : 0
      Layout.preferredWidth: shownWidth
      Layout.preferredHeight: 24
      Layout.alignment: Qt.AlignVCenter
      Layout.rightMargin: contact_delegate.selecting ? 0 : -row_layout.spacing
      visible: shownWidth > 0
      clip: true
      enabled: contact_delegate.selectable
      Behavior on shownWidth { NumberAnimation { duration: theme.reducedMotion ? 0 : 150; easing.type: Easing.OutCubic } }
      Accessible.ignored: true

      Rectangle
      {
        objectName: "selectionCheckBox"
        width: 24
        height: 24
        radius: 12
        color: contact_delegate.selected ? theme.accentColor : "transparent"
        border.width: contact_delegate.selected ? 0 : 2
        border.color: selection_check.enabled ? theme.textSecondaryColor : theme.textDisabledColor
        Accessible.ignored: true

        Icon
        {
          anchors.centerIn: parent
          width: 16
          height: 16
          name: "check"
          color: theme.textOnAccentColor
          visible: contact_delegate.selected
          Accessible.ignored: true
        }
      }
    }

    PresenceDot
    {
      id: presence_dot
      objectName: "rowPresenceDot"
      visible: contact_delegate.compact
      Layout.alignment: Qt.AlignVCenter
      side: Math.max( 16, Math.round( name_metrics.height * 0.6 ) )
      isGroup: model.isGroup
      online: model.isOnline
      relayed: presence_line.relayedLine.length > 0
      presence: model.presence
      blocked: model.isBlocked
      toVerify: model.isContact && contact_delegate.relationshipTag.length > 0

      HoverHandler { id: dot_hover }
    }

    PresenceAvatar
    {
      id: row_avatar
      visible: !contact_delegate.compact
      objectName: "rowAvatar"
      Layout.preferredWidth: theme.avatarListSize
      Layout.preferredHeight: theme.avatarListSize
      Layout.alignment: Qt.AlignVCenter
      userId: model.userId
      avatarVersion: model.avatarVersion
      displayName: model.displayName
      colorHex: model.colorHex
      isGroup: model.isGroup
      initialsOnly: !listPhotos.shown
      online: model.isOnline
      relayed: presence_line.relayedLine.length > 0
      nearby: presence_line.nearbyLine.length > 0
      overBluetooth: model.isOverBluetooth
      presence: model.presence
      showsMark: model.isEffectiveContact
      blocked: model.isBlocked
    }

    ColumnLayout
    {
      Layout.fillWidth: true
      // Compact, the row's least height, unless the text is larger.
      Layout.minimumHeight: contact_delegate.compact ? contact_delegate.compactHeight - 4 : 0
      Layout.alignment: Qt.AlignVCenter
      spacing: 3

      // The name alone on its line: two lines when it is longer, then it elides. Compact, one line, shared with
      // whom the last search found.
      Flow
      {
        id: name_flow
        objectName: "contactNameFlow"
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignVCenter
        spacing: 6

        // Compact, what the name may take beside the tag, which is never cut; a name left with too little has the tag under it.
        readonly property real nameRoom: contact_delegate.compact && tags_item.visible && width - tags_item.implicitWidth - spacing >= width * 0.3
          ? width - tags_item.implicitWidth - spacing : width

        PlainLabel
        {
          id: name_label
          objectName: "contactNameLabel"
          horizontalAlignment: Text.AlignLeft
          // Rounded up: a fractional implicit width ("Anna" in DemiBold) came out a pixel short and elided.
          width: Math.min( Math.ceil( implicitWidth ), name_flow.nameRoom )
          text: model.displayName
          color: theme.textPrimaryColor
          font.weight: Font.DemiBold
          wrapMode: contact_delegate.compact ? Text.NoWrap : Text.Wrap
          maximumLineCount: contact_delegate.compact ? 1 : 2
          elide: Text.ElideRight

          HoverHandler { id: name_hover }
        }

        // Compact, beside the name: whom the last search found.
        Item
        {
          id: tags_item
          visible: contact_delegate.compact && contact_delegate.found
          implicitWidth: compact_found_tag.implicitWidth
          implicitHeight: Math.max( compact_found_tag.implicitHeight, name_metrics.height )

          FontMetrics
          {
            id: name_metrics
            font: name_label.font
          }

          RowTag
          {
            id: compact_found_tag
            objectName: "compactFoundTag"
            anchors.verticalCenter: parent.verticalCenter
            availableWidth: name_flow.width
            text: contact_delegate.foundText
            color: theme.infoBannerColor
            border.color: theme.accentColor
            textColor: theme.accentColor
            bold: true
          }
        }
      }

      // A group's second line: how many we are in it, ourselves included.
      PlainLabel
      {
        id: member_count_label
        objectName: "groupMemberCount"
        visible: model.isGroup && !contact_delegate.compact
        Layout.fillWidth: true
        text: model.isGroup ? qsTr( "%n member(s)", "", model.memberCount ) : ""
        color: theme.textSecondaryColor
        font.pointSize: theme.fontSizeCaption
        elide: Text.ElideRight
        Accessible.ignored: true
      }

      // Under the name, wrapping when the line is short: where they are now, first so that it always starts at the
      // same place, then whom the last search found, then their relationship.
      Flow
      {
        id: status_flow
        objectName: "contactStatusFlow"
        visible: !model.isGroup && !contact_delegate.compact && ( presence_line.hasText || contact_delegate.deviceText.length > 0 || contact_delegate.found || model.isBlocked || contact_delegate.relationshipTag.length > 0
          || ( model.isLegacy && contact_delegate.legacyUnder ) )
        Layout.fillWidth: true
        spacing: 6

        PresenceLine
        {
          id: presence_line
          objectName: "rowPresenceLine"
          width: Math.min( Math.ceil( implicitWidth ), status_flow.width )
          online: model.isOnline
          notResponding: model.isNotResponding
          presence: model.presence
          overBluetooth: model.isOverBluetooth
          relayName: model.relayName
          nearby: model.isNearby
          // Blocked says it all: no connection of theirs is taken, when the last one was is nothing to look for.
          lastConnection: model.isBlocked ? undefined : model.lastConnection
        }

        // After the state, with the dot between them only where both fit on one line.
        PlainLabel
        {
          id: device_label
          objectName: "deviceNameLabel"
          readonly property bool besideState: presence_line.hasText
            && presence_line.width + status_flow.spacing + Math.ceil( dotted_metrics.advanceWidth ) <= status_flow.width
          visible: contact_delegate.deviceText.length > 0
          horizontalAlignment: Text.AlignLeft
          width: Math.min( Math.ceil( implicitWidth ), status_flow.width )
          text: besideState ? dotted_metrics.text : contact_delegate.deviceText
          color: theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          wrapMode: Text.Wrap
          Accessible.ignored: true // the row's description says it

          TextMetrics
          {
            id: dotted_metrics
            font: device_label.font
            text: "\u00B7 " + contact_delegate.deviceText
          }
        }

        RowTag
        {
          objectName: "foundTag"
          visible: contact_delegate.found
          availableWidth: status_flow.width
          text: contact_delegate.foundText
          color: theme.infoBannerColor
          border.color: theme.accentColor
          textColor: theme.accentColor
          bold: true
        }

        // Who is not a contact here, by contrast: a contact carries nothing.
        // ContactDetailScreen.qml says why a contact is to verify.
        RowTag
        {
          objectName: "relationshipTag"
          visible: contact_delegate.relationshipTag.length > 0
          availableWidth: status_flow.width
          text: contact_delegate.relationshipTag
        }

        // Blocked: its connections are refused until it is unblocked
        // from its detail screen -- the one tag in the danger colour.
        RowTag
        {
          objectName: "blockedTag"
          visible: model.isBlocked
          availableWidth: status_flow.width
          text: contact_delegate.blockedText
          color: "transparent"
          border.color: theme.dangerColor
          textColor: theme.dangerColor
          bold: true
        }

        LegacyTag
        {
          objectName: "legacyTagUnder"
          visible: model.isLegacy && contact_delegate.legacyUnder
          personName: model.displayName
          version: model.legacyVersion
          takesTaps: !contact_delegate.selecting
          onTapped: contact_delegate.detailsRequested()
          onLongPressed: contact_delegate.contextMenuRequested( x, y )
        }
      }
    }

    PlainLabel
    {
      id: compact_device_label
      objectName: "compactDeviceName"
      visible: contact_delegate.compact && contact_delegate.deviceText.length > 0
      Layout.alignment: Qt.AlignVCenter
      /** What it shares with the name, and with the tag beside that. */
      readonly property real sharedRoom: contact_delegate.availableWidth - presence_dot.implicitWidth - details_button.implicitWidth
                                         - ( legacy_tag.visible ? legacy_tag.implicitWidth : 0 ) - 4 * row_layout.spacing
      // Whole while the name is whole beside it; otherwise two fifths, the name keeping the larger part.
      Layout.maximumWidth: Math.ceil( Math.max( 0.4 * sharedRoom, sharedRoom - Math.ceil( name_label.implicitWidth )
                                                                  - ( tags_item.visible ? tags_item.implicitWidth + name_flow.spacing : 0 ) ) )
      text: contact_delegate.deviceText
      color: theme.textSecondaryColor
      font.pointSize: theme.fontSizeCaption
      elide: Text.ElideRight
      Accessible.ignored: true // the row's description says it

      HoverHandler { id: device_hover }
    }

    // A peer reached through the BeeBEEP 5.x bridge: the "5.x" tags in a column of their own, before the (i), in both
    // views; the name wraps or elides before them. A tap opens the person's page, whose note says what it means.
    LegacyTag
    {
      id: legacy_tag
      objectName: "legacyTag"
      visible: model.isLegacy && !contact_delegate.legacyUnder
      Layout.alignment: Qt.AlignVCenter
      Layout.rightMargin: -6 // the (i)'s own square already leaves room
      personName: model.displayName
      version: model.legacyVersion

      takesTaps: !contact_delegate.selecting
      onTapped: contact_delegate.detailsRequested()
      onLongPressed: contact_delegate.contextMenuRequested( x, y )
    }

    IconButton
    {
      id: details_button
      objectName: "viewDetailsButton"
      visible: !contact_delegate.selecting
      Layout.alignment: Qt.AlignVCenter
      // Compact, as high as the row, which it never makes higher; as wide as ever.
      Layout.preferredHeight: contact_delegate.compact ? 0 : implicitHeight
      Layout.fillHeight: contact_delegate.compact
      Layout.topMargin: contact_delegate.compact ? -2 : 0
      Layout.bottomMargin: Layout.topMargin
      iconSize: contact_delegate.compact && contact_delegate.compactHeight < theme.touchTargetSize ? 20 : theme.iconSize
      name: "info"
      text: qsTr( "View details" )
      rowAction: true
      onClicked: contact_delegate.detailsRequested()
    }
  }

  // With the mouse still on the name, the whole of one the row cuts; compact, also the words the row leaves out, on the sign too.
  PlainToolTip
  {
    objectName: "statusToolTip"
    parent: name_label
    // From the name's start, as the name reads.
    x: name_label.LayoutMirroring.enabled ? name_label.width - width : 0
    visible: ( dot_hover.hovered || name_hover.hovered ) && plainText.length > 0
    delay: 600
    plainText: [ name_label.truncated ? model.displayName : "", contact_delegate.compact ? contact_delegate.statusWords : "" ].filter( part => part.length > 0 ).join( "\n" )
    margins: theme.popupEdgeMargin
    // Wrapped within the window, when the column is all of it.
    width: Overlay.overlay ? Math.min( implicitWidth, Overlay.overlay.width - 2 * theme.popupEdgeMargin ) : implicitWidth
  }

  // The whole of a device's name the compact row cuts.
  PlainToolTip
  {
    objectName: "deviceToolTip"
    parent: compact_device_label
    x: compact_device_label.LayoutMirroring.enabled ? 0 : compact_device_label.width - width
    visible: device_hover.hovered && compact_device_label.truncated
    delay: 600
    plainText: contact_delegate.deviceText
    margins: theme.popupEdgeMargin
    width: Overlay.overlay ? Math.min( implicitWidth, Overlay.overlay.width - 2 * theme.popupEdgeMargin ) : implicitWidth
  }

  onPressAndHold: contact_delegate.contextMenuRequested( pressX, pressY )

  // Passive: it only notes the press, the row's own click and swipe go on as they do.
  PointHandler
  {
    acceptedButtons: Qt.LeftButton
    onActiveChanged:
    {
      if( active )
      {
        contact_delegate.pointerPressPoint = point.scenePressPosition
        contact_delegate.pointerPressTime = Date.now()
      }
    }
  }
  Keys.onPressed: function( event ) { contact_delegate.pointerPressTime = 0; event.accepted = false }
  // Qt tells a screen reader that a button can be pressed, never a list's row.
  Accessible.onPressAction: { contact_delegate.pointerPressTime = 0; contact_delegate.click() }

  TapHandler
  {
    acceptedButtons: Qt.RightButton
    // Not a touchscreen's: Qt checks acceptedButtons only on a single-point
    // event, so a finger's tap would open it too (a touch has the long press).
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
    onTapped: function( event_point ) { contact_delegate.contextMenuRequested( event_point.position.x, event_point.position.y ) }
  }

  // Files dropped on a contact open its private chat with them in the strip, waiting for Send (FileDropArea.qml).
  FileDropArea
  {
    anchors.fill: parent
    enabled: !contact_delegate.selecting
    compact: true
    chatId: model.userId
    chatTitle: model.displayName
    onFilesDropped: ( urls ) => contact_delegate.filesDropped( urls )
  }
}
