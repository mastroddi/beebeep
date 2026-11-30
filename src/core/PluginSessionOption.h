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

#ifndef MM_PLUGINSESSIONOPTION_H
#define MM_PLUGINSESSIONOPTION_H

#include <QMetaType>
#include <QString>

/**
 * @brief A switch a mode offers on BeeBEEP's bar while a session of it runs here: the plugin names it, BeeBEEP shows it and passes the user's choice on.
 *
 * **Generic**: BeeBEEP never knows what an option does -- it shows `name`,
 * reads its state from PluginSessionInterface::isSessionOptionOn() and asks
 * PluginSessionInterface::setSessionOption() at a press. Off when a session
 * starts, for that session only: nothing is remembered. A plain data
 * holder: bare fields.
 *
 * **The state word**: an option that changes what the session is (a share
 * paused) gives one word for it, and while the option is on BeeBEEP ends the
 * bar's sentence with it in brackets -- "You are sharing your screen with
 * Laura (paused)" -- and the tray's line too, so the state is read where the
 * share is, without BeeBEEP knowing what the option does. An option that
 * only tunes the session ("Optimize for video") leaves it empty.
 */
struct PluginSessionOption
{
  QString id;          /**< Stable within the mode: what the console names (set_plugin_session_option). */
  QString name;        /**< What the user reads beside the switch ("Optimize for video"), translated by the plugin. */
  QString description; /**< One sentence on what it changes, for a screen reader and a tooltip; translated by the plugin. */
  QString stateWord;   /**< What the session is while the option is on ("paused"), added to the bar's sentence; empty: nothing added. Translated by the plugin. */

  [[nodiscard]] bool operator==( const PluginSessionOption& other ) const = default;
};

Q_DECLARE_METATYPE( PluginSessionOption )

#endif // MM_PLUGINSESSIONOPTION_H
