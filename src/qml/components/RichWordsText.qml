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

// A Text for words of somebody else's that are plain until there is
// something to draw in them -- a link, a word a search found -- and rich
// then. It takes plainWords and richWords; **text and textFormat are never
// set from outside**.
//
// **Two walls between a peer's words and a file they name**: the words are
// never raw while the format is rich (RichWords.js), and no image named by
// the text is opened, whatever the markup (loadResource() below). An image
// at file://host or //host is opened as a local file, which on Windows is
// a connection to that host.
//
// **Rich text, never StyledText**: a styled text loads its images by a way
// of its own that asks nobody. StyledText is for markup and words that are
// all ours.
Text
{
  id: rich_words

  /** The words as they were written: shown while richWords is empty, never as markup. */
  property string plainWords: ""
  /** The same words as markup of ours, every piece of somebody else's escaped; empty when there is nothing to draw in them. */
  property string richWords: ""
  /** Who may give a picture the markup names (ArchivePictures), for markup that holds pictures of ours: the archive viewer's alone. */
  property var pictures: null

  /**
   * Qt asks here for every image and style sheet a rich text names, before it looks for them itself: only what
   * pictures gives is shown, nothing is opened (RichWords.js says what the answer must be). The name and the two types
   * are Qt's: its document looks for "loadResource(int,QUrl)" on the text it belongs to.
   */
  function loadResource( type: int, source: url ): var { return RichWords.answerFor( type, source, rich_words.pictures ) }

  textFormat: Text.PlainText
  onPlainWordsChanged: RichWords.show( rich_words, rich_words.plainWords, rich_words.richWords )
  onRichWordsChanged: RichWords.show( rich_words, rich_words.plainWords, rich_words.richWords )
}
