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


#ifndef MM_PLUGINMANIFEST_H
#define MM_PLUGINMANIFEST_H

#include "PluginMode.h"

#include <QList>
#include <QMetaType>
#include <QString>

/**
 * @brief What a plugin declares about itself: a stable id, a name, an icon, its category and its modes.
 *
 * What BeeBEEP knows about a plugin without running anything -- enough
 * to show it in a list, to announce it as a capability
 * (PluginCapability: id and version), to filter the participant picker
 * and, for the rc switch, to refuse a whole category before a library is
 * opened. A plain data holder: bare fields.
 */
struct PluginManifest
{
  /** @brief Game, utility or communication: the administrator switch is per category. Explicit values: written by manifests and carried by an invitation; a reader that does not know one leaves it untold and shows the invitation all the same. */
  enum class Category : quint8
  {
    Game = 0,
    Utility = 1,
    Communication = 2, /**< Calls, screen sharing: an office switches the games off and keeps these, or the reverse. */
    NumCategories /**< Sentinel one past the last real category -- range check only. */
  };

  QString id;               /**< Stable across versions and platforms ("net.beebeep.call", "com.example.chess": a reverse domain); what the wire and the capability list carry. */
  quint32 version{ 1 };     /**< The plugin's own version number, announced beside the id. */
  QString name;             /**< What the user reads. */
  QString iconPath;         /**< A qrc or file path to the plugin's icon; empty for none. */
  QString storeUrl;         /**< Where a peer without the plugin can get it (the readable fallback's link); empty for none. */
  Category category{ Category::Game };
  QList<PluginMode> modes;  /**< At least one; the invite names one by its id. */
  QString sessionScreenUrl; /**< The QML screen of a running session: a qrc URL in the plugin's own resources, an Item given `session` (the mirror of PluginSessionInterface::stateObject(), or the session's GUI part) and `sessionId`; empty when the session has no screen of its own and lives in the chat alone. */
  bool sessionScreenInOwnWindow{ false }; /**< Desktop: the screen opens in a window of its own (a call, a screen share -- the chat stays usable) instead of the screen stack. */

  /** @brief The mode with this id, or a default-constructed one with an empty id when there is none. */
  [[nodiscard]] PluginMode mode( const QString& mode_id ) const
  {
    for( const PluginMode& candidate : modes )
    {
      if( candidate.id == mode_id )
        return candidate;
    }
    return PluginMode();
  }

  [[nodiscard]] bool operator==( const PluginManifest& other ) const = default;
};

Q_DECLARE_METATYPE( PluginManifest )

#endif // MM_PLUGINMANIFEST_H
