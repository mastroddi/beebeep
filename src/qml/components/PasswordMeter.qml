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

// How well a typed network password protects: the word in the text colour,
// the colour on a bar beside it -- never colour alone -- with a hint when
// weak and, when the administrator set a minimum, a line when below it.
// Only advice unless that minimum is set. Said once each time the band
// changes, never at every keystroke. One meter for Settings > Network and
// the first run's network password.
Item
{
  id: password_meter

  /** The password typed, as the field holds it. */
  property string password
  /** Shown only while wanted by its page (its switch on, say) and something is typed. */
  property bool wanted: true

  readonly property int level: appController.passwordProtection( password_meter.password )
  // The administrator's minimum ([Network] MinimumPasswordProtection), checked here to say so; Core refuses it too.
  readonly property bool belowMinimum: password_meter.wanted && appController.minimumPasswordProtection >= 0
    && password_meter.level < appController.minimumPasswordProtection

  Layout.fillWidth: true
  visible: password_meter.wanted && password_meter.password.trim().length > 0
  implicitHeight: meter_column.implicitHeight + 8

  onLevelChanged:
  {
    if( visible )
      meter_label.Accessible.announce( meter_label.text, Accessible.Polite )
  }

  ColumnLayout
  {
    id: meter_column
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    anchors.leftMargin: 14
    anchors.rightMargin: 14
    spacing: 4

    RowLayout
    {
      spacing: 8

      Rectangle
      {
        implicitWidth: 28
        implicitHeight: 6
        radius: 3
        color: password_meter.level === 2 ? theme.successColor : password_meter.level === 1 ? theme.warningColor : theme.dangerColor
        Accessible.ignored: true
      }

      Label
      {
        id: meter_label
        objectName: "networkPasswordMeterLabel"
        Layout.fillWidth: true
        textFormat: Text.PlainText
        wrapMode: Text.WordWrap
        color: theme.textPrimaryColor
        font.pointSize: theme.fontSizeCaption
        text: password_meter.level === 2 ? qsTr( "Protection: strong" )
            : password_meter.level === 1 ? qsTr( "Protection: medium" ) : qsTr( "Protection: weak" )
        Accessible.role: Accessible.StaticText
        Accessible.name: text
      }
    }

    Label
    {
      objectName: "networkPasswordWeakHint"
      visible: password_meter.level === 0
      Layout.fillWidth: true
      textFormat: Text.PlainText
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      font.pointSize: theme.fontSizeCaption
      text: qsTr( "Longer is stronger: try a few ordinary words you will remember." )
      Accessible.role: Accessible.StaticText
      Accessible.name: text
    }

    Label
    {
      objectName: "networkPasswordBelowMinimum"
      visible: password_meter.belowMinimum
      Layout.fillWidth: true
      textFormat: Text.PlainText
      wrapMode: Text.WordWrap
      color: theme.dangerColor
      font.pointSize: theme.fontSizeCaption
      text: qsTr( "The administrator asks for a stronger password on this network" )
      Accessible.role: Accessible.StaticText
      Accessible.name: text
    }
  }
}
