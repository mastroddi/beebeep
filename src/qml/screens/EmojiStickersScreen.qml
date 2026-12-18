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

// Settings > Emoji and stickers: the large emoji switch. **One section per
// kind, more to come**: the animations' and the sticker packs' sections join
// this page later, each its own SettingsSection below this one.
SettingsPage
{
  id: emoji_stickers_page

  // A pack's row, the words of its code to come (the animations pack, each
  // sticker pack): worded and translated before it, so every language has
  // them on the day it lands. **Deliberately never called until then**: a
  // function, not a property, so no instance holds the list.
  function packRowWords()
  {
    return [
      //: A pack's second line: %1 its version, %2 its size ("12.4 MB").
      QT_TR_NOOP( "Version %1 · %2" ),
      //: The name a screen reader says for a pack's switch: %1 the pack's name.
      QT_TR_NOOP( "Use %1" ),
      //: A pack's state while its switch is off. As in the Apps tab.
      QT_TR_NOOP( "Turned off" ),
      QT_TR_NOOP( "Remove" ),
      //: The name a screen reader says for a pack's Remove: %1 the pack's name.
      QT_TR_NOOP( "Remove %1" )
    ]
  }
  objectName: "emojiStickersScreen"
  title: qsTr( "Emoji and stickers" )

  SettingsSection
  {
    Layout.fillWidth: true

    // On by default, as Telegram's "big emoji"; the switch lives on this
    // device only (EmojiController, [Emoji] Large).
    SettingsRow
    {
      objectName: "largeEmojiRow"
      iconName: "smile"
      //: A message made only of emoji is shown larger, as on Telegram.
      title: qsTr( "Large emoji" )
      subtitle: qsTr( "A message of emoji only is shown larger. When off, every message is shown at the text's size." )
      showDivider: false
      trailing: ToggleSwitch
      {
        objectName: "largeEmojiSwitch"
        Accessible.name: qsTr( "Large emoji" ) // the row's title: the switch has no text of its own
        checked: emojiController.largeEmoji
        onToggled: emojiController.largeEmoji = checked
      }
    }
  }

  // The packs are installed from the catalogue; each pack's own row joins this section once a pack can be installed.
  SettingsSection
  {
    Layout.fillWidth: true
    visible: catalogueController.available

    SettingsRow
    {
      objectName: "emojiPacksRow"
      iconName: "apps"
      //: The list of Mini Apps and packs that BeeBEEP's site offers to install.
      title: qsTr( "Catalogue" )
      //: What is turned off is the catalogue of Mini Apps (or of emoji and sticker packs), not a person.
      subtitle: !catalogueController.fetchAllowed ? qsTr( "Turned off by your administrator." ) : qsTr( "Emoji and sticker packs to install" )
      navigates: catalogueController.fetchAllowed
      enabled: catalogueController.fetchAllowed
      showDivider: false
      onClicked: emoji_stickers_page.StackView.view.push( Qt.resolvedUrl( "CatalogueScreen.qml" ) )
    }
  }
}
