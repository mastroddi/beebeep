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

#ifndef MM_AUDIOPERCENTILE_H
#define MM_AUDIOPERCENTILE_H

#include <QList>

#include <algorithm>
#include <cmath>

/**
 * @brief The p-th percentile (0-100) of values by nearest rank; -1 for no value: the one rule every figure of a call is read with.
 */
[[nodiscard]] inline double audioPercentile( QList<double> values, double p )
{
  if( values.isEmpty() )
    return -1.0;
  std::sort( values.begin(), values.end() );
  const qsizetype rank = std::clamp<qsizetype>( static_cast<qsizetype>( std::ceil( p / 100.0 * static_cast<double>( values.size() ) ) ) - 1, 0, values.size() - 1 );
  return values.at( rank );
}

#endif // MM_AUDIOPERCENTILE_H
