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

// What the system's firewall does to BeeBEEP, said where an empty Users
// list explains itself: one message, at most one action, from the
// verdict SmartFirewallJudge reached on what Windows itself reports.
//
// **"Is blocking" only when it is certain**: Windows' own rules say so.
// Another firewall or an administrator's policy decides over what can be
// read, so those say "may be blocking". A verdict that lets BeeBEEP
// through, or one not known, shows nothing at all.
//
// **The action never changes anything itself**: it opens the system's own
// window, where Windows asks for an administrator if one is needed.
Rectangle
{
  id: firewall_notice

  /** SmartFirewallJudge's word for the current verdict: "blocked", "thirdParty", "policy" show something. */
  property string verdict: ""

  /** How "Allowed apps" names this program, for the sentence that sends the person there. */
  property string rowName: Qt.application.name

  /** Why "blocked" is, from the facts read (FirstContactController.firewallWhy): said before the way out. */
  property string why: ""

  /** The way out when it is not Allowed apps (FirstContactController.firewallWayOut): Windows Security's own switch. */
  property string wayOut: ""

  /** True when this verdict has something to say. */
  readonly property bool hasMessage: message.length > 0

  readonly property string message:
  {
    switch( verdict )
    {
    case "blocked":
      //: The operating system's own words: use what that system shows in this language.
      return qsTr( "Windows Firewall is blocking %1 on this network: its question was not answered, or was refused." ).arg( Qt.application.name )
    case "thirdParty":
      return qsTr( "Another security program controls the firewall on this computer, and it may be blocking %1." ).arg( Qt.application.name )
    case "policy":
      return qsTr( "This computer's firewall is set by its administrator, and it may be blocking %1." ).arg( Qt.application.name )
    }
    return ""
  }

  readonly property string detail:
  {
    switch( verdict )
    {
    case "blocked":
    {
      const way_out = wayOut.length > 0
        ? wayOut
        //: The operating system's own words: use what that system shows in this language.
        : qsTr( "In Allowed apps, choose Change settings and allow %1. Windows asks for an administrator to change it." ).arg( rowName )
      return why.length > 0 ? why + " " + way_out : way_out
    }
    case "thirdParty":
      return qsTr( "Allow %1 in that program." ).arg( Qt.application.name )
    case "policy":
      return qsTr( "Ask whoever manages this computer." )
    }
    return ""
  }

  readonly property string actionText:
  {
    switch( verdict )
    {
    case "blocked":
      if( wayOut.length > 0 )
        //: The operating system's own words: use what that system shows in this language.
        return qsTr( "Open Windows Security" )
      //: The operating system's own words: use what that system shows in this language.
      return qsTr( "Open Allowed apps" )
    case "thirdParty":
      //: The operating system's own words: use what that system shows in this language.
      return qsTr( "Open Windows Security" )
    }
    return ""
  }

  /** The action was pressed: whoever placed the notice opens the window. */
  signal actionRequested()

  visible: hasMessage
  implicitHeight: notice_column.implicitHeight + 24
  radius: 8
  color: theme.warningBannerColor
  border.width: 1
  border.color: theme.warningBannerBorderColor

  ColumnLayout
  {
    id: notice_column
    anchors.fill: parent
    anchors.margins: 12
    spacing: 8

    RowLayout
    {
      Layout.fillWidth: true
      spacing: 10

      Image
      {
        Layout.alignment: Qt.AlignTop
        Layout.preferredWidth: 22
        Layout.preferredHeight: 22
        source: "qrc:/icons/alert.svg"
        sourceSize: Qt.size( 22 * Screen.devicePixelRatio, 22 * Screen.devicePixelRatio )
        Accessible.ignored: true
      }

      PlainLabel
      {
        objectName: "firewallNoticeMessage"
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignLeft
        font.weight: Font.DemiBold
        color: theme.textPrimaryColor
        text: firewall_notice.message
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
      }
    }

    PlainLabel
    {
      objectName: "firewallNoticeDetail"
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      horizontalAlignment: Text.AlignLeft
      color: theme.textSecondaryColor
      text: firewall_notice.detail
    }

    ActionButton
    {
      objectName: "firewallNoticeAction"
      wide: true
      visible: firewall_notice.actionText.length > 0
      Layout.alignment: Qt.AlignHCenter
      Layout.fillWidth: true
      Layout.maximumWidth: 320
      text: firewall_notice.actionText
      onClicked: firewall_notice.actionRequested()
    }
  }
}
