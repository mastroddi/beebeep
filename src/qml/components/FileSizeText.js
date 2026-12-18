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

// A file's size in words, written one way wherever one is said: a chat, File
// transfers, the Catalogue. Never "0.0 MB" for a small file.
// **Deliberately in MessageBubble's context**: the words were born there, and
// every language has them already.

/** "812 B", "44.8 KB", "1.2 MB", "3.4 GB". */
function ofBytes( bytes )
{
  if( bytes < 1024 )
    return qsTranslate( "MessageBubble", "%1 B" ).arg( bytes )
  if( bytes < 1024 * 1024 )
    return qsTranslate( "MessageBubble", "%1 KB" ).arg( ( bytes / 1024 ).toFixed( 1 ) )
  if( bytes < 1024 * 1024 * 1024 )
    return qsTranslate( "MessageBubble", "%1 MB" ).arg( ( bytes / ( 1024 * 1024 ) ).toFixed( 1 ) )
  return qsTranslate( "MessageBubble", "%1 GB" ).arg( ( bytes / ( 1024 * 1024 * 1024 ) ).toFixed( 1 ) )
}
