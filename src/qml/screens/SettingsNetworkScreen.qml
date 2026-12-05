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

// Settings > Network: what a colleague outside this LAN's own broadcast
// needs to find this device (the listening port, this device's addresses
// -- the other half of SearchUsersScreen.qml's address and port), how this
// installation takes part (relaying, the effort, the 5.x bridge, Bonjour,
// Bluetooth always on, IPv6), the import of an old installation, and the network password.
// First, while Windows' firewall keeps other devices out (FirewallNotice),
// its card: the whole explanation, the window that fixes it, and the switch
// that shows or hides the one-line banner on top, which opens this page here.
//
// **Two apply models on one page, by design**: every switch and choice
// page applies at once -- a toggle is a single, complete action with
// nothing to interrupt mid-edit. The network password needs real staging
// (an in-progress password must not reach Core on every keystroke): it
// has HomeScreen.qml's staged edit with Restore and Apply, and it is saved
// when the page stops being shown (its stack hidden: a tab left) and on
// Component.onDestruction (Back, another section chosen).
//
// **No restart**: appController.updateNetworkPassword() live-applies a real
// change (the network services restart, never the app); the caption under
// Apply says what happens, it is not an instruction.
//
// **The saved password is asked for, once, as the page opens**
// (appController.requestNetworkPassword()): it lives in the secret store,
// never in a property, and this page keeps it only while it is open.
SettingsPage
{
  id: network_page
  objectName: "settingsNetwork"
  title: qsTr( "Network" )

  property string savedNetworkPassword // requestNetworkPassword()'s answer; empty until it arrives

  readonly property bool networkSettingsChanged: use_network_password_switch.checked !== appController.localUseNetworkPassword
    || network_password_row.text.trim() !== network_page.savedNetworkPassword
  readonly property bool passwordBelowMinimum: password_meter.belowMinimum

  function loadNetworkSettingsFromController()
  {
    use_network_password_switch.checked = appController.localUseNetworkPassword
    network_password_row.text = network_page.savedNetworkPassword
  }

  function saveNetworkSettingsIfChanged()
  {
    if( !network_page.networkSettingsChanged || network_page.passwordBelowMinimum )
      return
    appController.updateNetworkPassword( use_network_password_switch.checked, network_password_row.text )
    network_page.savedNetworkPassword = network_password_row.text.trim() // as Core keeps it
  }

  function effortLevelTitle( level, managed )
  {
    if( managed )
      //: 'Managed' means set by the administrator.
      return qsTr( "Custom (managed)" )
    switch( level )
    {
    case "Normal": return qsTr( "Normal" )
    case "High": return qsTr( "High" )
    case "Max": return qsTr( "Max" )
    default: return level
    }
  }

  /** Settings > Network from the firewall's banner: its card in view, once the page has laid out. */
  function showFirewall()
  {
    Qt.callLater( function() { network_page.scrollToCard( firewall_cards ) } )
  }

  /**
   * A sentence on why the firewall blocks, from what was read (block-all, no administrator, ...), after the card's
   * text; empty while only the verdict is known.
   */
  function firewallReason( verdict )
  {
    if( verdict !== "blocked" )
      return ""
    //: Settings > Network's firewall card, while Windows Firewall blocks the program: why the list of users can still be full.
    const still_reaches = qsTr( "%1 still reaches others from this computer, but they cannot start a contact with you, and someone blocked like you cannot be seen." ).arg( Qt.application.name )
    const why = firstContactController.firewallWhy
    return why.length > 0 ? why + " " + still_reaches : still_reaches
  }

  function relayModeTitle( mode )
  {
    switch( mode )
    {
    case "Everyone": return qsTr( "For everyone" )
    case "ContactsOnly": return qsTr( "Only for my contacts" )
    case "Off": return qsTr( "Never" )
    default: return mode
    }
  }

  Component.onCompleted:
  {
    network_page.loadNetworkSettingsFromController()
    appController.requestNetworkPassword()
  }

  Connections
  {
    target: appController
    function onNetworkPasswordAnswered( password )
    {
      // Not typed over meanwhile: the field shows what is saved.
      const untouched = network_password_row.text === network_page.savedNetworkPassword
      network_page.savedNetworkPassword = password
      if( untouched )
        network_password_row.text = password
    }
    // Refused by the store: nothing changed, so the page shows again what is kept (the Shell says why).
    function onNetworkPasswordNotSaved()
    {
      network_page.savedNetworkPassword = ""
      use_network_password_switch.checked = appController.localUseNetworkPassword
      appController.requestNetworkPassword()
    }
  }
  Component.onDestruction: network_page.saveNetworkSettingsIfChanged()

  Connections
  {
    target: network_page.StackView.view
    function onShownChanged()
    {
      if( !network_page.StackView.view.shown )
        network_page.saveNetworkSettingsIfChanged()
    }
  }

  // What Windows' firewall does to BeeBEEP, while it keeps other devices out
  // (a certain block, another security program, an administrator's
  // policy): said here as long as it lasts, the banner on top hidden or
  // not. Its one action opens the system's window; a policy has none. A
  // peer of this network that came in anyway sets the verdict aside: then
  // only that, as a fact, with no action and no switch -- never on top.
  ColumnLayout
  {
    id: firewall_cards
    objectName: "firewallCards"
    readonly property bool disproved: typeof firewallNotice !== "undefined" && firewallNotice.disproved
    Layout.fillWidth: true
    visible: typeof firewallNotice !== "undefined" && ( firewallNotice.blocking || firewallNotice.disproved )
    spacing: 12

    NoticeBar
    {
      id: firewall_card
      objectName: "firewallCard"
      readonly property string verdict: typeof firewallNotice !== "undefined" ? firewallNotice.verdict : ""
      readonly property string reason: network_page.firewallReason( verdict )
      card: true
      warning: !firewall_cards.disproved
      iconName: firewall_cards.disproved ? "info" : "alert"
      Accessible.role: Accessible.StaticText
      Accessible.name: firewall_card.title.length > 0 ? firewall_card.title + ". " + firewall_card.text : firewall_card.text
      title:
      {
        if( firewall_cards.disproved )
          return ""
        switch( verdict )
        {
        case "blocked":
          //: The operating system's own words: use what that system shows in this language.
          return qsTr( "Windows Firewall is blocking %1: other devices cannot connect to this computer" ).arg( Qt.application.name )
        case "thirdParty":
          return qsTr( "Another security program may be keeping other devices from connecting to %1" ).arg( Qt.application.name )
        case "policy":
          return qsTr( "This computer's firewall is set by its administrator: other devices may not be able to connect to %1" ).arg( Qt.application.name )
        }
        return ""
      }
      text:
      {
        if( firewall_cards.disproved )
        {
          return verdict === "blocked"
            //: Settings > Network, when Windows' rules say the program is blocked but devices on the network did connect to it. Windows is the operating system's name.
            ? qsTr( "Windows' rules say %1 is blocked, yet devices on this network connected to it: the warning is set aside." ).arg( Qt.application.name )
            //: Settings > Network, when another security program or an administrator's policy may keep devices out, but devices on the network did connect.
            : qsTr( "A security program or a policy may keep devices out, yet devices on this network connected to %1: the warning is set aside." ).arg( Qt.application.name )
        }
        let way_out = ""
        switch( verdict )
        {
        case "blocked":
          way_out = firstContactController.firewallWayOut.length > 0
            ? firstContactController.firewallWayOut
            //: The operating system's own words: use what that system shows in this language.
            : qsTr( "In Allowed apps, choose Change settings and allow %1. Windows asks for an administrator to change it." ).arg( firstContactController.firewallRowName )
          break
        case "thirdParty":
          way_out = qsTr( "Allow %1 in that program." ).arg( Qt.application.name )
          break
        case "policy":
          way_out = qsTr( "Ask whoever manages this computer." )
          break
        }
        return firewall_card.reason.length > 0 ? firewall_card.reason + " " + way_out : way_out
      }

      ActionButton
      {
        objectName: "firewallCardAction"
        visible: !firewall_cards.disproved && ( firewall_card.verdict === "blocked" || firewall_card.verdict === "thirdParty" )
        kind: "filled"
        iconName: "settings"
        //: The operating system's own words: use what that system shows in this language.
        text: firewall_card.verdict === "blocked" && firstContactController.firewallWayOut.length === 0
          ? qsTr( "Open Allowed apps" )
          //: The operating system's own words: use what that system shows in this language.
          : qsTr( "Open Windows Security" )
        onClicked: firstContactController.openFirewallSettings()
      }
    }

    SettingsSection
    {
      Layout.fillWidth: true
      visible: !firewall_cards.disproved

      // The banner on top for this verdict: off is its "Don't show this
      // again", on brings it back at once.
      SettingsRow
      {
        id: firewall_banner_row
        objectName: "firewallBannerRow"
        iconName: "alert"
        title: qsTr( "Show the firewall's warning on top" )
        trailing: ToggleSwitch
        {
          objectName: "firewallBannerSwitch"
          Accessible.name: firewall_banner_row.title // the row's title: the switch has no text of its own
          checked: typeof firewallNotice !== "undefined" && firewallNotice.shownOnTop
          onToggled: firewallNotice.shownOnTop = checked
        }
      }
    }
  }

  SettingsSection
  {
    Layout.fillWidth: true

    SettingsRow
    {
      iconName: "wifi"
      title: qsTr( "Listening port" )
      value: appController.localListenPort > 0 ? String( appController.localListenPort ) : qsTr( "not started yet" )
    }

    SettingsRow
    {
      id: addresses_row
      readonly property var addresses: appController.localReachableAddresses()
      iconName: "transfer"
      title: qsTr( "This device's addresses" )
      subtitle: addresses.length > 0 ? addresses.join( "\n" ) : qsTr( "No reachable network address found yet." )
    }

    // Who this installation forwards relay envelopes for -- the three
    // modes and their explanations are RelayModeScreen.qml's; this row
    // only says which one is on.
    SettingsRow
    {
      iconName: "group"
      title: qsTr( "Relay messages for others" )
      value: network_page.relayModeTitle( appController.localRelayMode )
      navigates: true
      onClicked: network_page.StackView.view.push( Qt.resolvedUrl( "RelayModeScreen.qml" ) )
    }

    // The effort level: the choices and their explanations are
    // EffortLevelScreen.qml's.
    SettingsRow
    {
      iconName: "wifi"
      title: qsTr( "Network effort" )
      value: network_page.effortLevelTitle( appController.effortLevel, appController.effortLevelManaged )
      navigates: true
      onClicked: network_page.StackView.view.push( Qt.resolvedUrl( "EffortLevelScreen.qml" ) )
    }

    // The BeeBEEP 5.x bridge: only in a build that has it. Applied at
    // once -- the network restarts.
    SettingsRow
    {
      visible: appController.legacyBridgeAvailable
      iconName: "shield"
      title: qsTr( "Talk to BeeBEEP 5.x users" )
      // While 5.x users are on the network, the words of Shell's notice: update them.
      subtitle: typeof legacyPeersNotice !== "undefined" && legacyPeersNotice.peersOnNetwork
                ? qsTr( "Some people on this network still use BeeBEEP 5.x, which is less secure. Update every BeeBEEP on this network as soon as you can." )
                : qsTr( "Older BeeBEEP versions use weaker encryption. Changing this restarts the network." )
      trailing: ToggleSwitch
      {
        Accessible.name: qsTr( "Talk to BeeBEEP 5.x users" ) // the row's title: the switch has no text of its own
        checked: appController.legacyBridgeEnabled
        onToggled: appController.updateLegacyBridgeEnabled( checked )
      }
    }

    // Bonjour (mDNS) discovery, beside the broadcast: applied live.
    SettingsRow
    {
      iconName: "search"
      title: qsTr( "Find other devices with Bonjour" )
      //: Technical wording: mDNS is the name of a protocol.
      subtitle: qsTr( "Also look for other devices through Bonjour (mDNS), for networks where the broadcast does not reach." )
      trailing: ToggleSwitch
      {
        Accessible.name: qsTr( "Find other devices with Bonjour" ) // the row's title: the switch has no text of its own
        checked: appController.useBonjour
        onToggled: appController.updateUseBonjour( checked )
      }
    }

    // On the air over Bluetooth between searches, while the app is in
    // front: applied live. Until the system allows Bluetooth it waits,
    // said under the switch, with the one way to ask here -- only a tap
    // asks, never the app by itself.
    SettingsRow
    {
      id: bluetooth_always_on_row
      objectName: "bluetoothAlwaysOnRow"
      iconName: "bluetooth"
      title: qsTr( "Bluetooth always on" )
      //: Beside the "Bluetooth always on" option on a computer, where Bluetooth is off until turned on and not final yet.
      tag: appController.bluetoothExperimental ? qsTr( "Experimental" ) : ""
      subtitle: appController.bluetoothAllowed
        ? qsTr( "While BeeBEEP is open, your contacts nearby see you and can write to you without Wi-Fi. Turn it off if Wi-Fi gets slow." )
        : appController.bluetoothRefusal.length > 0 ? appController.bluetoothRefusal
        : qsTr( "Starts once BeeBEEP may use Bluetooth." )
      trailing: ToggleSwitch
      {
        Accessible.name: qsTr( "Bluetooth always on" ) // the row's title: the switch has no text of its own
        Accessible.description: bluetooth_always_on_row.tag // its tag, "Experimental" on a computer
        checked: appController.bluetoothAlwaysOn
        onToggled: appController.updateBluetoothAlwaysOn( checked )
      }
    }

    Item
    {
      Layout.fillWidth: true
      visible: !appController.bluetoothAllowed && appController.bluetoothRefusal.length === 0 && appController.bluetoothAlwaysOn
      implicitHeight: allow_bluetooth_button.implicitHeight + 24

      ActionButton
      {
        id: allow_bluetooth_button
        objectName: "allowBluetoothButton"
        anchors.centerIn: parent
        kind: "filled"
        iconName: "bluetooth"
        text: qsTr( "Allow Bluetooth" )
        onClicked: appController.allowBluetooth()
      }
    }

    // Which address family wins for a peer reachable over both: from
    // the next link on.
    SettingsRow
    {
      iconName: "wifi"
      title: qsTr( "Prefer IPv6 over IPv4" )
      //: Technical wording: IPv6 is the name of a protocol.
      subtitle: qsTr( "Applies to the next connection. The IPv6 announcement at startup follows only at the next start." )
      trailing: ToggleSwitch
      {
        Accessible.name: qsTr( "Prefer IPv6 over IPv4" ) // the row's title: the switch has no text of its own
        checked: appController.preferIPv6
        onToggled: appController.updatePreferIPv6( checked )
      }
    }

    SettingsRow
    {
      iconName: "lock"
      title: qsTr( "Use network password" )
      subtitle: qsTr( "A password shared by every BeeBEEP on this network. Leave off if this network has no such password." )
      trailing: ToggleSwitch
      {
        id: use_network_password_switch
        objectName: "useNetworkPasswordSwitch"
        Accessible.name: qsTr( "Use network password" ) // the row's title: the switch has no text of its own
      }
    }

    // No label: the switch row above names it; the placeholder says it too.
    // enter: nothing, by decision: Apply, or leaving the page, applies the password
    FieldRow
    {
      id: network_password_row
      objectName: "networkPasswordRow"
      visible: use_network_password_switch.checked
      placeholderText: qsTr( "Network password" )
      accessibleName: qsTr( "Network password" )
      secret: true
    }

    // **The meter** (PasswordMeter.qml): only advice, unless the administrator set a minimum.
    PasswordMeter
    {
      id: password_meter
      objectName: "networkPasswordMeter"
      password: network_password_row.text
      wanted: use_network_password_switch.checked
    }

    // **Said where the password is typed**: a 5.x sends a hash of it that can be attacked, whatever BeeBEEP does
    // (BeeBEEP itself never sends one first); only where the 5.x bridge is on.
    Label
    {
      objectName: "networkPasswordLegacyNote"
      visible: use_network_password_switch.checked && appController.legacyBridgeAvailable && appController.legacyBridgeEnabled
      Layout.fillWidth: true
      Layout.leftMargin: 14
      Layout.rightMargin: 14
      textFormat: Text.PlainText
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      font.pointSize: theme.fontSizeCaption
      text: qsTr( "BeeBEEP 5.x sends a hash of this password that can be attacked. To protect it fully, update every BeeBEEP 5.x on this network." )
    }

    Item
    {
      Layout.fillWidth: true
      visible: network_page.networkSettingsChanged
      implicitHeight: apply_column.implicitHeight + 24

      ColumnLayout
      {
        id: apply_column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 8

        RowLayout
        {
          Layout.alignment: Qt.AlignHCenter
          spacing: 12

          ActionButton
          {
            objectName: "networkRestoreButton"
            //: The button that restores the default value.
            text: qsTr( "Restore" )
            onClicked: network_page.loadNetworkSettingsFromController()
          }

          ActionButton
          {
            objectName: "networkApplyButton"
            kind: "filled"
            iconName: "check"
            text: qsTr( "Apply" )
            enabled: !network_page.passwordBelowMinimum
            onClicked: network_page.saveNetworkSettingsIfChanged()
          }
        }

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          wrapMode: Text.WordWrap
          horizontalAlignment: Text.AlignHCenter
          color: theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          text: qsTr( "Applying reconnects you to the network: the people you're currently talking to will briefly drop and reconnect." )
        }
      }
    }
  }
}
