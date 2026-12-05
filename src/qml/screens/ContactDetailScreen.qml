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
import "../components/DateTimeFormat.js" as DateTimeFormat

// Pushed by ConversationScreen.qml's header with a userId property. Every
// field comes from userListModel.userAsMap(userId) (see UserListModel.h's
// own comment on why this is an invokable, not more list-model roles) --
// read-only throughout: a peer's own profile/preferences are never
// editable by anyone but themselves (Core enforces this the same way for
// group avatars), so this screen never calls any appController.update*()
// method. Re-fetches on the model's own dataChanged() rather than caching
// the snapshot the row had at tap time, so an update pushed by the peer
// while this screen is open (Core::onUserProfileMessageReceived(), see
// its own class comment) is reflected without navigating back and in
// again -- including one prompted by this screen's own
// requestProfileDetails() call below, asking for a fresh answer rather
// than settling for whatever was already cached from connect time or an
// earlier visit.
//
// The one thing this screen does change is the relationship: a "Contact"
// switch that records the user's own decision, the notes explaining why
// a stored contact counts as Discovered here (a public network, or a
// changed security key -- with the confirmation that lifts it), and
// "With <name>", which says in plain words what the relationship allows
// right now -- the circles we share first, since they decide whether we
// see each other at all.
Item
{
  id: contact_detail_screen

  property var userId: 0
  property var fields: ( {} )
  /** True: "Delete conversation" asked, its confirmation open -- the console's gui_show, for the screenshots. */
  property bool deleteConversationAsked: false
  onDeleteConversationAskedChanged: if( deleteConversationAsked ) delete_asked_timer.start()

  // Set as the page is pushed, before it has its width: opened once it has slid in.
  Timer
  {
    id: delete_asked_timer
    interval: 300
    onTriggered: delete_conversation_dialog.open()
  }

  readonly property string name: fields.displayName || ""

  // After Delete conversation, the chat itself, so the person sees it
  // emptied: the conversation under this screen when its header opened it,
  // else (the Users tab's details) the chat opened as its row opens it.
  function showEmptiedChat()
  {
    const stack = contact_detail_screen.StackView.view
    const index = contact_detail_screen.StackView.index
    const under = index > 0 ? stack.get( index - 1 ) : null
    if( under && under.objectName === "conversationScreen" )
      stack.back()
    else
      stack.openConversation( { chatId: contact_detail_screen.userId, chatTitle: contact_detail_screen.name,
                                chatColorHex: contact_detail_screen.fields.colorHex || "",
                                chatAvatarVersion: contact_detail_screen.fields.avatarVersion || 0 } )
  }

  function relationshipSubtitle()
  {
    if( fields.isContact && fields.contactSuspended )
      return qsTr( "Paused: security key changed" )
    if( fields.isContact && fields.relationshipOrigin === "PrivateNetwork" )
      return qsTr( "Became a contact on %1" ).arg( fields.relationshipNetworkName || qsTr( "a private network" ) )
    if( fields.isContact )
      return qsTr( "You made %1 a contact" ).arg( name )
    if( fields.relationshipOrigin === "Manual" )
      return qsTr( "You removed %1 from your contacts" ).arg( name )
    return qsTr( "Not a contact" )
  }

  function filesValue()
  {
    if( !appController.localAcceptsFileTransfers )
      //: The subject is the files this person sends.
      return qsTr( "Declined: you turned off file transfers" )
    if( !fields.filesDownloadAutomatically )
      //: The subject is the files this person sends.
      return qsTr( "Wait for you" )
    if( appController.autoAcceptMaxSizeMiB === 0 )
      //: The subject is the files this person sends.
      return qsTr( "Download by themselves" )
    //: The subject is the files this person sends.
    return qsTr( "Download by themselves up to %1 MB" ).arg( appController.autoAcceptMaxSizeMiB )
  }

  // Contacts other than this one (the link's and the association's choice):
  // the rows offering them show only when there is one to choose.
  property bool hasOtherContacts: false

  function refresh()
  {
    contact_detail_screen.fields = userListModel.userAsMap( contact_detail_screen.userId )
    contact_detail_screen.hasOtherContacts = !contact_detail_screen.fields.isBlocked
                                             && userListModel.otherContacts( contact_detail_screen.userId ).length > 0
  }

  // A fresh request, not just whatever this installation already has
  // cached (from connect time, or an earlier visit to this same screen) --
  // see Core::requestUserProfileDetails()'s own doc comment. A no-op if
  // this contact isn't currently online; if authorized, the answer
  // arrives via userListModel's own dataChanged(), already handled above.
  Component.onCompleted:
  {
    contact_detail_screen.refresh()
    userListModel.requestProfileDetails( contact_detail_screen.userId )
  }

  Connections
  {
    target: userListModel
    function onDataChanged() { contact_detail_screen.refresh() }
  }

  // What "With <name>" says also follows local settings no user row reports.
  Connections
  {
    target: appController
    function onShareModesChanged() { contact_detail_screen.refresh() }
    function onLocalIdentityChanged() { contact_detail_screen.refresh() }
  }

  // The circles in common follow ours too.
  Connections
  {
    target: circlesController
    function onCirclesChanged() { contact_detail_screen.refresh() }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: contact_detail_screen.fields.displayName || ""
      onBackRequested: contact_detail_screen.StackView.view.back()
    }

    Flickable
    {
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 40
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, contact_detail_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 20
        spacing: 18

        AvatarImage
        {
          Layout.alignment: Qt.AlignHCenter
          width: theme.avatarProfileSize
          height: theme.avatarProfileSize
          userId: contact_detail_screen.userId
          avatarVersion: contact_detail_screen.fields.avatarVersion || 0
          displayName: contact_detail_screen.fields.displayName || ""
          colorHex: contact_detail_screen.fields.colorHex || ""
          desaturated: !contact_detail_screen.fields.isOnline && !contact_detail_screen.fields.relayName
        }

        ColumnLayout
        {
          Layout.alignment: Qt.AlignHCenter
          Layout.topMargin: -8
          spacing: 4

          PlainLabel
          {
            Layout.alignment: Qt.AlignHCenter
            text: contact_detail_screen.fields.displayName || ""
            font.bold: true
            font.pointSize: theme.fontSizeBody + 6
            color: theme.textPrimaryColor
          }

          RowLayout
          {
            id: status_row

            // Heard nearby over Bluetooth, neither online nor relayed: the Bluetooth glyph in the accent instead of the
            // grey dot, the words in the accent and medium weight -- the glyph says it too, not the colour alone.
            readonly property bool nearbyOnly: !contact_detail_screen.fields.isOnline && !contact_detail_screen.fields.relayName
                                               && !!contact_detail_screen.fields.nearby

            Layout.alignment: Qt.AlignHCenter
            spacing: 6

            Icon
            {
              visible: status_row.nearbyOnly
              name: "bluetooth"
              size: 14
              color: theme.accentColor
              Accessible.ignored: true
            }

            Rectangle
            {
              visible: !status_row.nearbyOnly
              width: 8
              height: 8
              radius: 4
              color: !contact_detail_screen.fields.isOnline ? ( contact_detail_screen.fields.relayName ? theme.onlineStatusColor : theme.offlineStatusColor )
                     : contact_detail_screen.fields.notResponding ? theme.notRespondingStatusColor : theme.onlineStatusColor
            }

            PlainLabel
            {
              text: contact_detail_screen.fields.isOnline
                //: A user's status when they are online and only Bluetooth connects you, no Wi-Fi or network.
                ? ( contact_detail_screen.fields.notResponding ? qsTr( "Not responding" ) : contact_detail_screen.fields.overBluetooth ? qsTr( "Online via Bluetooth" ) : qsTr( "Online" ) )
                //: A user's status when only another BeeBEEP passes our messages on: %1 is the name of whoever runs that BeeBEEP.
                : contact_detail_screen.fields.relayName ? qsTr( "Online through %1" ).arg( contact_detail_screen.fields.relayName )
                // A hint beside the grey dot, never the green one: heard over Bluetooth, not connected.
                //: A contact's status when their phone or computer is heard one Bluetooth hop away, with no connection: a hint that they are near, not that they are online.
                : contact_detail_screen.fields.nearby ? qsTr( "Nearby over Bluetooth" )
                : ( contact_detail_screen.fields.lastConnection
                    ? qsTr( "Last seen: %1" ).arg( DateTimeFormat.formatSmartTimestamp( contact_detail_screen.fields.lastConnection ) )
                    : qsTr( "Offline" ) ) // fits: a state or a date in small print, centred under the name
              font.pointSize: theme.fontSizeCaption
              font.weight: status_row.nearbyOnly ? Font.Medium : Font.Normal
              color: status_row.nearbyOnly ? theme.accentColor : theme.textSecondaryColor
            }
          }
        }

        // A stored contact that does not count here. A 6.x contact proves its
        // key and counts on any network, so the reason said is the network's;
        // a 5.x one proves none, and that is said too, with the way out.
        NoticeBar
        {
          objectName: "notCountingNotice"
          card: true
          visible: !!contact_detail_screen.fields.isContact && !contact_detail_screen.fields.isEffectiveContact && !contact_detail_screen.fields.contactSuspended
          text: contact_detail_screen.fields.isLegacy
                ? qsTr( "BeeBEEP 5.x can't prove who %1 is, so outside a private network anyone could use this name: here %1 counts as not a contact. No profile details, and files wait for you. On a private network, or once %1 updates BeeBEEP, everything comes back." ).arg( contact_detail_screen.name )
                : qsTr( "You aren't meeting %1 on a private network, so here %1 counts as not a contact: no profile details, and files wait for you. Everything comes back on a private network." ).arg( contact_detail_screen.name )
        }

        NoticeBar
        {
          card: true
          warning: true
          visible: !!contact_detail_screen.fields.isContact && !!contact_detail_screen.fields.contactSuspended
          text: qsTr( "%1's security key changed while you weren't on a private network, so this contact is paused. If %1 reinstalled BeeBEEP, confirm it here, or it resumes by itself the next time you meet on a private network." ).arg( contact_detail_screen.name )

          ActionButton
          {
            objectName: "itIsReallyButton"
            kind: "filled"
            iconName: "check"
            text: qsTr( "It's really %1" ).arg( contact_detail_screen.name )
            onClicked: userListModel.setContact( contact_detail_screen.userId, true )
          }
        }

        // Blocked: said at the top, undone at the bottom of this same screen.
        NoticeBar
        {
          card: true
          warning: true
          visible: !!contact_detail_screen.fields.isBlocked
          text: qsTr( "You blocked %1: BeeBEEP refuses every connection from %1 until you unblock." ).arg( contact_detail_screen.name )
        }

        // A peer reached through the BeeBEEP 5.x bridge: the sentence of the
        // note in the chat itself and of the tag, with the version while it
        // is known. The sentence outside the bar: its default slot is the
        // buttons' row.
        LegacyPeerNote
        {
          id: legacy_notice_note
          personName: contact_detail_screen.name
          version: contact_detail_screen.fields.legacyVersion || ""
          preNative: contact_detail_screen.fields.legacyPreNative === true
        }

        NoticeBar
        {
          objectName: "legacyNotice"
          card: true
          visible: !!contact_detail_screen.fields.isLegacy
          title: "BeeBEEP 5.x"
          text: legacy_notice_note.text
        }

        // The private chat's history from BeeBEEP 5.x, when there is one.
        ArchiveCard
        {
          Layout.fillWidth: true
          archive: { chatArchiveListModel.revision; return chatArchiveListModel.archiveForChat( contact_detail_screen.userId ) } // a private chat's id is its user's
          onClicked: contact_detail_screen.StackView.view.push( Qt.resolvedUrl( "ArchiveViewerScreen.qml" ), { archiveId: archive.archiveId } )
        }

        SettingsSection
        {
          Layout.fillWidth: true

          SettingsRow
          {
            iconName: "users"
            title: qsTr( "Contact" )
            subtitle: contact_detail_screen.relationshipSubtitle()
            trailing: ToggleSwitch
            {
              id: contact_switch
              Accessible.name: qsTr( "Contact" ) // the row's title: the switch has no text of its own
              checked: !!contact_detail_screen.fields.isContact
              onToggled:
              {
                userListModel.setContact( contact_detail_screen.userId, checked )
                contact_switch.checked = Qt.binding( function() { return !!contact_detail_screen.fields.isContact } )
              }
            }
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          title: contact_detail_screen.fields.contactSuspended && contact_detail_screen.fields.isContact
            ? qsTr( "With %1, for now" ).arg( contact_detail_screen.name )
            : contact_detail_screen.fields.isContact && !contact_detail_screen.fields.isEffectiveContact
              ? qsTr( "With %1, on this network" ).arg( contact_detail_screen.name )
              : qsTr( "With %1" ).arg( contact_detail_screen.name )

          // Only the circles we share, never the others it is in; out of
          // our sight by what it declared lately, none whatever its row
          // saved. Hidden when neither of us has any.
          InfoRow
          {
            objectName: "sharedCirclesRow"
            label: qsTr( "Circles in common" )
            value: contact_detail_screen.fields.outOfSight ? qsTr( "None: you do not see each other" )
                   : ( contact_detail_screen.fields.circles || [] ).join( ", " )
          }
          InfoRow { label: qsTr( "Sees your profile details" ); value: contact_detail_screen.fields.seesProfileDetails ? qsTr( "Yes" ) : qsTr( "No" ) }
          InfoRow { label: qsTr( "Files from %1" ).arg( contact_detail_screen.name ); value: contact_detail_screen.filesValue() }
          InfoRow
          {
            objectName: "relaysThroughYouRow"
            visible: !contact_detail_screen.fields.isLegacy // a 5.x peer cannot send a relay envelope
            label: qsTr( "Can pass messages through you" )
            value: contact_detail_screen.fields.relaysThroughYou ? qsTr( "Yes" ) : qsTr( "No" )
          }
          // How the key we encrypt to came to be trusted: in person, introduced
          // by a group admin's signed snapshot, or neither yet.
          InfoRow
          {
            visible: contact_detail_screen.fields.trustSource !== undefined && contact_detail_screen.fields.trustSource !== "none"
            label: qsTr( "Identity" )
            //: The subject is the person's identity.
            value: contact_detail_screen.fields.trustSource === "verified" ? qsTr( "Verified in person" )
                   : contact_detail_screen.fields.trustSource === "introduced"
                     //: The subject is the person's identity.
                     ? qsTr( "Introduced by %1" ).arg( contact_detail_screen.fields.introducedByName
                                                        //: A value that follows 'Introduced by'.
                                                        || qsTr( "a group admin" ) )
                     //: The subject is the person's identity.
                     : qsTr( "Not verified yet" )
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Info" )
          visible: !!contact_detail_screen.fields.firstName || !!contact_detail_screen.fields.lastName
            || appController.birthDateText( contact_detail_screen.fields.birthDate || "" ).length > 0 || !!contact_detail_screen.fields.email || !!contact_detail_screen.fields.phoneNumber
            || !!contact_detail_screen.fields.location || !!contact_detail_screen.fields.info

          InfoRow { label: qsTr( "First name" ); value: contact_detail_screen.fields.firstName || "" }
          InfoRow { label: qsTr( "Last name" ); value: contact_detail_screen.fields.lastName || "" }
          InfoRow { label: qsTr( "Birth date" ); value: appController.birthDateText( contact_detail_screen.fields.birthDate || "" ) }
          InfoRow { label: qsTr( "Email" ); value: contact_detail_screen.fields.email || "" }
          InfoRow { label: qsTr( "Phone number" ); value: contact_detail_screen.fields.phoneNumber || "" }
          //: A profile field: the place where the person is, not the phone's Location setting.
          InfoRow { label: qsTr( "Location" ); value: contact_detail_screen.fields.location || "" }
          InfoRow { label: qsTr( "Info" ); value: contact_detail_screen.fields.info || "" }
        }

        // Not for a 5.x contact: the bridge carries no preferences, so these
        // rows would show defaults, nothing that peer said.
        SettingsSection
        {
          objectName: "preferencesCard"
          visible: !contact_detail_screen.fields.isLegacy
          Layout.fillWidth: true
          title: qsTr( "Preferences" )

          SettingsRow
          {
            iconName: "users"
            //: %1 is the room's name, BEEP.
            title: qsTr( "Joins \"%1\"" ).arg( appController.defaultChatTitle )
            value: contact_detail_screen.fields.participatesInDefaultChat ? qsTr( "Yes" ) : qsTr( "No" )
          }

          SettingsRow
          {
            iconName: "file"
            title: qsTr( "Accepts file transfers" )
            value: contact_detail_screen.fields.acceptsFileTransfers ? qsTr( "Yes" ) : qsTr( "No" )
          }

          SettingsRow
          {
            iconName: "mic"
            title: qsTr( "Accepts voice messages" )
            value: contact_detail_screen.fields.acceptsVoiceMessages ? qsTr( "Yes" ) : qsTr( "No" )
          }

          // What its preferences announced of its build, once they have
          // arrived on this run; a build before the system's name says
          // only its version.
          SettingsRow
          {
            objectName: "buildRow"
            visible: !!contact_detail_screen.fields.appVersion
            iconName: "info"
            title: "BeeBEEP"
            value: contact_detail_screen.fields.operatingSystemName
                   //: %1 is a BeeBEEP version, %2 an operating system: "6.0.0 on Android".
                   ? qsTr( "%1 on %2" ).arg( contact_detail_screen.fields.appVersion ).arg( contact_detail_screen.fields.operatingSystemName )
                   : contact_detail_screen.fields.appVersion || ""
          }
        }

        // A contact met again under a new identity: linked to the one already
        // known, offered to someone not a Contact yet -- the contact, its chat
        // and its place in the groups managed here move to this identity.
        // Associate moves this chat's messages alone into another contact's
        // chat: a history put where it belongs, later or after "Keep both".
        SettingsSection
        {
          Layout.fillWidth: true
          visible: contact_detail_screen.hasOtherContacts

          SettingsRow
          {
            objectName: "linkToContactRow"
            visible: !contact_detail_screen.fields.isContact
            iconName: "users"
            //: On the profile of someone met now: say they are a contact you already have, on a new device or after a reinstall.
            title: qsTr( "Link to an existing contact…" )
            navigates: true
            onClicked:
            {
              contact_picker.forLink = true
              contact_picker.open()
            }
          }

          SettingsRow
          {
            objectName: "associateChatRow"
            iconName: "chat"
            //: On a contact's chat information: move this chat's messages into the chat with another contact.
            title: qsTr( "Associate this chat with a contact…" )
            navigates: true
            onClicked:
            {
              contact_picker.forLink = false
              contact_picker.open()
            }
          }
        }

        // Last and in its own card, like GroupDetailScreen.qml's "Leave
        // group": blocking reads as destructive, and it asks first. Unblock
        // is the same row, not destructive, and needs no question. Delete
        // conversation, above it, asks too: the chat's messages go from
        // this device, the contact and the chat stay.
        SettingsSection
        {
          Layout.fillWidth: true

          SettingsRow
          {
            objectName: "deleteConversationRow"
            iconName: "trash"
            title: qsTr( "Delete conversation" )
            destructive: true
            navigates: true
            onClicked: delete_conversation_dialog.open()
          }

          SettingsRow
          {
            iconName: contact_detail_screen.fields.isBlocked ? "check" : "block"
            title: contact_detail_screen.fields.isBlocked ? qsTr( "Unblock %1" ).arg( contact_detail_screen.name ) : qsTr( "Block %1" ).arg( contact_detail_screen.name )
            destructive: !contact_detail_screen.fields.isBlocked
            navigates: true
            onClicked:
            {
              if( contact_detail_screen.fields.isBlocked )
                appController.setUserBlocked( contact_detail_screen.userId, false )
              else
                block_dialog.open()
            }
          }
        }
      }
    }
  }

  ContactPickerDialog
  {
    id: contact_picker
    objectName: "contactPicker"

    /** True for the link's question, false for the association's. */
    property bool forLink: true

    anchors.centerIn: parent
    width: Math.min( contact_detail_screen.width * 0.9, 360 )
    forUserId: contact_detail_screen.userId
    heading: contact_picker.forLink
             //: A dialog's title over a list of contacts: which one the person met now is.
             ? qsTr( "Link to which contact?" )
             //: A dialog's title over a list of contacts: whose chat this chat's messages join.
             : qsTr( "Associate with which contact?" )
    onContactChosen: ( user_id, display_name ) =>
    {
      if( contact_picker.forLink )
      {
        link_contact_dialog.newUserId = contact_detail_screen.userId
        link_contact_dialog.oldUserId = user_id
        link_contact_dialog.contactName = display_name
        link_contact_dialog.open()
        return
      }
      associate_chat_dialog.fromUserId = contact_detail_screen.userId
      associate_chat_dialog.fromName = contact_detail_screen.name
      associate_chat_dialog.toUserId = user_id
      associate_chat_dialog.toName = display_name
      associate_chat_dialog.open()
    }
  }

  AssociateChatDialog
  {
    id: associate_chat_dialog
    objectName: "associateChatDialog"
    anchors.centerIn: parent
    width: Math.min( contact_detail_screen.width * 0.9, 320 )
  }

  LinkContactDialog
  {
    id: link_contact_dialog
    objectName: "linkContactDialog"
    anchors.centerIn: parent
    width: Math.min( contact_detail_screen.width * 0.9, 320 )
  }

  DeleteConversationDialog
  {
    id: delete_conversation_dialog
    objectName: "deleteConversationDialog"
    anchors.centerIn: parent
    width: Math.min( contact_detail_screen.width * 0.9, 320 )
    onDeleteConfirmed:
    {
      appController.clearChat( contact_detail_screen.userId )
      contact_detail_screen.showEmptiedChat()
    }
  }

  ConfirmDialog
  {
    id: block_dialog
    anchors.centerIn: parent
    width: Math.min( contact_detail_screen.width * 0.9, 320 )
    // The name first, as every title that names a person; the body asks the question.
    //: A dialog's title: a person's name - what is about to be done ("Alessandra - Block").
    heading: qsTr( "%1 - %2" ).arg( contact_detail_screen.name ).arg( qsTr( "Block" ) )
    actions: ConfirmAction
    {
      text: qsTr( "Block" )
      accessibleName: qsTr( "Block %1" ).arg( contact_detail_screen.name )
      destructive: true
      onTriggered: appController.setUserBlocked( contact_detail_screen.userId, true )
    }
    modal: true

    PlainLabel
    {
      // availableWidth, not parent.width -- GroupDetailScreen.qml's leave_group_dialog says why.
      width: block_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: qsTr( "Block %1? You won't receive anything from %1, and %1 won't see you online. You can unblock %1 here at any time." ).arg( contact_detail_screen.name )
    }
  }
}
