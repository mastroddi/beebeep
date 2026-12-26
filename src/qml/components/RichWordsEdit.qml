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
import "RichWords.js" as RichWords

// RichWordsText's twin for a text a mouse selects in part (a message's):
// the same plainWords and richWords, the same two walls -- see there.
//
// A TextEdit turned from rich to plain keeps its document's HTML as the new
// plain text: the words are set after the format for that too.
TextEdit
{
  id: rich_words

  /** The words as they were written: shown while richWords is empty, never as markup. */
  property string plainWords: ""
  /** The same words as markup of ours, every piece of somebody else's escaped; empty when there is nothing to draw in them. */
  property string richWords: ""

  /**
   * Qt asks here for every image and style sheet a rich text names, before it looks for them itself: none is ever
   * opened (RichWords.js says what the answer must be). The name and the two types are Qt's: its document looks for
   * "loadResource(int,QUrl)" on the text it belongs to.
   */
  function loadResource( type: int, source: url ): var { return RichWords.answerFor( type, source, null ) }

  readOnly: true
  textFormat: TextEdit.PlainText
  onPlainWordsChanged: RichWords.show( rich_words, rich_words.plainWords, rich_words.richWords )
  onRichWordsChanged: RichWords.show( rich_words, rich_words.plainWords, rich_words.richWords )
}
