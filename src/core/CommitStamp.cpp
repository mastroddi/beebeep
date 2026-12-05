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

#include "CommitStamp.h"

namespace
{

constexpr qsizetype c_shownCommitHashLength = 7;
constexpr QLatin1StringView c_dirtySuffix( "+dirty" );
constexpr QLatin1StringView c_unknown( "unknown" );

} // anonymous namespace

namespace CommitStamp
{

QString of( const QString& commit_hash, bool dirty )
{
  const QString hash = commit_hash.isEmpty() ? QString( c_unknown ) : commit_hash;
  return dirty ? hash + c_dirtySuffix : hash;
}

QString shortened( const QString& stamp )
{
  const bool dirty = stamp.endsWith( c_dirtySuffix );
  const QString hash = dirty ? stamp.chopped( c_dirtySuffix.size() ) : stamp;
  const QString shown = hash.left( c_shownCommitHashLength );
  return dirty ? shown + c_dirtySuffix : shown;
}

} // namespace CommitStamp
