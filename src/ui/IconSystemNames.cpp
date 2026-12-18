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

#include "IconSystemNames.h"

#include <QHash>

namespace
{

/** Our name -> SF Symbol, one row per icon of assets/icons/ that Apple draws. */
const QHash<QString, QString>& appleSymbols()
{
  static const QHash<QString, QString> c_symbols = {
    { QStringLiteral( "alert" ), QStringLiteral( "exclamationmark.triangle" ) },
    { QStringLiteral( "app-window" ), QStringLiteral( "macwindow" ) },
    { QStringLiteral( "apps-fill" ), QStringLiteral( "square.grid.3x3.fill" ) },
    { QStringLiteral( "apps" ), QStringLiteral( "square.grid.3x3" ) },
    { QStringLiteral( "archive" ), QStringLiteral( "archivebox" ) },
    { QStringLiteral( "arrow-down-left" ), QStringLiteral( "arrow.down.left" ) },
    { QStringLiteral( "arrow-down" ), QStringLiteral( "arrow.down" ) },
    { QStringLiteral( "arrow-up-right" ), QStringLiteral( "arrow.up.right" ) },
    { QStringLiteral( "arrow-up" ), QStringLiteral( "arrow.up" ) },
    { QStringLiteral( "back" ), QStringLiteral( "chevron.backward" ) },
    { QStringLiteral( "ball" ), QStringLiteral( "soccerball" ) },
    { QStringLiteral( "battery" ), QStringLiteral( "battery.100percent" ) },
    { QStringLiteral( "bell-off" ), QStringLiteral( "bell.slash" ) },
    { QStringLiteral( "bell" ), QStringLiteral( "bell" ) },
    { QStringLiteral( "block" ), QStringLiteral( "nosign" ) },
    { QStringLiteral( "briefcase" ), QStringLiteral( "briefcase" ) },
    { QStringLiteral( "bulb" ), QStringLiteral( "lightbulb" ) },
    { QStringLiteral( "cable" ), QStringLiteral( "cable.connector.horizontal" ) },
    { QStringLiteral( "camera" ), QStringLiteral( "camera" ) },
    { QStringLiteral( "car" ), QStringLiteral( "car" ) },
    { QStringLiteral( "chat-fill" ), QStringLiteral( "bubble.left.fill" ) },
    { QStringLiteral( "chat" ), QStringLiteral( "bubble.left" ) },
    { QStringLiteral( "check" ), QStringLiteral( "checkmark" ) },
    { QStringLiteral( "checklist" ), QStringLiteral( "checklist" ) },
    { QStringLiteral( "chevron-down" ), QStringLiteral( "chevron.down" ) },
    { QStringLiteral( "chevron-left" ), QStringLiteral( "chevron.left" ) },
    { QStringLiteral( "chevron-right" ), QStringLiteral( "chevron.right" ) },
    { QStringLiteral( "chevron-up" ), QStringLiteral( "chevron.up" ) },
    { QStringLiteral( "clock" ), QStringLiteral( "clock" ) },
    { QStringLiteral( "close" ), QStringLiteral( "xmark" ) },
    { QStringLiteral( "code" ), QStringLiteral( "chevron.left.forwardslash.chevron.right" ) },
    { QStringLiteral( "coffee" ), QStringLiteral( "cup.and.saucer" ) },
    { QStringLiteral( "copy" ), QStringLiteral( "doc.on.doc" ) },
    { QStringLiteral( "deleted" ), QStringLiteral( "nosign" ) },
    { QStringLiteral( "edit" ), QStringLiteral( "pencil" ) },
    { QStringLiteral( "export-apple" ), QStringLiteral( "square.and.arrow.up" ) },
    { QStringLiteral( "export" ), QStringLiteral( "square.and.arrow.up" ) },
    { QStringLiteral( "eye-off" ), QStringLiteral( "eye.slash" ) },
    { QStringLiteral( "eye" ), QStringLiteral( "eye" ) },
    { QStringLiteral( "file" ), QStringLiteral( "doc" ) },
    { QStringLiteral( "flag" ), QStringLiteral( "flag" ) },
    { QStringLiteral( "folder" ), QStringLiteral( "folder" ) },
    { QStringLiteral( "globe" ), QStringLiteral( "globe" ) },
    { QStringLiteral( "grip" ), QStringLiteral( "line.3.horizontal" ) },
    { QStringLiteral( "group" ), QStringLiteral( "person.badge.plus" ) },
    { QStringLiteral( "hand" ), QStringLiteral( "hand.raised" ) },
    { QStringLiteral( "heart" ), QStringLiteral( "heart" ) },
    { QStringLiteral( "help" ), QStringLiteral( "questionmark.circle" ) },
    { QStringLiteral( "home" ), QStringLiteral( "house" ) },
    { QStringLiteral( "image" ), QStringLiteral( "photo" ) },
    { QStringLiteral( "info" ), QStringLiteral( "info.circle" ) },
    { QStringLiteral( "leaf" ), QStringLiteral( "leaf" ) },
    { QStringLiteral( "lock" ), QStringLiteral( "lock" ) },
    { QStringLiteral( "mic-off" ), QStringLiteral( "mic.slash" ) },
    { QStringLiteral( "mic" ), QStringLiteral( "mic" ) },
    { QStringLiteral( "monitor" ), QStringLiteral( "display" ) },
    { QStringLiteral( "moon" ), QStringLiteral( "moon.fill" ) },
    { QStringLiteral( "more-apple" ), QStringLiteral( "ellipsis.circle" ) },
    { QStringLiteral( "more" ), QStringLiteral( "ellipsis" ) },
    { QStringLiteral( "paperclip" ), QStringLiteral( "paperclip" ) },
    { QStringLiteral( "pause" ), QStringLiteral( "pause.fill" ) },
    { QStringLiteral( "person-add" ), QStringLiteral( "person.crop.circle.badge.plus" ) },
    { QStringLiteral( "phone-off" ), QStringLiteral( "phone.down" ) },
    { QStringLiteral( "phone" ), QStringLiteral( "phone" ) },
    { QStringLiteral( "pin" ), QStringLiteral( "pin" ) },
    { QStringLiteral( "play" ), QStringLiteral( "play.fill" ) },
    { QStringLiteral( "plus" ), QStringLiteral( "plus" ) },
    { QStringLiteral( "poll" ), QStringLiteral( "chart.bar.fill" ) },
    { QStringLiteral( "preset-message" ), QStringLiteral( "text.bubble" ) },
    { QStringLiteral( "refresh" ), QStringLiteral( "arrow.clockwise" ) },
    { QStringLiteral( "reply" ), QStringLiteral( "arrowshape.turn.up.left" ) },
    { QStringLiteral( "forward" ), QStringLiteral( "arrowshape.turn.up.right" ) },
    { QStringLiteral( "search" ), QStringLiteral( "magnifyingglass" ) },
    { QStringLiteral( "send" ), QStringLiteral( "arrow.up.circle.fill" ) },
    { QStringLiteral( "settings-fill" ), QStringLiteral( "gearshape.fill" ) },
    { QStringLiteral( "settings" ), QStringLiteral( "gearshape" ) },
    { QStringLiteral( "shield" ), QStringLiteral( "shield" ) },
    { QStringLiteral( "smile" ), QStringLiteral( "face.smiling" ) },
    { QStringLiteral( "sort" ), QStringLiteral( "arrow.up.and.down.text.horizontal" ) },
    { QStringLiteral( "star" ), QStringLiteral( "star" ) },
    { QStringLiteral( "stop" ), QStringLiteral( "stop.fill" ) },
    { QStringLiteral( "sun" ), QStringLiteral( "sun.max" ) },
    { QStringLiteral( "text-size" ), QStringLiteral( "textformat.size" ) },
    { QStringLiteral( "transfer" ), QStringLiteral( "arrow.up.arrow.down" ) },
    { QStringLiteral( "trash" ), QStringLiteral( "trash" ) },
    { QStringLiteral( "unarchive" ), QStringLiteral( "arrow.up.bin" ) },
    { QStringLiteral( "user" ), QStringLiteral( "person" ) },
    { QStringLiteral( "users-fill" ), QStringLiteral( "person.2.fill" ) },
    { QStringLiteral( "users" ), QStringLiteral( "person.2" ) },
    { QStringLiteral( "volume" ), QStringLiteral( "speaker.wave.2" ) },
    { QStringLiteral( "wifi" ), QStringLiteral( "wifi" ) },
  };
  return c_symbols;
}

} // anonymous namespace

namespace IconSystemNames
{

QString appleSymbolFor( const QString& name )
{
  return appleSymbols().value( name );
}

QStringList namesWithAppleSymbol()
{
  return appleSymbols().keys();
}

} // namespace IconSystemNames
