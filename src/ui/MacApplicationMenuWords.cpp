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


#include "MacApplicationMenuWords.h"

#include <QtGlobal>

const QList<std::pair<const char*, const char*>>& MacApplicationMenuWords::all()
{
  // Qt's own source texts, exactly (qcocoamenuitem.mm): a different one would never be asked for.
  static const QList<std::pair<const char*, const char*>> words = {
    //: The start of this language's Settings... menu item: Qt moves an item that starts so into the macOS application menu.
    { "QCocoaMenuItem", QT_TRANSLATE_NOOP( "QCocoaMenuItem", "Setting" ) },
    //: This language's Quit menu item, or its start: Qt moves an item that starts so into the macOS application menu.
    { "QCocoaMenuItem", QT_TRANSLATE_NOOP( "QCocoaMenuItem", "Quit" ) },
    //: The start of this language's About BeeBEEP menu item -- or its end, where the name comes first.
    { "QCocoaMenuItem", QT_TRANSLATE_NOOP( "QCocoaMenuItem", "About" ) },
    //: The macOS application menu, in this language's macOS words (%1: BeeBEEP).
    { "MAC_APPLICATION_MENU", QT_TRANSLATE_NOOP( "MAC_APPLICATION_MENU", "About %1" ) },
    //: The macOS application menu, in this language's macOS words: today its Settings item.
    { "MAC_APPLICATION_MENU", QT_TRANSLATE_NOOP( "MAC_APPLICATION_MENU", "Preferences..." ) },
    //: The macOS application menu, in this language's macOS words.
    { "MAC_APPLICATION_MENU", QT_TRANSLATE_NOOP( "MAC_APPLICATION_MENU", "Services" ) },
    //: The macOS application menu, in this language's macOS words (%1: BeeBEEP).
    { "MAC_APPLICATION_MENU", QT_TRANSLATE_NOOP( "MAC_APPLICATION_MENU", "Hide %1" ) },
    //: The macOS application menu, in this language's macOS words.
    { "MAC_APPLICATION_MENU", QT_TRANSLATE_NOOP( "MAC_APPLICATION_MENU", "Hide Others" ) },
    //: The macOS application menu, in this language's macOS words.
    { "MAC_APPLICATION_MENU", QT_TRANSLATE_NOOP( "MAC_APPLICATION_MENU", "Show All" ) },
    //: The macOS application menu, in this language's macOS words (%1: BeeBEEP).
    { "MAC_APPLICATION_MENU", QT_TRANSLATE_NOOP( "MAC_APPLICATION_MENU", "Quit %1" ) },
  };
  return words;
}
