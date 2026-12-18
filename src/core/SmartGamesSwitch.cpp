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


#include "SmartGamesSwitch.h"

PluginPolicy SmartGamesSwitch::withDomainRule( const PluginPolicy& policy, bool is_computer, bool domain_verified )
{
  PluginPolicy ruled = policy;
  if( policy.gamesDecider != PluginPolicy::GamesDecider::Person || !is_computer || !domain_verified )
    return ruled;
  ruled.gamesDecider = PluginPolicy::GamesDecider::Domain;
  ruled.disabledCategories.insert( PluginManifest::Category::Game );
  return ruled;
}

bool SmartGamesSwitch::startsTurnedOff( const PluginPolicy& policy, bool is_computer, std::optional<bool> chosen )
{
  if( policy.gamesDecider != PluginPolicy::GamesDecider::Person )
    return false;
  return chosen ? !*chosen : is_computer;
}
