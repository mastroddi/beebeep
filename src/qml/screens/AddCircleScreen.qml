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

// "Add a circle", pushed from Settings > Privacy's Circles card. First the
// circles heard on this network, ours left out, each with how many
// announce it: picking one instead of typing is what keeps three people
// from writing three spellings of one circle. Under them a field for a new
// name, whose refusal is said under it as it is typed; Add stays disabled
// while the name would be refused. A circle added, the page goes back to
// the card that shows it.
Item
{
  id: add_circle_screen
  objectName: "addCircleScreen"

  /** What the name's field holds -- the console's gui_show types one for the screenshots. */
  property alias typedName: name_row.text
  /** Asked once as the page opens: a list moving under the finger would make a touch pick the wrong circle. */
  property var heard: []

  Component.onCompleted: circlesController.askHeardCircles()

  Connections
  {
    target: circlesController
    function onHeardCirclesAnswered( answered ) { add_circle_screen.heard = answered }
  }

  function addAndGoBack( name )
  {
    if( circlesController.add( name ) )
      add_circle_screen.StackView.view.back()
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Add a circle" )
      onBackRequested: add_circle_screen.StackView.view.back()
    }

    Flickable
    {
      id: flickable
      objectName: "addCircleFlickable"
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 32
      clip: true
      ScrollBar.vertical: PageScrollBar { flickable: flickable }

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, add_circle_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 18

        SettingsSection
        {
          objectName: "heardSection"
          Layout.fillWidth: true
          title: qsTr( "Among people you're connected with" )

          Repeater
          {
            model: add_circle_screen.heard

            SettingsRow
            {
              required property var modelData

              objectName: "heardCircleRow"
              iconName: "circle"
              showsChevron: false // a touch adds it: no page behind
              title: modelData.name
              value: qsTr( "%n person(s)", "", modelData.count )
              subtitle: modelData.refusal
              enabled: modelData.refusal.length === 0
              navigates: true
              onClicked: add_circle_screen.addAndGoBack( modelData.name )
            }
          }

          SettingsRow
          {
            objectName: "nothingHeardRow"
            visible: add_circle_screen.heard.length === 0
            title: qsTr( "None of the people you're connected with has another circle yet." )
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "New circle" )

          FieldRow
          {
            id: name_row
            objectName: "newCircleRow"
            label: qsTr( "Name" )
            errorText: circlesController.refusalOf( name_row.text )
            field.onAccepted: if( circlesController.canAdd( name_row.text ) ) add_circle_screen.addAndGoBack( name_row.text )
          }
        }
      }
    }

    // The page's way on, pinned under the list: never scrolled away by the circles heard.
    PinnedActionBar
    {
      Layout.fillWidth: true
      readableWidth: add_circle_screen.StackView.view?.readableWidth ?? width

      ActionButton
      {
        objectName: "addCircleButton"
        wide: true
        kind: "filled"
        Layout.fillWidth: true
        //: A button: the verb.
        text: qsTr( "Add" )
        iconName: "plus"
        enabled: circlesController.canAdd( name_row.text )
        onClicked: add_circle_screen.addAndGoBack( name_row.text )
      }
    }
  }
}
