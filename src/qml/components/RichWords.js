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

.pragma library

// A PNG of one transparent pixel.
const c_blankPicture = new Uint8Array( [
  0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00,
  0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x15, 0xc4, 0x89, 0x00, 0x00, 0x00,
  0x0d, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0x60, 0x60, 0x60, 0x60, 0x00, 0x00, 0x00, 0x05, 0x00, 0x01,
  0x7a, 0xa8, 0x57, 0x50, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82 ] ).buffer

// The answer to a rich text's document that asks for an image or a style
// sheet its markup names: an empty sheet, a blank picture. Only pictures,
// an object of ours with pictureFor( source ), may give another; null but
// in the archive viewer.
// **Deliberately a picture that decodes, never an empty answer**: drawing a
// text whose image is no picture, Qt reads the file by its name itself,
// and says nothing in the log.
function answerFor( type, source, pictures )
{
  const c_imageResource = 2 // QTextDocument::ImageResource
  if( type !== c_imageResource )
    return ""
  return ( pictures ? pictures.pictureFor( source ) : null ) ?? c_blankPicture
}

// The one order in which a text goes from plain to rich and back, for
// RichWordsText.qml and RichWordsEdit.qml: emptied, its format changed,
// then the words.
//
// **Deliberately never two bindings, one on text and one on textFormat**:
// they are evaluated one after the other, and between the two a peer's raw
// words stand in a text that is still rich. They are read as markup then,
// and an <img src="file://host/..."> among them is opened.
function show( item, plain, rich )
{
  const c_plainText = 0 // Text.PlainText and TextEdit.PlainText
  const c_richText = 1 // Text.RichText and TextEdit.RichText
  const format = rich.length > 0 ? c_richText : c_plainText
  if( item.textFormat !== format )
  {
    item.text = ""
    item.textFormat = format
  }
  item.text = format === c_richText ? rich : plain
}
