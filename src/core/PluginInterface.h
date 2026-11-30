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


#ifndef MM_PLUGININTERFACE_H
#define MM_PLUGININTERFACE_H

#include "PluginManifest.h"

#include <QObject>
#include <QString>
#include <QUuid>
#include <QtPlugin>

class PluginGuiLink;
class PluginHostInterface;
class PluginSessionInterface;

/**
 * @class PluginInterface
 * @brief What a plugin is to BeeBEEP: a manifest and a factory for sessions.
 *
 * The one interface Core sees whatever sits behind it -- a native
 * library loaded at start, a third party's app on the local bridge, a
 * mini-app's web page. **Owned by whoever loads it** (the loader, a
 * test), registered with PluginHost; the sessions it creates are the
 * host's. Qt Core types only. The IID names the interface version: a
 * library built against another one is refused at load.
 */
class PluginInterface
{
public:
  virtual ~PluginInterface() = default;

  /** @brief What this plugin declares: id, name, category, modes. Stable for the plugin's life. */
  [[nodiscard]] virtual PluginManifest manifest() const = 0;

  /**
   * @brief Creates the session object for one session, before onStarted() is called on it.
   * @param session_id The session's uuid, the same on every side.
   * @param mode_id The mode of the manifest this session plays.
   * @param host What the session may ask of BeeBEEP, valid for the session's life.
   * @return A new session, owned by the host from now on; nullptr to refuse (an unknown mode).
   */
  [[nodiscard]] virtual PluginSessionInterface* createSession( const QUuid& session_id, const QString& mode_id, PluginHostInterface* host ) = 0;

  /**
   * @brief Creates the session's GUI part, on the GUI thread, when the session becomes Active here -- whether its screen is open or not.
   *
   * For a plugin that needs GUI-thread APIs (a screen capture, a video sink): the screen binds to it as `session`
   * instead of the mirror of the session's state object, and it talks to the session through link. Deleted by
   * BeeBEEP when the session ends or is suspended. **Deliberately not pure**: nullptr, the default, is a session
   * whose screen reads the mirror alone.
   * @param session_id The session's uuid.
   * @param mode_id The mode it plays.
   * @param link The session as the GUI part has it, owned by BeeBEEP, valid until the GUI part is deleted.
   * @return A new object owned by BeeBEEP, or nullptr for none.
   */
  [[nodiscard]] virtual QObject* createGuiPart( const QUuid& session_id, const QString& mode_id, PluginGuiLink* link )
  {
    Q_UNUSED( session_id ) Q_UNUSED( mode_id ) Q_UNUSED( link )
    return nullptr;
  }
};

#define BEEBEEP_PLUGIN_IID "net.beebeep.PluginInterface/2"
Q_DECLARE_INTERFACE( PluginInterface, BEEBEEP_PLUGIN_IID )

#endif // MM_PLUGININTERFACE_H
