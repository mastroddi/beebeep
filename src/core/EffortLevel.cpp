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

#include "EffortLevel.h"

#include <array>

namespace
{

/**
 * @struct Preset
 * @brief One level's two budgets.
 */
struct Preset
{
  const char* name;
  int keepaliveBudget;
  int connectionBudget;
};

/** Indexed by EffortLevel's own value. */
constexpr std::array<Preset, static_cast<std::size_t>( EffortLevel::NumEffortLevels )> c_presets = { {
  { "Normal", 25, 100 },
  { "High", 60, 200 },
  { "Max", 240, 300 }
} };

/** @brief The preset of level, Normal's for anything out of range. */
const Preset& presetOf( EffortLevel level ) noexcept
{
  const auto index = static_cast<std::size_t>( level );
  return index < c_presets.size() ? c_presets[ index ] : c_presets[ 0 ];
}

} // anonymous namespace

namespace EffortLevels
{

QString toString( EffortLevel level )
{
  return QString::fromLatin1( presetOf( level ).name );
}

EffortLevel fromString( const QString& text, bool* ok )
{
  const QString trimmed = text.trimmed();
  for( std::size_t index = 0; index < c_presets.size(); ++index )
  {
    if( trimmed.compare( QLatin1String( c_presets[ index ].name ), Qt::CaseInsensitive ) == 0 )
    {
      if( ok != nullptr )
        *ok = true;
      return static_cast<EffortLevel>( index );
    }
  }

  bool parsed_ok = false;
  const int number = trimmed.toInt( &parsed_ok );
  const bool in_range = parsed_ok && number >= 0 && number < static_cast<int>( EffortLevel::NumEffortLevels );
  if( ok != nullptr )
    *ok = in_range;
  return in_range ? static_cast<EffortLevel>( number ) : EffortLevel::Normal;
}

int keepaliveBudgetFor( EffortLevel level ) noexcept
{
  return presetOf( level ).keepaliveBudget;
}

int connectionBudgetFor( EffortLevel level ) noexcept
{
  return presetOf( level ).connectionBudget;
}

} // namespace EffortLevels
