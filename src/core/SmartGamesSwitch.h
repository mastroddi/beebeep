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


#ifndef MM_SMARTGAMESSWITCH_H
#define MM_SMARTGAMESSWITCH_H

#include "PluginPolicy.h"

#include <optional>

/**
 * @class SmartGamesSwitch
 * @brief Who decides whether the games are on here, and how they start: off on a computer, on on a phone or a tablet.
 *
 * The administrator first: `[Plugins] DisabledCategories`, once it says
 * something, is the whole list (RcPolicy::pluginPolicy()). Nothing said on
 * a computer of a verified Active Directory domain: off, and only the
 * administrator turns them on. Anywhere else the person, with one switch
 * for all the games.
 *
 * **Deliberately "a computer" is the build's platform**, never the window
 * or the screen: a tablet with a keyboard stays a tablet. The facts come as
 * parameters, so both sides are tested on any machine.
 */
class SmartGamesSwitch
{
public:
  SmartGamesSwitch() = delete;

  /** @brief True on Linux, Windows and macOS builds; false on Android and iOS. */
  [[nodiscard]] static constexpr bool isComputer() noexcept
  {
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
    return false;
#else
    return true;
#endif
  }

  /**
   * @brief The policy with the domain's rule in it: where the administrator's file does not say, a computer of a domain has the games disabled.
   * @param policy The file's own (RcPolicy::pluginPolicy()).
   * @param is_computer isComputer() on this build.
   * @param domain_verified The account verifiably belongs to a domain (LocalIdentity::OsAccountInfo::domainVerified).
   */
  [[nodiscard]] static PluginPolicy withDomainRule( const PluginPolicy& policy, bool is_computer, bool domain_verified );

  /**
   * @brief True when the games start turned off by the person's side: their own choice, or with none the platform's default.
   *
   * False where somebody else decides: the policy says it all.
   * @param policy withDomainRule()'s.
   * @param is_computer isComputer() on this build.
   * @param chosen The choice kept, true for on; nullopt while there is none.
   */
  [[nodiscard]] static bool startsTurnedOff( const PluginPolicy& policy, bool is_computer, std::optional<bool> chosen );
};

#endif // MM_SMARTGAMESSWITCH_H
