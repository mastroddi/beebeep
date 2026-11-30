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

#include "EmojiOnlyText.h"

#include "EmojiCatalog.h"

#include <QTextBoundaryFinder>

#include <algorithm>

int EmojiOnlyText::count( QStringView text, const EmojiCatalog& catalog )
{
  if( text.isEmpty() || text.size() > c_maxScannedUnits )
    return 0;

  QTextBoundaryFinder finder( QTextBoundaryFinder::Grapheme, text.data(), static_cast<int>( text.size() ) );
  int emoji_count = 0;
  qsizetype start = 0;
  for( qsizetype end = finder.toNextBoundary(); end != -1; end = finder.toNextBoundary() )
  {
    const QStringView cluster = text.mid( start, end - start );
    start = end;
    if( std::ranges::all_of( cluster, []( QChar unit ) { return unit.isSpace(); } ) )
      continue;
    if( !catalog.isEmojiCluster( cluster ) )
      return 0;
    ++emoji_count;
  }
  return std::min( emoji_count, c_maxCounted );
}
