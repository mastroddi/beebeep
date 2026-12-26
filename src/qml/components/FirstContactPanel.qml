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

// What the Users tab says to someone who has met nobody here yet -- the
// first device of every new office. In two times, on the
// firstContactController's clock: at once, BeeBEEP is looking and the
// other device only needs BeeBEEP; once looking is over with still nobody,
// the likeliest causes, each with what to do, and the two ways out. This
// device's own address is in sight in both, since telling each other a
// number is enough to meet -- every address it announces on when it has
// more than one (a cable and a Wi-Fi), the cable first.
//
// **The network keeps devices apart, never the app and never the person**:
// no cause is written as a fault, and a way out is always on the page --
// "Add a user" works where discovery does not.
//
// The third cause depends on the platform: the firewall where the system
// has one a newcomer may have refused (Windows, macOS, Linux), the Local
// Network permission on iOS, none on Android. Where the firewall can be
// read (Windows), what it says replaces the guess: a notice above the
// causes (FirewallNotice.qml), and the Windows cause line only while
// nothing was read. **A certain block is said at once**, while BeeBEEP is
// still looking -- waiting would only let the person hope; a "may be
// blocking" waits with the causes.
//
// Under "Search again", how far it looks (SearchDistanceControl.qml), when
// a step can reach further than this device's own block of addresses.
//
// Placed by its parent: in the empty list on a narrow window, in the right
// column on a wide one (UsersPlaceholder.qml). It never opens a page
// itself: addUserRequested() goes to whoever knows where pages open.
Flickable
{
  id: first_contact_panel

  /** The widest the text grows, centred. */
  property real readableWidth: 480

  readonly property bool looking: firstContactController.looking
  readonly property string firewallVerdict: firstContactController.firewallVerdict
  /** The last search asked every address around this one and nobody answered: what was learned, in place of the likely causes. */
  readonly property int unansweredRunAddresses: firstContactController.unansweredRunAddresses
  // Never while the system refuses the local network: nobody could answer, and the bar on top says why.
  readonly property bool nobodyAnswered: !looking && unansweredRunAddresses > 0 && !appController.localNetworkBarShown
  readonly property string ownAddress: firstContactController.ownAddress
  /** Every address BeeBEEP announces on, a cable first: one line each. */
  readonly property var ownAddresses: firstContactController.ownAddresses

  /** "Add a user": the "+" screen, its address field begun with this network's prefix when it is a /24 (empty otherwise). */
  signal addUserRequested( string host_prefix )

  // The likeliest causes, most likely first; then the platform's own,
  // where it has any.
  readonly property var causes:
  {
    const list = [
      { question: qsTr( "Is %1 open on the other device?" ).arg( Qt.application.name ),
        //: 'It' is the app on the other device.
        answer: qsTr( "It has to be running." ) },
      { question: qsTr( "Are you on the same network?" ),
        answer: qsTr( "The same Wi-Fi or the same cable: a guest network keeps every device on its own." ) }
    ]
    switch( Qt.platform.os )
    {
    case "windows":
      // Read, the firewall is the notice's to tell (or ruled out); only a
      // firewall that could not be read leaves the guess.
      if( first_contact_panel.firewallVerdict.length === 0 )
        list.push( { question: qsTr( "Does the firewall let it through?" ),
                     //: The operating system's own words: use what that system shows in this language.
                     answer: qsTr( "On Windows, allow %1 in Windows Firewall." ).arg( firstContactController.firewallRowName ) } )
      break
    case "osx":
      // Local Network first: from macOS 15 every app is asked, and a refusal stops everything. Once the refusal is
      // certain the bar on top says it, with its button: the guess goes.
      if( networkController.localNetworkPromptComes && !appController.localNetworkBarShown )
        list.push( { question: qsTr( "Is Local Network allowed?" ),
                     //: The operating system's own words: use what that system shows in this language.
                     answer: qsTr( "In System Settings, Privacy & Security, Local Network: turn on %1." ).arg( Qt.application.name ) } )
      list.push( { question: qsTr( "Does the firewall let it through?" ),
                   //: The operating system's own words: use what that system shows in this language.
                   answer: qsTr( "In System Settings, Network, Firewall: allow incoming connections for %1." ).arg( Qt.application.name ) } )
      break
    case "linux":
      list.push( { question: qsTr( "Does the firewall let it through?" ),
                   answer: qsTr( "If one is on, open TCP port %1 and UDP port %2." ).arg( appController.localListenPort ).arg( firstContactController.discoveryPort ) } )
      break
    case "ios":
      list.push( { question: qsTr( "Is Local Network allowed?" ),
                   //: The operating system's own words: use what that system shows in this language.
                   answer: qsTr( "In Settings, %1: turn on Local Network." ).arg( Qt.application.name ) } )
      break
    }
    return list
  }

  function searchAgain()
  {
    appController.searchUsersAgain()
    firstContactController.restart()
  }

  contentWidth: width
  contentHeight: content_column.implicitHeight + 48
  clip: true
  boundsBehavior: Flickable.StopAtBounds

  ColumnLayout
  {
    id: content_column
    width: Math.min( parent.width - 32, first_contact_panel.readableWidth )
    x: ( parent.width - width ) / 2
    y: Math.max( 24, ( first_contact_panel.height - implicitHeight ) / 2 )
    spacing: 14

    // The logo, its rings moving while BeeBEEP looks: they stop with the title's change to "has not found anyone".
    SearchPulse
    {
      objectName: "firstContactSearchPulse"
      Layout.alignment: Qt.AlignHCenter
      looking: first_contact_panel.looking
    }

    PlainLabel
    {
      objectName: "firstContactTitle"
      Layout.fillWidth: true
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.WordWrap
      font.pointSize: theme.fontSizeBody + 2
      font.weight: Font.DemiBold
      color: theme.textPrimaryColor
      text: first_contact_panel.looking
        ? qsTr( "%1 is looking for other users on this network…" ).arg( Qt.application.name )
        : qsTr( "%1 has not found anyone on this network yet" ).arg( Qt.application.name )
      Accessible.role: Accessible.Heading
      Accessible.name: text
    }

    // At once: the other device needs only BeeBEEP.
    PlainLabel
    {
      visible: first_contact_panel.looking
      Layout.fillWidth: true
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      text: qsTr( "Install %1 on another computer or phone on the same network: it appears here by itself." ).arg( Qt.application.name )
    }

    // One line each: "This device: <first>", then "and <next>".
    Repeater
    {
      model: first_contact_panel.looking ? first_contact_panel.ownAddresses : []

      delegate: Label
      {
        required property string modelData
        required property int index

        objectName: index === 0 ? "firstContactOwnAddress" : "firstContactOwnAddress" + index
        Layout.fillWidth: true
        Layout.topMargin: index === 0 ? 0 : -10 // the lines of one list, closer than the paragraphs
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        color: theme.textPrimaryColor
        textFormat: Text.StyledText // styled: our own words, this computer's own addresses in bold
        text: ( index === 0 ? qsTr( "This device: %1" )
                              //: The last item of a list like 'A, B and C'.
                              : qsTr( "and %1" ) ).arg( "<b>" + modelData + "</b>" )
        Accessible.name: ( index === 0 ? qsTr( "This device: %1" )
                                         //: The last item of a list like 'A, B and C'.
                                         : qsTr( "and %1" ) ).arg( modelData )
      }
    }

    // What the firewall says: a certain block at once, under this device's
    // address; a "may" once looking is over. Then it follows the heading,
    // before "almost always the network", which a read verdict contradicts.
    FirewallNotice
    {
      objectName: "firewallNotice"
      Layout.fillWidth: true
      verdict: first_contact_panel.firewallVerdict
      rowName: firstContactController.firewallRowName
      why: firstContactController.firewallWhy
      wayOut: firstContactController.firewallWayOut
      visible: hasMessage && ( verdict === "blocked" || !first_contact_panel.looking )
      onActionRequested: firstContactController.openFirewallSettings()
    }

    // After a search that asked every address around this one and heard
    // nobody: what it learned, then the ways through an isolating network,
    // in the panel's large type -- the likely causes would only guess.
    PlainLabel
    {
      objectName: "firstContactNobodyAnswered"
      visible: first_contact_panel.nobodyAnswered
      Layout.fillWidth: true
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.WordWrap
      font.pointSize: theme.fontSizeBody + 2
      color: theme.textPrimaryColor
      //: The first-contact panel after a search heard nobody: %1 the app, %2 how many addresses it asked.
      //: %2 is a large number: the addresses asked, for example 254.
      text: qsTr( "%1 asked all %2 addresses of this network and nobody answered." ).arg( Qt.application.name ).arg( first_contact_panel.unansweredRunAddresses )
    }

    PlainLabel
    {
      objectName: "firstContactIsolationWays"
      visible: first_contact_panel.nobodyAnswered
      Layout.fillWidth: true
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.WordWrap
      font.pointSize: theme.fontSizeBody + 2
      color: theme.textSecondaryColor
      text: ( appController.bluetoothTurnedOffNote.length > 0 ? qsTr( "To connect anyway: plug this device, or the other one, into the network with a cable. Another %1 on the cable that both of you can reach also works: it acts as a bridge." ) : qsTr( "To connect anyway: plug this device, or the other one, into the network with a cable, or use Bluetooth. Another %1 on the cable that both of you can reach also works: it acts as a bridge." ) ).arg( Qt.application.name )
    }

    // After a while with nobody: the causes, likeliest first, and the ways out.
    Label
    {
      objectName: "firstContactCausesIntro"
      textFormat: Text.PlainText
      visible: !first_contact_panel.looking && !first_contact_panel.nobodyAnswered
      Layout.fillWidth: true
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      text: qsTr( "This usually takes a moment. When it takes longer, the network is almost always keeping the devices apart:" )
    }

    Repeater
    {
      model: first_contact_panel.looking || first_contact_panel.nobodyAnswered ? [] : first_contact_panel.causes

      delegate: RowLayout
      {
        required property var modelData
        required property int index
        Layout.fillWidth: true
        spacing: 10

        PlainLabel
        {
          Layout.alignment: Qt.AlignTop
          text: ( index + 1 ) + "."
          color: theme.accentColor
          font.weight: Font.DemiBold
          Accessible.ignored: true
        }

        ColumnLayout
        {
          Layout.fillWidth: true
          spacing: 2

          PlainLabel
          {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            color: theme.textPrimaryColor
            font.weight: Font.DemiBold
            text: modelData.question
          }

          PlainLabel
          {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            color: theme.textSecondaryColor
            text: modelData.answer
          }
        }
      }
    }

    // The two ways out, stacked and large: the first to try in the primary
    // look (filled), the other outlined, "or" between them.
    ColumnLayout
    {
      visible: !first_contact_panel.looking
      Layout.alignment: Qt.AlignHCenter
      Layout.fillWidth: false // a nested layout fills by default
      Layout.preferredWidth: Math.min( content_column.width, 320 )
      Layout.topMargin: 6
      spacing: 6

      ActionButton
      {
        objectName: "searchAgainButton"
        wide: true
        kind: "filled"
        Layout.fillWidth: true
        text: qsTr( "Search again" )
        iconName: "search"
        enabled: !appController.isSearching
        onClicked: first_contact_panel.searchAgain()
      }

      SearchDistanceControl
      {
        objectName: "searchDistanceControl"
        visible: firstContactController.searchDistanceMatters
        Layout.fillWidth: true
      }

      Label
      {
        textFormat: Text.PlainText
        Layout.alignment: Qt.AlignHCenter
        //: Between two ways of doing the same thing.
        text: qsTr( "or" ) // fits: one short word, centred
        color: theme.textSecondaryColor
        font.pointSize: theme.fontSizeCaption
      }

      ActionButton
      {
        objectName: "addUserButton"
        wide: true
        Layout.fillWidth: true
        text: qsTr( "Add a user" )
        iconName: "person-add"
        onClicked: first_contact_panel.addUserRequested( firstContactController.ownSubnetPrefix )
      }
    }

    Label
    {
      visible: !first_contact_panel.looking
      Layout.fillWidth: true
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      textFormat: Text.StyledText // styled: our own words, this computer's own addresses in bold
      text: first_contact_panel.ownAddresses.length > 1
        //: Names the button 'Add a user': use exactly that button's translation.
        ? qsTr( "With Add a user you find each other anyway: ask the other person for the number shown in their %1 (yours: %2)." )
            .arg( Qt.application.name ).arg( first_contact_panel.ownAddresses.map( address => "<b>" + address + "</b>" ).join( ", " ) )
        : first_contact_panel.ownAddress.length > 0
        //: Names the button 'Add a user': use exactly that button's translation.
        ? qsTr( "With Add a user you find each other anyway: ask the other person for the number shown in their %1 (yours is %2)." )
            .arg( Qt.application.name ).arg( "<b>" + first_contact_panel.ownAddress + "</b>" )
        //: Names the button 'Add a user': use exactly that button's translation.
        : qsTr( "With Add a user you find each other anyway: ask the other person for the number shown in their %1." ).arg( Qt.application.name )
    }
  }
}
