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

// "Add users", pushed by ContactsScreen.qml's own "+": a page rather than
// a Dialog, which here is only for a yes/no confirmation.
//
// **One question, one filled button**, pinned: somebody's address, or a
// network to look in. One field under two tabs, User and Network; the same
// button adds the one or adds the other and searches it. A search of our own
// network is "Refresh users", in the Users list; how every search looks is
// the last row's own page (SearchWaysScreen.qml).
//
// **The tab follows the text** until the person picks one: what can only be
// a network moves to Network, and back when the text goes on into something
// else. The focus never leaves the field; the tab's name is said. Picked by
// hand, a tab stays until the field is emptied. Where the administrator lets
// no network be added there are no tabs.
//
// **Nothing is refused while typing**: a refusal comes at the press, under
// the field in place of its help, and goes at the next change. The button
// is off only while the field is empty; Enter does what the button does.
//
// **The answer where the question was asked**: a person is added at the
// press and the line under the field says how it goes -- the name looked up,
// the dial on its way, no answer yet (it keeps trying), the name not found
// (manualConnectController.state); once they are online the page pops back
// to Users. A network pops back at once: the banner there counts. A dial
// asked in the first second of a start is said on the same line.
//
// **"Added addresses" is a list of addresses, not of people**: who answers
// at each, and Remove, with no confirmation since writing it again brings it
// back. The hosts file's lines and the administrator's are read-only.
//
// At the bottom, this device's own address(es) with a copy icon each, what
// a colleague asks for when it is their turn to add us
// (firstContactController).
Item
{
  id: search_screen

  readonly property int userTab: 0
  readonly property int networkTab: 1

  /** The tab shown: userTab or networkTab. */
  property int tab: userTab
  /** The person picked the tab: the text moves it no more, until the field is emptied. */
  property bool tabPicked: false
  /** Why the last press added nothing (AddressFieldReader's word), shown until the text changes. */
  property string refusal: ""
  property string testRefusalText: ""
  /** The field's first characters: this network's prefix ("192.168.1."), when opened by the Users tab's "Add a user" on a /24. */
  property string hostPrefix: ""
  /** After a press: while true, the line under the field is kept in sight; the person's own scroll, or a change of the text, ends it. */
  property bool statusInSight: false
  /** After a press of Test connection: while true, the test's button and its list are kept in sight as the list grows; the person's own scroll, or a change of the text, ends it. */
  property bool testInSight: false
  /** "list" or "end": the page scrolled to the added addresses, or to its last card -- the console's gui_show, for the screenshots. */
  property string scrolledTo
  onScrolledToChanged: if( scrolledTo.length > 0 ) scroll_timer.start()
  /** Written in the field, as a person would, and nothing pressed -- gui_show again, for the screenshots. */
  property string textAsked
  onTextAskedChanged: if( textAsked.length > 0 ) address_row.text = textAsked
  /** The tab picked, as a person would: "user" or "network" -- gui_show again, for the screenshots. */
  property string tabAsked
  onTabAskedChanged: if( tabAsked.length > 0 ) pickTab( tabAsked === "network" ? networkTab : userTab )
  /** Written in the field and the button pressed, as a person would -- gui_show again, for the screenshots. */
  property string connectAsked
  onConnectAskedChanged:
  {
    if( search_screen.connectAsked.length === 0 )
      return
    address_row.text = search_screen.connectAsked
    search_screen.connectAsked = "" // asked again, it dials again
    search_screen.performAdd()
  }

  /** Written in the field and Test connection pressed, as a person would -- gui_show again, for the screenshots. */
  property string testAsked
  onTestAskedChanged:
  {
    if( search_screen.testAsked.length === 0 )
      return
    address_row.text = search_screen.testAsked
    search_screen.testAsked = ""
    search_screen.performTest()
  }

  readonly property string connectState: manualConnectController.state
  readonly property bool networkChosen: tab === networkTab && addedAddressesController.networksAllowed
  readonly property bool fieldEmpty: address_row.composedText.trim().length === 0

  Component.onCompleted:
  {
    manualConnectController.reset()
    connectionTestController.reset()
    addedAddressesController.active = true
    // Opened to add a user: the prefix written, the cursor after it, the
    // keyboard up for the last number.
    if( search_screen.hostPrefix.length > 0 )
    {
      address_row.text = search_screen.hostPrefix
      Qt.callLater( function()
      {
        address_row.field.forceActiveFocus()
        address_row.field.cursorPosition = address_row.text.length
      } )
    }
  }
  Component.onDestruction: addedAddressesController.active = false

  function pickTab( index )
  {
    search_screen.tabPicked = !search_screen.fieldEmpty || index === search_screen.networkTab
    search_screen.showTab( index )
  }

  function showTab( index )
  {
    if( search_screen.tab === index )
      return
    search_screen.tab = index
    search_screen.refusal = ""
    search_screen.testRefusalText = ""
    manualConnectController.reset()
    connectionTestController.reset()
  }

  // The text changed: what was said of the one before goes, and the tab follows what it is now.
  function followText()
  {
    search_screen.statusInSight = false
    search_screen.testInSight = false
    search_screen.refusal = ""
    search_screen.testRefusalText = ""
    manualConnectController.reset()
    const empty = address_row.text.trim().length === 0 // read here: fieldEmpty may not have followed yet
    if( empty )
      search_screen.tabPicked = false
    if( search_screen.tabPicked || empty || !addedAddressesController.networksAllowed )
      return
    const index = addedAddressesController.isOnlyNetwork( address_row.text ) ? search_screen.networkTab : search_screen.userTab
    if( index === search_screen.tab )
      return
    search_screen.showTab( index )
    address_row.Accessible.announce( kind_tabs.tabs[ index ].text, Accessible.Polite )
  }

  // The line under the field in sight, scrolling only as far as that takes.
  function bringStatusInSight()
  {
    if( !search_screen.statusInSight )
      return
    const margin = 16
    const field_top = address_row.mapToItem( content_flickable.contentItem, 0, 0 ).y
    const status_bottom = connect_status.mapToItem( content_flickable.contentItem, 0, connect_status.height ).y
    const last = Math.max( 0, content_flickable.contentHeight - content_flickable.height )
    const lowest = Math.max( 0, field_top - margin )
    const wanted = Math.min( status_bottom + margin - content_flickable.height, lowest )
    content_flickable.contentY = Math.max( 0, Math.min( last, Math.min( lowest, Math.max( content_flickable.contentY, wanted ) ) ) )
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

  function keepInSight()
  {
    if( search_screen.testInSight )
      search_screen.bringTestInSight()
    else
      search_screen.bringStatusInSight()
  }

  // Set as the page is pushed, before its first layout: applied once it has slid in.
  Timer
  {
    id: scroll_timer
    interval: 300
    onTriggered:
    {
      const last = Math.max( 0, content_flickable.contentHeight - content_flickable.height )
      content_flickable.contentY = search_screen.scrolledTo === "list" ? Math.min( last, added_section.mapToItem( content_flickable.contentItem, 0, 0 ).y - 12 ) : last
    }
  }

  // The button, and Enter in the field: what the tab shown does.
  function performAdd()
  {
    if( search_screen.fieldEmpty )
      return
    search_screen.testInSight = false
    search_screen.statusInSight = true
    search_screen.refusal = ""
    if( search_screen.networkChosen )
      addedAddressesController.addNetwork( address_row.text )
    else if( manualConnectController.connectTo( address_row.text.trim() ).length > 0 )
      search_screen.refuse( "notAnAddressOrName" )
    Qt.callLater( search_screen.bringStatusInSight )
  }

  function refuse( refusal )
  {
    search_screen.refusal = refusal
    address_row.Accessible.announce( search_screen.refusalText( refusal ), Accessible.Polite )
    Qt.callLater( search_screen.bringStatusInSight ) // a refusal changes the line without changing the page
  }

  function refusalText( refusal )
  {
    const app = Qt.application.name
    switch( refusal )
    {
    case "notAnAddressOrName": return qsTr( "This is neither an address nor a computer name." )
    case "thisDevice": return qsTr( "That is this device: write the other device's address." )
    case "blocked": return qsTr( "You blocked this address: unblock it to reach it." )
    case "notListed": return qsTr( "%2 connects only to the addresses your administrator listed, and %1 is not one of them. Ask your administrator to add it." ).arg( address_row.text.trim() ).arg( app )
    case "usersFull": return qsTr( "The list is full: remove an address you no longer use." )
    //: 'User' is the name of the other tab: use exactly its translation.
    case "nameNotNetwork": return qsTr( "A name is one computer: add it under User." )
    case "notANetwork": return qsTr( "This is not a network. Write it as 192.168.205.0/24." )
    //: 'User' is the name of the other tab: use exactly its translation.
    case "ipv6Network": return qsTr( "Only IPv4 networks can be searched. Add the person's address under User." )
    //: 'User' is the name of the other tab: use exactly its translation.
    case "oneComputer": return qsTr( "This is one computer, not a network: add it under User." )
    case "publicNetwork": return qsTr( "This is a public network: %1 searches only private ones." ).arg( app )
    case "tooLarge": return qsTr( "This network is too large: the largest is a /20, about 4,000 addresses." )
    case "networksFull": return qsTr( "There is no room for this network: remove one you no longer use." )
    //: Names the switch 'Network' and the page 'How %1 searches': use exactly their translations.
    case "networkSearchOff": return qsTr( "The Network search is off: turn it on in \"How %1 searches\"." ).arg( app )
    case "networkNotStarted": return qsTr( "The network is not started yet: try again in a moment." )
    }
    return ""
  }

  // What the line under the field says when nothing is refused: how the dial goes, else the tab's help.
  function statusText()
  {
    if( search_screen.networkChosen )
      return search_screen.networkHelp()
    if( manualConnectController.targetBlocked && search_screen.connectState !== "idle" )
      return search_screen.refusalText( "blocked" ) // a name that leads to a blocked address: nothing is dialed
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
        return ( appController.bluetoothTurnedOffNote.length > 0 ? qsTr( "No answer from %1 yet, though it is on this network: still trying. Most likely a firewall on that device, or a Wi-Fi that keeps its devices apart (guest networks do). To connect anyway: plug this device, or the other one, into the network with a cable. Another %2 on the cable that both of you can reach also works: it acts as a bridge." ) : qsTr( "No answer from %1 yet, though it is on this network: still trying. Most likely a firewall on that device, or a Wi-Fi that keeps its devices apart (guest networks do). To connect anyway: plug this device, or the other one, into the network with a cable, or use Bluetooth. Another %2 on the cable that both of you can reach also works: it acts as a bridge." ) ).arg( manualConnectController.address ).arg( Qt.application.name )
      return qsTr( "No answer from %1 yet: still trying. Check the address and the port, and that %2 is running there." ).arg( manualConnectController.address ).arg( Qt.application.name )
    case "notFound":
      return qsTr( "\"%1\" was not found on the network. Check the name." ).arg( manualConnectController.host )
    case "notAllowed":
      // Nothing was dialed: the rc allows links only with the administrator's list.
      return qsTr( "%2 connects only to the addresses your administrator listed, and %1 is not one of them. Ask your administrator to add it." ).arg( manualConnectController.host ).arg( Qt.application.name )
    }
    return qsTr( "For example 192.168.205.32 or office-pc.example.com. Add the port after a colon if it is not 6475." )
  }

  // Where the network written would be looked in and for how long, before anything is pressed.
  function networkHelp()
  {
    const reach = search_screen.fieldEmpty ? {} : addedAddressesController.networkReach( address_row.text )
    if( reach.seconds === undefined )
      return qsTr( "For example 192.168.205.0/24, or a colleague's address. Your IT department knows the network of an office." )
    if( reach.seconds < 60 )
      //: Where and for how long a network would be searched: its first and last address.
      return qsTr( "Looks from %1 to %2, about %n second(s).", "", reach.seconds ).arg( reach.first ).arg( reach.last )
    //: Where and for how long a network would be searched: its first and last address.
    return qsTr( "Looks from %1 to %2, about %n minute(s).", "", Math.round( reach.seconds / 60 ) ).arg( reach.first ).arg( reach.last )
  }

  // Who answers at an added address, or who wrote the line.
  function rowText( row )
  {
    if( row.origin === "hostsFile" )
      return qsTr( "From beehosts.ini" )
    if( row.origin === "administrator" )
      return qsTr( "From your administrator" )
    const app = Qt.application.name
    switch( row.state )
    {
    case "online": return qsTr( "%1, online" ).arg( row.userName )
    case "notOnline": return qsTr( "%1, not online" ).arg( row.userName )
    case "nameNotFound": return qsTr( "Name not found: %1 tries again" ).arg( app )
    case "blocked": return search_screen.refusalText( "blocked" )
    case "network": return row.onlineUsers > 0 ? qsTr( "%n person(s) online", "", row.onlineUsers ) : qsTr( "Nobody online" )
    case "notSearched": return qsTr( "Not searched: your administrator does not allow it" )
    }
    return qsTr( "No answer yet: %1 keeps trying" ).arg( app )
  }

  // **A second press in a row does nothing**: the next row has come under the finger, and it is another address.
  Timer { id: removed_timer; interval: 500 }

  function removeRow( index )
  {
    if( removed_timer.running )
      return
    removed_timer.start()
    const row = addedAddressesController.rows[ index ]
    const by_keyboard = added_rows.itemAt( index ).removeButton.visualFocus
    const rows_left = addedAddressesController.rows.filter( other => other.origin === "added" ).length - 1
    addedAddressesController.remove( row.line )
    added_section.Accessible.announce( qsTr( "%1 removed" ).arg( row.title ), Accessible.Polite )
    // The keyboard's place: the row that comes up, else the one above, else the field. **Only for the keyboard**: a
    // finger's press would bring a phone's own keyboard up with the field.
    if( by_keyboard && rows_left === 0 )
      address_row.field.forceActiveFocus( Qt.TabFocusReason )
    else if( by_keyboard )
      search_screen.rowToFocus = Math.min( index, rows_left - 1 ) // once the rows are made again, with their number
  }

  /** The row whose Remove takes the keyboard when the list has changed; -1 none. */
  property int rowToFocus: -1

  function focusRow()
  {
    const row = added_rows.itemAt( search_screen.rowToFocus )
    search_screen.rowToFocus = -1
    if( row )
      row.removeButton.forceActiveFocus( Qt.TabFocusReason )
  }

  // "Near · Network, Bluetooth": what is on, never what is off.
  function searchWaysText()
  {
    const ways = []
    if( appController.searchByNetwork )
      ways.push( qsTr( "Network" ) )
    if( appController.searchByBluetooth )
      ways.push( qsTr( "Bluetooth" ) )
    if( appController.searchByMulticast )
      ways.push( qsTr( "Multicast" ) )
    if( ways.length === 0 )
      return qsTr( "No search is on" )
    const distance = [ qsTr( "Near" ), qsTr( "Medium" ), qsTr( "Far" ) ][ firstContactController.searchDistance ]
    return ( appController.searchByNetwork && firstContactController.searchDistanceMatters ? distance + " · " : "" ) + ways.join( ", " )
  }

  // Test connection: the same address and port, tested step by step
  // instead of dialed (ConnectionTestController); the answer is the list of
  // steps under the button, never a notification.
  function performTest()
  {
    search_screen.statusInSight = false
    search_screen.testInSight = true
    search_screen.refusal = ""
    search_screen.testRefusalText = connectionTestController.start( address_row.text.trim() ).length > 0
      ? search_screen.refusalText( "notAnAddressOrName" ) : "" // Core's own refusal comes as startRefused()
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
    case "firewallOrIsolation": return ( appController.bluetoothTurnedOffNote.length > 0 ? qsTr( "Most likely a firewall on that device, or a Wi-Fi that keeps its devices apart (guest networks do). To connect anyway: plug this device, or the other one, into the network with a cable. Another %1 on the cable that both of you can reach also works: it acts as a bridge." ) : qsTr( "Most likely a firewall on that device, or a Wi-Fi that keeps its devices apart (guest networks do). To connect anyway: plug this device, or the other one, into the network with a cable, or use Bluetooth. Another %1 on the cable that both of you can reach also works: it acts as a bridge." ) ).arg( app )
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

  // Core's answers come a turn after the press.
  Connections
  {
    target: manualConnectController
    function onDialRefused( refusal ) { search_screen.refuse( refusal ) }
  }

  Connections
  {
    target: addedAddressesController
    function onChanged()
    {
      if( search_screen.rowToFocus >= 0 )
        Qt.callLater( search_screen.focusRow )
    }
    function onNetworkAdded() { search_screen.StackView.view.back() } // the Users list's banner counts
    function onNetworkRefused( refusal ) { search_screen.refuse( refusal ) }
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
  // stays on this screen is also said: the focus is elsewhere.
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
      title: qsTr( "Add users" )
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

        SettingsSection
        {
          objectName: "addByAddressSection"
          Layout.fillWidth: true
          title: qsTr( "Add by address" )

          Item
          {
            objectName: "addKindTabsRow"
            visible: addedAddressesController.networksAllowed
            Layout.fillWidth: true
            implicitHeight: kind_tabs.implicitHeight + 12

            SegmentedTabs
            {
              id: kind_tabs
              objectName: "addKindTabs"
              anchors.left: parent.left
              anchors.right: parent.right
              anchors.bottom: parent.bottom
              anchors.leftMargin: 14
              anchors.rightMargin: 14
              Accessible.name: qsTr( "Add by address" )
              //: A tab of the "Add users" page: the field below takes one person's address.
              tabs: [ { text: qsTr( "User" ), iconName: "user" }, { text: qsTr( "Network" ), iconName: "wifi" } ]
              currentIndex: search_screen.tab
              onPicked: index => search_screen.pickTab( index )
            }
          }

          FieldRow
          {
            id: address_row
            objectName: "addressRow"
            label: search_screen.networkChosen ? qsTr( "Network, or an address in it" ) : qsTr( "Address or computer name" )
            field.inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase | Qt.ImhNoFullscreen
            onTextChanged: search_screen.followText()
            field.onAccepted: search_screen.performAdd() // Enter adds, as the button
          }

          PlainLabel
          {
            id: connect_status
            objectName: "connectStatus"
            readonly property bool refused: search_screen.refusal.length > 0
            readonly property bool failed: !search_screen.networkChosen && ( search_screen.connectState === "notFound" || search_screen.connectState === "notAllowed"
                                                                            || ( search_screen.connectState !== "idle" && manualConnectController.targetBlocked ) )
            Layout.fillWidth: true
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            Layout.topMargin: -4
            Layout.bottomMargin: 12
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            color: refused || failed ? theme.dangerColor : theme.textSecondaryColor
            font.pointSize: theme.fontSizeCaption
            text: refused ? search_screen.refusalText( search_screen.refusal ) : search_screen.statusText()
            onYChanged: search_screen.bringStatusInSight()
            onHeightChanged: search_screen.bringStatusInSight()
          }

          // Another thing to do with the same address, quieter: a test adds nobody.
          Item
          {
            visible: !search_screen.networkChosen
            Layout.fillWidth: true
            implicitHeight: test_button.implicitHeight + 4

            Rectangle
            {
              anchors.left: parent.left
              anchors.right: parent.right
              anchors.top: parent.top
              height: 1
              color: theme.dividerColor
            }

            ActionButton
            {
              id: test_button
              objectName: "testConnectionButton"
              kind: "text"
              anchors.centerIn: parent
              width: Math.min( implicitWidth, parent.width - 28 )
              text: connectionTestController.running ? qsTr( "Testing..." ) : qsTr( "Test connection" )
              enabled: !search_screen.fieldEmpty && !connectionTestController.running
              onClicked: search_screen.performTest()
            }
          }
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
              clipboardController.setText( search_screen.testReportText() ) // copies: "Copy results", a button that says it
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
            onClicked: search_screen.performAdd()
          }
        }

        SettingsSection
        {
          id: added_section
          objectName: "addedAddressesSection"
          Layout.fillWidth: true
          title: qsTr( "Added addresses" )

          PlainLabel
          {
            objectName: "addedAddressesEmpty"
            visible: addedAddressesController.rows.length === 0
            Layout.fillWidth: true
            Layout.margins: 14
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            font.pointSize: theme.fontSizeCaption
            color: theme.textSecondaryColor
            text: qsTr( "The addresses and networks you add stay here. %1 tries them at every start and every search." ).arg( Qt.application.name )
          }

          // **Counted, not listed**: the rows change whenever somebody comes or goes, and a new list each time would
          // make every row again and take the keyboard's focus from its button. Only a row more or less makes them again.
          Repeater
          {
            id: added_rows
            model: addedAddressesController.rows.length
            onItemAdded: Qt.callLater( added_section.updateDividers )
            onItemRemoved: Qt.callLater( added_section.updateDividers )

            delegate: SettingsRow
            {
              id: added_row

              required property int index

              readonly property var rowData: addedAddressesController.rows[ index ] ?? ( {} )
              readonly property alias removeButton: remove_button

              objectName: "addedAddressRow" + index
              iconName: rowData.network ? "wifi" : "user"
              title: rowData.title ?? ""
              subtitle: rowData.origin ? search_screen.rowText( rowData ) : ""
              subtitleColor: rowData.state === "blocked" ? theme.dangerColor : theme.textSecondaryColor

              trailing: ActionButton
              {
                id: remove_button
                objectName: "removeAddedAddressButton" + added_row.index
                visible: added_row.rowData.origin === "added"
                kind: "danger"
                text: qsTr( "Remove" )
                Accessible.name: qsTr( "Remove %1" ).arg( added_row.title )
                onClicked: search_screen.removeRow( added_row.index )
              }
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

              trailing: CopyButton
              {
                objectName: "copyOwnAddressButton" + own_address_row.index
                value: own_address_row.copyText
                valueName: own_address_row.title
              }
            }
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "More" )

          SettingsRow
          {
            objectName: "searchWaysRow"
            iconName: "search"
            title: qsTr( "How %1 searches" ).arg( Qt.application.name )
            subtitle: search_screen.searchWaysText()
            navigates: true
            onClicked: search_screen.StackView.view.push( Qt.resolvedUrl( "SearchWaysScreen.qml" ) )
          }
        }
      }
    }

    // The page's one action, never scrolled away by the list under the field.
    PinnedActionBar
    {
      Layout.fillWidth: true
      readableWidth: 320

      ActionButton
      {
        id: add_button
        objectName: "addButton"
        Layout.fillWidth: true
        wide: true
        kind: "filled"
        iconName: search_screen.networkChosen ? "search" : "person-add"
        text: search_screen.networkChosen ? qsTr( "Add network and search" ) : qsTr( "Add a user" )
        enabled: !search_screen.fieldEmpty
        onClicked: search_screen.performAdd()
      }
    }
  }
}
