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
import "../components/TextSizeText.js" as TextSizeText

// How large BeeBEEP writes, pushed from SettingsAppearanceScreen.qml's
// "Text size" row: five steps over the device's own text size, which they
// multiply. Persisted by themeController itself (Appearance/TextSize) and
// applied the moment a row is tapped -- this very page grows under the
// finger, and the sample above the steps shows a message as it will be read.
Item
{
  id: text_size_screen
  objectName: "textSizeScreen"

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Text size" )
      onBackRequested: text_size_screen.StackView.view.back()
    }

    Flickable
    {
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 32
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, text_size_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        // A message as a chat draws it: the received bubble's own colours and shape.
        Rectangle
        {
          Layout.maximumWidth: parent.width
          implicitWidth: Math.ceil( sample_label.implicitWidth ) + 24
          implicitHeight: sample_label.implicitHeight + 20
          Layout.fillWidth: sample_label.implicitWidth + 24 > content_column.width
          radius: theme.bubbleRadius
          color: theme.bubbleReceivedColor
          border.width: 1
          border.color: theme.bubbleBorderColor

          PlainLabel
          {
            id: sample_label
            objectName: "textSizeSample"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            horizontalAlignment: Text.AlignLeft
            //: A sample message on the page that chooses the text size: it only shows how large a message will be. Any short everyday sentence will do.
            text: qsTr( "Shall we have lunch together at one?" )
            color: theme.textPrimaryColor
            wrapMode: Text.Wrap
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true

          Repeater
          {
            model: TextSizeText.steps

            delegate: ChoiceRow
            {
              required property string modelData

              objectName: "textSize" + modelData
              title: TextSizeText.title( modelData )
              //: Under "Default", the middle of the text sizes.
              description: modelData === "Default" ? qsTr( "As large as the device writes everywhere else." ) : ""
              checked: themeController.textSize === modelData
              onClicked: themeController.textSize = modelData
            }
          }
        }
      }
    }
  }
}
