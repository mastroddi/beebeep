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

// Pushed by ContactsScreen.qml's own "+" -- the single "find/add a
// user" entry point, a page rather than a Dialog: the app's own
// standing rule is that a Dialog is only for a yes/no confirmation ("do
// you really want to...", see e.g. DatabaseRecoveryScreen.qml's "start
// fresh" prompt or GroupDetailScreen.qml's leave-group one), never for
// real content like this screen's switches and fields -- that belongs
// on a full mobile page instead.
//
// Two actions, each with its own button, never one press doing both:
// "Search" runs whichever discovery mechanism(s) are switched on, and
// pops back to the live Users list; "Add a user", under the address, dials
// that host:port -- an address or a host name, a Tailscale MagicDNS one
// too -- for a colleague outside this LAN's own broadcast/multicast reach.
// "Search" is pinned at the bottom, never scrolled away; under it, how
// far the network search looks (SearchDistanceControl.qml, the
// first-contact panel's own), when a step
// can reach further than this device's own block of addresses; with the
// Network switch off there is no network search to set, and it is greyed.
// At the bottom, this device's own address(es) with a copy icon each --
// what a colleague asks for when it is their turn to add us -- the ones
// BeeBEEP announces on, a cable first (firstContactController).
// Every discovery mechanism (Bluetooth/broadcast/multicast) in one
// place, **the switches kept** (appController.searchBy*, the person's last
// choice): the Users list pulled down and "Search again" search the same
// ways; the address fields start empty on every visit (this screen is
// popped, not cached). All the actual search timing lives in
// Core::searchUsers()/isSearching()/searchCompleted() -- one shared
// window, 8 s, or longer with Bluetooth (a device is visible only while
// it searches), which the Search button follows.
//
// **The answer where the question was asked**: after Add a user the screen
// stays, and the line under the button says what happens -- the name
// looked up, the dial on its way, no answer yet (it keeps trying), the
// name not found (manualConnectController.state); once the colleague is
// online it pops back to the Users list. Add a user is enabled only for an
// address or a name spelled right and a port in range; a refusal of the
// network not started yet (the first second of a start) is said on the
// same line, the dial never held. **Deliberately scrolled, not moved**: on a
// phone the line starts at the bottom edge of the page, so a press brings the
// button and the whole line into sight (and again whenever the line grows, or
// the keyboard changes the page's height), until the person scrolls or edits
// the address; the line stays under the button, where an answer is looked for,
// and the button never moves from under the finger.
Item
{
  id: search_screen

  readonly property bool networkEnabled: appController.searchByNetwork
  readonly property bool bluetoothEnabled: appController.searchByBluetooth
  readonly property bool multicastEnabled: appController.searchByMulticast
  property string refusalText: ""
  property string testRefusalText: ""
  /** The address field's first characters: this network's prefix ("192.168.1."), when opened by the Users tab's "Add a user" on a /24. */
  property string hostPrefix: ""
  /** While true, every layout pass scrolls the address section into sight; the person's own scroll ends it. */
  property bool addressInSight: false
  /** After a press of Add a user: while true, the button and the line under it are kept in sight; the person's own scroll, or an edit of the address, ends it. */
  property bool statusInSight: false
  /** After a press of Test connection: while true, the test's button and its list are kept in sight as the list grows; the person's own scroll, or an edit of the address, ends it. */
  property bool testInSight: false
  /** "end": the page scrolled to its last card, This device -- the console's gui_show, for the screenshots. */
  property string scrolledTo
  onScrolledToChanged: if( scrolledTo === "end" ) scroll_timer.start()
  /** "host:port" written in the address field and Add a user pressed, as a person would -- gui_show again, for the screenshots. */
  property string connectAsked
  onConnectAskedChanged:
  {
    if( search_screen.connectAsked.length === 0 )
      return
    host_row.text = search_screen.connectAsked
    search_screen.connectAsked = "" // asked again, it dials again
    search_screen.splitPort()
    search_screen.performConnect()
  }

  /** "host:port" written in the address field and Test connection pressed, as a person would -- gui_show again, for the screenshots. */
  property string testAsked
  onTestAskedChanged:
  {
    if( search_screen.testAsked.length === 0 )
      return
    host_row.text = search_screen.testAsked
    search_screen.testAsked = ""
    search_screen.splitPort()
    search_screen.performTest()
  }

  readonly property bool anyMechanismEnabled: networkEnabled || bluetoothEnabled || multicastEnabled
  readonly property string connectState: manualConnectController.state
  readonly property bool connectBusy: connectState === "lookingUp" || connectState === "connecting"
  readonly property bool hostValid: manualConnectController.isValid( host_row.text.trim(), parseInt( port_row.text, 10 ) )

  Component.onCompleted:
  {
    manualConnectController.reset()
    connectionTestController.reset()
    // Opened to add a user: the prefix written, the cursor after it, the
    // keyboard up for the last number.
    if( search_screen.hostPrefix.length > 0 )
    {
      host_row.text = search_screen.hostPrefix
      Qt.callLater( function()
      {
        host_row.field.forceActiveFocus()
        host_row.field.cursorPosition = host_row.text.length
      } )
      search_screen.addressInSight = true
      search_screen.bringAddressInSight()
    }
  }

  // The address section in sight, not the discovery switches above it, and
  // the button with the line under it: 60 px above the field when the page
  // has room, less (never past the field's own top) when the line would
  // otherwise fall under the fold -- a page shortened by the keyboard, a
  // banner over it, a font that wraps one more line.
  // **Deliberately repeated on every size change** until the person
  // scrolls: one try at the start ran before the page had its height (a
  // push sizes it after onCompleted) and left the address under the fold.
  function bringAddressInSight()
  {
    if( !search_screen.addressInSight )
      return
    const margin = 16
    const field_y = host_row.mapToItem( content_flickable.contentItem, 0, 0 ).y
    const status_bottom = connect_status.mapToItem( content_flickable.contentItem, 0, connect_status.height ).y
    const wanted = Math.min( Math.max( field_y - 60, status_bottom + margin - content_flickable.height ), field_y )
    const last = Math.max( 0, content_flickable.contentHeight - content_flickable.height )
    content_flickable.contentY = Math.max( 0, Math.min( wanted, last ) )
  }

  // The button and the line under it in sight, scrolling down only as far as
  // that takes (never past the button's own top, never when they already are).
  function bringStatusInSight()
  {
    if( !search_screen.statusInSight )
      return
    const margin = 16
    const button_top = connect_button.mapToItem( content_flickable.contentItem, 0, 0 ).y
    const status_bottom = connect_status.mapToItem( content_flickable.contentItem, 0, connect_status.height ).y
    const wanted = Math.min( status_bottom + margin - content_flickable.height, button_top - margin )
    const last = Math.max( 0, content_flickable.contentHeight - content_flickable.height )
    if( wanted > content_flickable.contentY )
      content_flickable.contentY = Math.min( wanted, last )
  }

  // The test's button at the top of the page, its list under it: as much
  // of the list as the page holds, never scrolled past the button.
  function bringTestInSight()
  {
    if( !search_screen.testInSight )
      return
    const margin = 16
    const button_top = test_button.mapToItem( content_flickable.contentItem, 0, 0 ).y
    const last = Math.max( 0, content_flickable.contentHeight - content_flickable.height )
    content_flickable.contentY = Math.max( 0, Math.min( button_top - margin, last ) )
  }

  // What a change of the page's size or of the line asks for: the address
  // first (the start of the visit), then the answer (after a press).
  function keepInSight()
  {
    if( search_screen.addressInSight )
      search_screen.bringAddressInSight()
    else if( search_screen.testInSight )
      search_screen.bringTestInSight()
    else
      search_screen.bringStatusInSight()
  }

  // Set as the page is pushed, before its first layout: applied once it has slid in.
  Timer
  {
    id: scroll_timer
    interval: 300
    onTriggered: content_flickable.contentY = Math.max( 0, content_flickable.contentHeight - content_flickable.height )
  }

  function performSearch()
  {
    appController.searchUsersAgain()
    search_screen.StackView.view.back()
  }

  // An address with its port (pasted from "Your address", say): the port
  // into its own field, so the two fields never say different things.
  function splitPort()
  {
    const parts = manualConnectController.splitPort( host_row.text )
    if( parts.port === undefined )
      return
    port_row.text = String( parts.port )
    host_row.text = parts.host
  }

  function performConnect()
  {
    search_screen.addressInSight = false // the press is the person's own: the answer wins
    search_screen.testInSight = false
    search_screen.statusInSight = true
    search_screen.refusalText = ""
    manualConnectController.connectTo( host_row.text.trim(), parseInt( port_row.text, 10 ) )
    Qt.callLater( search_screen.bringStatusInSight )
  }

  // What the line under Add a user says: the refusal, else the dial's state,
  // else the caption.
  function statusText()
  {
    if( search_screen.refusalText.length > 0 )
      return search_screen.refusalText
    switch( search_screen.connectState )
    {
    case "lookingUp":
      return qsTr( "Looking up \"%1\"..." ).arg( manualConnectController.host )
    case "connecting":
      return qsTr( "Connecting to %1..." ).arg( manualConnectController.address )
    case "noAnswer":
      // Certain, through a third peer: it runs, and a relay reaches both of
      // us -- only the direct way is closed, and nothing on either device
      // would open it.
      if( manualConnectController.relayName.length > 0 )
        return qsTr( "%1 is online and you talk through %2, but this network keeps your two devices apart: a direct contact is not possible here." ).arg( manualConnectController.relayedName ).arg( manualConnectController.relayName )
      // Inside our own network the address was read from a running
      // BeeBEEP: what keeps the two apart is that device's firewall or a
      // Wi-Fi that keeps its devices apart, and there are ways round both.
      if( manualConnectController.targetOnOwnNetwork )
        return qsTr( "No answer from %1 yet, though it is on this network: still trying. Most likely a firewall on that device, or a Wi-Fi that keeps its devices apart (guest networks do). To connect anyway: plug this device, or the other one, into the network with a cable, or use Bluetooth. Another %2 on the cable that both of you can reach also works: it acts as a bridge." ).arg( manualConnectController.address ).arg( Qt.application.name )
      return qsTr( "No answer from %1 yet: still trying. Check the address and the port, and that %2 is running there." ).arg( manualConnectController.address ).arg( Qt.application.name )
    case "notFound":
      return qsTr( "\"%1\" was not found on the network. Check the name." ).arg( manualConnectController.host )
    case "notAllowed":
      // Nothing was dialed: the rc allows links only with the administrator's list.
      return qsTr( "%2 connects only to the addresses your administrator listed, and %1 is not one of them. Ask your administrator to add it." ).arg( manualConnectController.host ).arg( Qt.application.name )
    }
    // Where a colleague finds theirs needs no words: "This device" is right below.
    return qsTr( "An IPv4/IPv6 address or a host name (a Tailscale name works too) and its port." )
  }

  // Test connection: the same address and port, tested step by step
  // instead of dialed (ConnectionTestController); the answer is the list of
  // steps under the button, never a notification.
  function performTest()
  {
    search_screen.addressInSight = false
    search_screen.statusInSight = false
    search_screen.testInSight = true
    search_screen.testRefusalText = ""
    connectionTestController.start( host_row.text.trim(), parseInt( port_row.text, 10 ) ) // Core's refusal comes as startRefused()
    Qt.callLater( search_screen.bringTestInSight )
  }

  // Each step's own name in the list.
  function testStepTitle( step )
  {
    switch( step )
    {
    case "name": return qsTr( "Name" )
    //: A row of the connection test. Where the other device is: its address.
    case "place": return qsTr( "Where" )
    //: A row of the connection test. Whether the connection to it opened.
    case "tcp": return qsTr( "Connection" )
    //: A row of the connection test. Which program answered.
    case "answerer": return qsTr( "Who answered" )
    //: A row of the connection test. What the other device sees of you.
    case "theirView": return qsTr( "What it sees" )
    //: A row of the connection test. Whether the other device could reach you back.
    case "wayBack": return qsTr( "The way back" )
    //: A row of the connection test. What is on your device that may block the test.
    case "ourSide": return qsTr( "Your side" )
    }
    return ""
  }

  // One sentence per step, from its code and details.
  function testStepText( item )
  {
    const details = item.details
    const app = Qt.application.name
    if( item.verdict === "pending" )
      //: A row of the connection test. Shown while the answer has not come yet.
      return qsTr( "Waiting..." )
    if( item.verdict === "skipped" )
      return qsTr( "Not tried: an earlier step failed." )
    switch( item.step + "/" + item.code )
    {
    case "name/address": return qsTr( "%1 is an address: nothing to look up." ).arg( connectionTestController.host )
    case "name/found": return qsTr( "\"%1\" is %2." ).arg( connectionTestController.host ).arg( details.addresses.join( ", " ) )
    case "name/notFound": return qsTr( "\"%1\" was not found on the network." ).arg( connectionTestController.host )
    case "name/onlyThisDevice": return qsTr( "\"%1\" is this device itself." ).arg( connectionTestController.host )
    case "place/thisDevice": return qsTr( "The address belongs to this device." )
    case "place/ownNetwork":
      return details.network && details.network.length > 0 ? qsTr( "The address is on your network, %1." ).arg( details.network )
                                                             : qsTr( "The address is on your own network." )
    case "place/elsewhere": return qsTr( "The address is outside your networks: the way goes through a router or a VPN." )
    case "tcp/connected": return qsTr( "Port %1 answered in %2 ms." ).arg( connectionTestController.port ).arg( Math.max( 0, details.msecs ) )
    case "tcp/alreadyConnected": return qsTr( "Already connected." )
    case "tcp/refused": return qsTr( "Port %1 refused the connection: nothing listens there, or a firewall rejects it." ).arg( connectionTestController.port )
    case "tcp/noAnswer": return qsTr( "No answer on port %1." ).arg( connectionTestController.port )
    case "tcp/unreachable": return qsTr( "The address cannot be reached from here." )
    case "tcp/notAllowed": return qsTr( "Not tried: your administrator allows only the addresses on a list." )
    case "tcp/blocked": return qsTr( "Not tried: you blocked this address." )
    case "answerer/beebeep6":
      //: %1 is the name of the app, %2 its version.
      return details.version && details.version.length > 0 ? qsTr( "%1 %2 answered." ).arg( app ).arg( details.version ) : qsTr( "%1 answered." ).arg( app )
    case "answerer/beebeep5": return qsTr( "A 5.x client answered, an older version." )
    case "answerer/otherPassword":
      return details.orNewer ? qsTr( "%1 answered, under another network password or a newer version." ).arg( app )
                             : qsTr( "%1 answered, under another network password." ).arg( app )
    case "answerer/outOfSight": return qsTr( "%1 answered, but you share no circle." ).arg( app )
    case "answerer/incompatible": return qsTr( "%1 answered, with security settings that do not match yours." ).arg( app )
    case "answerer/otherProgram": return qsTr( "Another program answered on that port, not %1." ).arg( app )
    //: The connection test: a listener that said nothing, and a network password keeps the old greeting from being sent to it.
    case "answerer/notAskedWithPassword": return qsTr( "No %1 answered at that address. To keep a high level of security, %1 does not contact a 5.x client while a network password is in use." ).arg( app )
    //: 'It' is the other device that answered.
    case "theirView/matches": return qsTr( "It sees you at %1." ).arg( details.observedHost )
    //: 'It' is the other device that answered.
    case "theirView/notTheirAddress": return qsTr( "The address is not its own: a router or a VPN passes it on. It sees you at %1." ).arg( details.observedHost )
    case "theirView/notTheirPort": return qsTr( "The port is not its own (it listens on %1): a router passes it on." ).arg( details.listenPort )
    case "theirView/noReply":
    //: 'It' is the other device that answered.
    case "wayBack/noReply": return qsTr( "It did not answer the test." )
    case "theirView/olderVersion":
    //: 'It' is the other device that answered.
    case "wayBack/olderVersion": return qsTr( "Its version cannot answer the test." )
    case "theirView/notAvailable":
    case "wayBack/notAvailable": return qsTr( "A 5.x client cannot answer the test." )
    //: 'It' is the other device that answered.
    case "wayBack/connected": return qsTr( "It reached you back in %1 ms." ).arg( Math.max( 0, details.msecs ) )
    //: 'It' is the other device that answered.
    case "wayBack/refused": return qsTr( "It could not reach you back: refused." )
    //: 'It' is the other device that answered.
    case "wayBack/noAnswer": return qsTr( "It could not reach you back: no answer." )
    //: 'It' is the other device that answered.
    case "wayBack/unreachable": return qsTr( "It could not reach you back: no way to your address." )
    //: 'It' is the other device that answered.
    case "wayBack/rateLimited": return qsTr( "It did not try: too many tests in a row." )
    //: 'It' is the other device that answered.
    case "wayBack/notTried": return qsTr( "It did not try: it does not know where you are." )
    case "ourSide/listening": return qsTr( "%1 listens on port %2." ).arg( app ).arg( details.port )
    case "ourSide/notListening": return qsTr( "%1 is not listening for connections." ).arg( app )
    case "ourSide/firewallBlocks": return qsTr( "%1 listens on port %2, but this computer's firewall blocks it." ).arg( app ).arg( details.port )
    }
    return item.code
  }

  // The way out, from the first step that failed -- in the words the line
  // under Add a user uses for the same cases.
  function testCauseText( cause )
  {
    const app = Qt.application.name
    switch( cause )
    {
    case "none": return qsTr( "Everything works: you can add this user." )
    case "checkName": return qsTr( "Check the name, or write the address instead." )
    case "thisDevice": return qsTr( "That is this device: write the other device's address." )
    case "notAllowed": return qsTr( "%1 connects only to the addresses your administrator listed. Ask your administrator to add it." ).arg( app )
    case "blocked": return qsTr( "You blocked this address: unblock it to reach it." )
    case "notRunning": return qsTr( "Check the port, and that %1 is running there." ).arg( app )
    case "firewallOrIsolation": return qsTr( "Most likely a firewall on that device, or a Wi-Fi that keeps its devices apart (guest networks do). To connect anyway: plug this device, or the other one, into the network with a cable, or use Bluetooth. Another %1 on the cable that both of you can reach also works: it acts as a bridge." ).arg( app )
    case "routerOrVpn": return qsTr( "A router or a VPN on the way does not let it through: ask whoever runs that network." )
    case "notThere": return qsTr( "Nothing answers at that address: the device may be off or away." )
    case "networkPassword": return qsTr( "The two use different network passwords: with the same one on both, they meet." )
    case "noSharedCircle": return qsTr( "You share no circle: with one in common, you see each other." )
    case "incompatibleSettings": return qsTr( "Compare the security settings of the two." )
    case "otherProgram": return qsTr( "Another program uses that port: check the port %1 listens on there." ).arg( app )
    //: The way out after "No BeeBEEP answered at that address...": a search sends what a 5.x client dials on.
    case "olderDialsIn": return qsTr( "If a 5.x client runs there, start a search: it will contact you." )
    case "olderNotReached": return "" // no search reaches a 5.x there (the administrator announces only to a list): nothing to promise
    case "ourFirewall": return qsTr( "This computer's firewall keeps others from reaching you: allow %1 in it." ).arg( app )
    //: 'It' is the other device that answered.
    case "oneWay": return qsTr( "It cannot reach you back: you can reach it, but it cannot start a contact with you. A firewall on this device, or a network that lets only one way through." )
    case "notListening": return qsTr( "%1 is not listening: start it again." ).arg( app )
    }
    return ""
  }

  // What Copy puts on the clipboard: the test, step by step, for whoever helps.
  function testReportText()
  {
    let lines = [ qsTr( "Connection test: %1, port %2" ).arg( connectionTestController.host ).arg( connectionTestController.port ) ]
    const steps = connectionTestController.steps
    for( let index = 0; index < steps.length; ++index )
      lines.push( search_screen.testStepTitle( steps[ index ].step ) + ": " + search_screen.testStepText( steps[ index ] ) )
    if( search_screen.testCauseText( connectionTestController.cause ).length > 0 )
      lines.push( search_screen.testCauseText( connectionTestController.cause ) )
    return lines.join( "\n" )
  }

  // Core's refusal of the dial comes a turn after the press.
  Connections
  {
    target: manualConnectController
    function onDialRefused( refusal )
    {
      search_screen.refusalText = refusal === "networkNotStarted" ? qsTr( "The network is not started yet: try again in a moment." ) : ""
      Qt.callLater( search_screen.bringStatusInSight ) // a refusal changes the line without changing the page
    }
  }

  Connections
  {
    target: connectionTestController
    function onStartRefused( refusal )
    {
      search_screen.testRefusalText = refusal === "networkNotStarted" ? qsTr( "The network is not started yet: try again in a moment." )
                                    : refusal === "connectionTestRunning" ? qsTr( "Another test is running: wait for it to end." ) : ""
      Qt.callLater( search_screen.bringTestInSight )
    }
    function onStepCompleted( index )
    {
      const item = connectionTestController.steps[ index ]
      test_section.Accessible.announce( search_screen.testStepTitle( item.step ) + ": " + search_screen.testStepText( item ), Accessible.Polite )
    }
    function onFinished()
    {
      if( search_screen.testCauseText( connectionTestController.cause ).length > 0 )
        test_section.Accessible.announce( search_screen.testCauseText( connectionTestController.cause ), Accessible.Polite )
    }
  }

  // Connected: the colleague is on the Users list now. A result that
  // stays on this screen is also said: the focus is still on the button.
  onConnectStateChanged:
  {
    if( connectState === "connected" )
      search_screen.StackView.view.back()
    else if( connectState === "noAnswer" || connectState === "notFound" || connectState === "notAllowed" )
      connect_status.Accessible.announce( search_screen.statusText(), Accessible.Polite ) // not .text: its binding may not have run yet
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Find or add users" )
      onBackRequested: search_screen.StackView.view.back()
    }

    Flickable
    {
      id: content_flickable
      objectName: "searchUsersFlickable"
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 40
      clip: true
      ScrollBar.vertical: PageScrollBar { flickable: content_flickable }
      onContentHeightChanged: search_screen.keepInSight()
      onHeightChanged: search_screen.keepInSight()
      onMovingChanged:
      {
        if( moving )
        {
          search_screen.addressInSight = false
          search_screen.statusInSight = false
          search_screen.testInSight = false
        }
      }

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, search_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 20
        spacing: 18

        // What Medium and Far do, said where it scrolls: under the pinned Search it would make the pinned piece tall on a phone.
        PlainLabel
        {
          objectName: "searchUsersBeyondLine"
          visible: search_distance_control.visible && search_distance_control.beyondOwnNetwork
          Layout.fillWidth: true
          wrapMode: Text.WordWrap
          font.pointSize: theme.fontSizeCaption
          color: theme.textSecondaryColor
          text: search_distance_control.beyondLineText
        }

        SettingsSection
        {
          objectName: "addByAddressSection"
          Layout.fillWidth: true
          title: qsTr( "Add a user by address" )

          FieldRow
          {
            id: host_row
            /** The text's length before its last change: a jump of more than one character is a paste. */
            property int previousLength: 0
            label: qsTr( "IP address or host name" )
            placeholderText: qsTr( "e.g. 192.168.1.42 or office-pc.example.com" )
            // Split at once when it arrives whole (a paste, a dictation);
            // typed one character at a time, only when the field is left --
            // "office-pc:6" on its way to ":6475" is not a port yet.
            onTextChanged:
            {
              search_screen.statusInSight = false // another address: the line is the caption again
              search_screen.testInSight = false
              search_screen.refusalText = ""
              search_screen.testRefusalText = ""
              if( text.length - previousLength > 1 )
                search_screen.splitPort()
              previousLength = text.length
            }
            field.onEditingFinished: search_screen.splitPort()
            field.onAccepted: if( connect_button.enabled ) search_screen.performConnect()
          }

          FieldRow
          {
            id: port_row
            field.onAccepted: if( connect_button.enabled ) search_screen.performConnect() // Enter connects, as from the address
            label: qsTr( "Port" )
            text: "6475"
            field.inputMethodHints: Qt.ImhDigitsOnly
            field.validator: IntValidator { bottom: 1; top: 65535 }
          }
        }

        // The first-contact panel's own large button, the same look.
        ActionButton
        {
          id: connect_button
          wide: true
          kind: "filled"
          Layout.alignment: Qt.AlignHCenter
          Layout.preferredWidth: Math.min( content_column.width, 320 )
          text: qsTr( "Add a user" )
          iconName: "person-add"
          enabled: search_screen.hostValid && !search_screen.connectBusy
          onClicked: search_screen.performConnect()
        }

        PlainLabel
        {
          id: connect_status
          objectName: "connectStatus"
          Layout.fillWidth: true
          Layout.leftMargin: 14
          Layout.rightMargin: 14
          Layout.topMargin: -8
          wrapMode: Text.WordWrap
          horizontalAlignment: Text.AlignHCenter
          color: search_screen.refusalText.length > 0 || search_screen.connectState === "notFound" || search_screen.connectState === "notAllowed" ? theme.dangerColor : theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          text: search_screen.statusText()
          onYChanged: search_screen.bringStatusInSight()
          onHeightChanged: search_screen.bringStatusInSight()
        }

        // The other action on the same address: a test, not a contact --
        // outlined, second to Add a user.
        ActionButton
        {
          id: test_button
          objectName: "testConnectionButton"
          wide: true
          Layout.alignment: Qt.AlignHCenter
          Layout.preferredWidth: Math.min( content_column.width, 320 )
          text: connectionTestController.running ? qsTr( "Testing..." ) : qsTr( "Test connection" )
          iconName: "check"
          enabled: search_screen.hostValid && !connectionTestController.running
          onClicked: search_screen.performTest()
        }

        PlainLabel
        {
          Layout.fillWidth: true
          Layout.leftMargin: 14
          Layout.rightMargin: 14
          Layout.topMargin: -8
          visible: search_screen.testRefusalText.length > 0
          wrapMode: Text.WordWrap
          horizontalAlignment: Text.AlignHCenter
          color: theme.dangerColor
          font.pointSize: theme.fontSizeCaption
          text: search_screen.testRefusalText
        }

        SettingsSection
        {
          id: test_section
          objectName: "connectionTestSection"
          visible: connectionTestController.hasResult
          Layout.fillWidth: true
          title: qsTr( "Connection test: %1, port %2" ).arg( connectionTestController.host ).arg( connectionTestController.port )
          Accessible.role: Accessible.List
          Accessible.name: title

          Repeater
          {
            model: connectionTestController.steps

            delegate: Item
            {
              id: step_row

              required property var modelData
              required property int index

              readonly property string sentence: search_screen.testStepText( modelData )
              readonly property string verdict: modelData.verdict

              objectName: "connectionTestStep_" + modelData.step
              Layout.fillWidth: true
              implicitHeight: step_layout.implicitHeight + 20
              Accessible.role: Accessible.ListItem
              Accessible.name: search_screen.testStepTitle( modelData.step ) + ": " + sentence

              RowLayout
              {
                id: step_layout
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 12

                // The mark: its shape says the verdict, its colour only repeats it.
                Icon
                {
                  Layout.alignment: Qt.AlignTop
                  Layout.topMargin: 1
                  size: 18
                  name: step_row.verdict === "passed" ? "check"
                      : step_row.verdict === "failed" ? "close"
                      : step_row.verdict === "warning" ? "alert"
                      : step_row.verdict === "pending" ? "clock"
                      : step_row.verdict === "skipped" ? "more"
                      : "info"
                  color: step_row.verdict === "passed" ? theme.successColor
                       : step_row.verdict === "failed" ? theme.dangerColor
                       : step_row.verdict === "warning" ? theme.warningColor
                       : step_row.verdict === "info" ? theme.accentColor
                       : theme.textSecondaryColor
                }

                ColumnLayout
                {
                  Layout.fillWidth: true
                  spacing: 2

                  PlainLabel
                  {
                    Layout.fillWidth: true
                    text: search_screen.testStepTitle( step_row.modelData.step )
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.WordWrap
                    color: step_row.verdict === "skipped" ? theme.textDisabledColor : theme.textPrimaryColor
                  }

                  PlainLabel
                  {
                    Layout.fillWidth: true
                    text: step_row.sentence
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap // an address is one unbreakable token
                    font.pointSize: theme.fontSizeCaption
                    color: step_row.verdict === "skipped" ? theme.textDisabledColor : theme.textSecondaryColor
                  }
                }
              }

              Rectangle
              {
                visible: step_row.index < connectionTestController.steps.length - 1
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.leftMargin: 44
                height: 1
                color: theme.dividerColor
              }
            }
          }
        }

        // The way out, once the test is over.
        PlainLabel
        {
          objectName: "connectionTestCause"
          Layout.fillWidth: true
          Layout.leftMargin: 14
          Layout.rightMargin: 14
          Layout.topMargin: -8
          visible: connectionTestController.hasResult && text.length > 0
          wrapMode: Text.WordWrap
          horizontalAlignment: Text.AlignHCenter
          color: connectionTestController.cause === "none" ? theme.textSecondaryColor : theme.dangerColor
          font.pointSize: theme.fontSizeCaption
          text: search_screen.testCauseText( connectionTestController.cause )
        }

        RowLayout
        {
          Layout.alignment: Qt.AlignHCenter
          Layout.preferredWidth: Math.min( content_column.width, 320 )
          visible: connectionTestController.hasResult && !connectionTestController.running
          spacing: 12

          // For whoever helps: the whole test as text. Outlined and as tall
          // as the button beside it. The outcome is the button itself for a
          // moment -- a check and "Copied", then "Copy results" again -- said
          // to a screen reader too; as wide as the longer of the two labels,
          // so nothing beside it moves.
          ActionButton
          {
            id: copy_test_button
            objectName: "copyConnectionTestButton"
            wide: true
            readonly property bool copied: copied_timer.running
            iconName: copied ? "check" : "copy"
            text: copied ? qsTr( "Copied" ) : qsTr( "Copy results" )
            Layout.preferredWidth: Math.ceil( leftPadding + rightPadding + icon.width + spacing
                                              + Math.max( copy_word.advanceWidth, copied_word.advanceWidth ) ) + 2
            Accessible.description: qsTr( "The test, step by step, as text" )
            onClicked:
            {
              clipboardController.setText( search_screen.testReportText() )
              copied_timer.restart()
              copy_test_button.Accessible.announce( qsTr( "Copied" ), Accessible.Polite )
            }

            TextMetrics { id: copy_word; font: copy_test_button.font; text: qsTr( "Copy results" ) }
            TextMetrics { id: copied_word; font: copy_test_button.font; text: qsTr( "Copied" ) }
            Timer { id: copied_timer; interval: 2000 }
          }

          ActionButton
          {
            objectName: "addTestedUserButton"
            wide: true
            kind: "filled"
            Layout.fillWidth: true
            visible: connectionTestController.cause === "none"
            text: qsTr( "Add this user" )
            iconName: "person-add"
            enabled: !search_screen.connectBusy
            onClicked: search_screen.performConnect()
          }
        }

        // The ways Search looks, after the address form: the empty panel's
        // "Add a user" sends the person here for the form, which comes first.
        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Discovery" )

          SettingsRow
          {
            iconName: "wifi"
            title: qsTr( "Network" )
            subtitle: qsTr( "Look for people on this Wi-Fi or cable." )
            trailing: ToggleSwitch
            {
              Accessible.name: qsTr( "Network" ) // the row's title: the switch has no text of its own
              checked: search_screen.networkEnabled
              onToggled: appController.searchByNetwork = checked
            }
          }

          // Refused at the last search: where the system allows it, in place
          // of the explanation; off the air for another cause: why, and what
          // to do -- a warning when the network password's keys are missing,
          // since then there is no Bluetooth at all.
          SettingsRow
          {
            id: bluetooth_search_row
            objectName: "bluetoothSearchRow"
            readonly property bool warns: appController.bluetoothRefusal.length === 0 && appController.bluetoothSearchProblemIsWarning
            iconName: warns ? "alert" : "bluetooth"
            title: qsTr( "Bluetooth" )
            //: Beside the "Bluetooth" switch of a search on a computer, where Bluetooth is off until turned on and not final yet.
            tag: appController.bluetoothExperimental ? qsTr( "Experimental" ) : ""
            subtitle: appController.bluetoothRefusal.length > 0 ? appController.bluetoothRefusal
                    : appController.bluetoothSearchProblem.length > 0 ? appController.bluetoothSearchProblem
                    : qsTr( "Find nearby devices directly, without a shared Wi-Fi network." )
            subtitleColor: warns ? theme.dangerColor : theme.textSecondaryColor
            trailing: ToggleSwitch
            {
              Accessible.name: qsTr( "Bluetooth" ) // the row's title: the switch has no text of its own
              Accessible.description: bluetooth_search_row.tag // its tag, "Experimental" on a computer
              checked: search_screen.bluetoothEnabled
              onToggled: appController.searchByBluetooth = checked
            }
          }

          SettingsRow
          {
            iconName: "transfer"
            title: qsTr( "Multicast" )
            subtitle: qsTr( "Also look across the office's other networks. Some networks block it." )
            trailing: ToggleSwitch
            {
              Accessible.name: qsTr( "Multicast" ) // the row's title: the switch has no text of its own
              checked: search_screen.multicastEnabled
              onToggled: appController.searchByMulticast = checked
            }
          }
        }

        SettingsSection
        {
          objectName: "ownAddressSection"
          visible: firstContactController.ownAddresses.length > 0
          Layout.fillWidth: true
          title: qsTr( "This device" )

          Repeater
          {
            model: firstContactController.ownAddresses

            delegate: SettingsRow
            {
              id: own_address_row

              required property string modelData
              required property int index

              // What the copy icon puts on the clipboard: as the host field
              // above takes it, the port after the address.
              readonly property string copyText: appController.localListenPort > 0 ? modelData + ":" + appController.localListenPort : modelData

              objectName: "ownAddressRow" + index
              iconName: "wifi"
              // "<address> : <port>" joined without a qsTr(): no words in it.
              title: modelData + ( appController.localListenPort > 0 ? " : " + appController.localListenPort : "" )
              subtitle: index === 0 ? qsTr( "Tell it to whoever adds you by address." ) : ""

              trailing: IconButton
              {
                objectName: "copyOwnAddressButton" + own_address_row.index
                subtle: true
                name: "copy"
                text: qsTr( "Copy" ) // the accessible name and the tooltip: the picture's word
                Accessible.description: own_address_row.title
                onClicked:
                {
                  clipboardController.setText( own_address_row.copyText )
                  confirm( qsTr( "Copied" ) )
                }
              }
            }
          }
        }
      }
    }

    // The one action this whole screen exists for, pinned at the bottom: the
    // wide filled button, never scrolled away by the sections under it. "Add
    // a user" and "Test connection" are their sections' own.
    PinnedActionBar
    {
      Layout.fillWidth: true
      readableWidth: 320

      // Search with how far it reaches under it, one pinned piece, as on the Users list's own panel.
      ColumnLayout
      {
        Layout.fillWidth: true
        spacing: 0

        ActionButton
        {
          id: search_button
          objectName: "searchButton"
          Layout.fillWidth: true
          wide: true
          kind: "filled"
          iconName: "search"
          text: appController.isSearching
            ? qsTr( "Searching..." )
            //: The verb: a button, or the hint of a search field.
            : qsTr( "Search" )
          enabled: search_screen.anyMechanismEnabled && !appController.isSearching
          onClicked: search_screen.performSearch()
        }

        SearchDistanceControl
        {
          id: search_distance_control
          objectName: "searchDistanceControl"
          showsBeyondLine: false // said at the top of the content instead
          visible: firstContactController.searchDistanceMatters
          enabled: search_screen.networkEnabled
          opacity: enabled ? 1 : 0.5
          Layout.fillWidth: true
        }
      }
    }
  }
}
