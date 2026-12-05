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

// The URL a QML Image draws a picture file of this device from. **Deliberately
// never a file: URL**: an Image given one lets Qt pick the reader by the file's
// name and then its content, and Qt's SVG reader opens the files an <image>
// names -- on Windows over the network, with the account's credentials. The
// image://localpicture/ provider reads only a raster picture, told by its bytes.
// The path travels as the hex of its percent-encoding: no character of it is
// left for a URL to decode again on the way.

/** The image://localpicture/ URL of the file at path (a local path, or an Android content:// URI). */
function urlFor( path )
{
  const encoded = encodeURIComponent( path )
  let hex = ""
  for( let index = 0; index < encoded.length; ++index )
    hex += encoded.charCodeAt( index ).toString( 16 ).padStart( 2, "0" )
  return "image://localpicture/" + hex
}
