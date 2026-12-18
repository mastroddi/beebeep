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


#ifndef MM_PLUGINPOLICY_H
#define MM_PLUGINPOLICY_H

#include "PluginManifest.h"

#include <QSet>

#include <optional>

/**
 * @struct PluginPolicy
 * @brief The administrator's switch on plugins: on or off, which categories, whether a mode may capture the screen, whether unsigned libraries load, whether external apps may be launched, which folder's copy wins.
 *
 * Read from the rc file only (RcPolicy::pluginPolicy(): `[Plugins] Enabled`,
 * `DisabledCategories`, `AllowScreenCapture`, `AllowUnsigned`, `AllowExternal`, `DataFolderFirst`), never from the user's ini -- an
 * office rule the user could switch off would not be one. Read **before**
 * the plugin folders are scanned, so a forbidden library is never opened,
 * and held by PluginHost too: a plugin of a forbidden category is refused
 * at registration whoever brings it, and an invitation to one is answered
 * unavailable with nothing shown -- an invitation to a game aside, which
 * always stays in its chat. A plain data holder: bare fields.
 */
struct PluginPolicy
{
  /** @brief Who says whether the games are on (SmartGamesSwitch). */
  enum class GamesDecider
  {
    Person,        ///< Nobody above them: their own switch.
    Administrator, ///< The rc's DisabledCategories says it, on or off.
    Domain         ///< A verified domain with no word from the administrator: off, until they say otherwise.
  };

  bool enabled{ true };                                    /**< False: nothing is scanned, loaded, registered or shown. */
  QSet<PluginManifest::Category> disabledCategories;       /**< A category here is never opened and never shown. */
  GamesDecider gamesDecider{ GamesDecider::Person };       /**< Who decides the games: Person wherever nobody above them does. */
  bool allowScreenCapture{ true };                         /**< False: a mode that captures the screen (PluginMode::capturesScreen) does not exist here -- never offered, an invitation to it answered unavailable; a plugin left with no mode is not registered. Beside the categories, so an office keeps the calls and refuses the screen. */
  bool allowUnsigned{ false };                             /**< True (development only): a library without a valid signature loads all the same. */
  bool allowExternal{ false };                             /**< True: an external plugin's manifest (an app launched over the bridge) is registered; false, the default, skips it in silence. */
  bool dataFolderFirst{ false };                           /**< True (development): the data folder's `plugins/` is scanned before the one beside the executable, so its copy of an id wins; false, the default, the package's copy wins. */

  /** @brief True when category may be loaded, registered and shown under this policy. */
  [[nodiscard]] bool allows( PluginManifest::Category category ) const { return enabled && !disabledCategories.contains( category ); }
  /** @brief True when the games are off and only an administrator can turn them on: the rc's word, or the domain's rule. */
  [[nodiscard]] bool locksGamesOff() const { return !allows( PluginManifest::Category::Game ); }
  /** @brief True when mode may be offered, accepted and run under this policy (its category aside). */
  [[nodiscard]] bool allowsMode( const PluginMode& mode ) const { return allowScreenCapture || !mode.capturesScreen; }
  /**
   * @brief True when an invitation to a plugin of category must be shown to nobody: plugins off, or a category off -- the one rule, for Core and the interface.
   *
   * **Never an invitation to a game**: whoever turned the games off, the person sees they were invited, and the row says who can turn them on.
   * @param category The invitation's category as its sender said it; nullopt from a sender that did not say.
   * @param registered_here The plugin is registered here: its category passed this policy already.
   */
  [[nodiscard]] bool suppressesInvitation( const std::optional<PluginManifest::Category>& category, bool registered_here ) const
  {
    if( category == PluginManifest::Category::Game )
      return false;
    if( !enabled )
      return true;
    if( registered_here )
      return false;
    // Not here: only the sender's word on the category can say; an older sender that gave none is shown as the readable fallback.
    return category.has_value() && disabledCategories.contains( *category );
  }
  [[nodiscard]] bool operator==( const PluginPolicy& other ) const = default;
};

#endif // MM_PLUGINPOLICY_H
