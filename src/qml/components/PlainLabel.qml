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

// A Label that shows its text as it is written: for whatever a peer, a file
// or an installed app wrote -- a name, a file name, a preview, a poll's
// answer.
//
// **Deliberately never AutoText**, Qt's default: a text that looks like
// markup is rendered as markup, and an <img src="..."> in it is fetched --
// http by the QML engine's network access (refused by our factory), but
// file://host and //host as a local file, which on Windows is a connection
// to that host. No hook in Qt sees that open: plain text is the only defence
// against it. The QML conventions test makes every Label and Text state
// its format, so a screen cannot forget.
Label
{
  textFormat: Text.PlainText
}
