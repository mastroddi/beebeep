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

#ifndef MM_PLUGINGUIPARTLINK_H
#define MM_PLUGINGUIPARTLINK_H

#include "PluginGuiLink.h"

#include <QPointer>
#include <QUuid>

#include <functional>

class CoreClient;
class PluginSessionMirror;

/**
 * @class PluginGuiPartLink
 * @brief BeeBEEP's side of PluginGuiLink for one session's GUI part: the session's mirror, and its values to Core and back.
 *
 * Owned by PluginController with the GUI part, on the GUI thread, gone
 * with it. A value to the session is a post to Core; a value from it
 * comes through CoreClient::guiPartMessage() and PluginController hands
 * it to deliver().
 */
class PluginGuiPartLink : public PluginGuiLink
{
public:
  PluginGuiPartLink( CoreClient& client, const QUuid& session_id, PluginSessionMirror* mirror );

  [[nodiscard]] QObject* state() const override;
  void sendToSession( const QVariant& value ) override;
  void setSessionMessageReceiver( std::function<void( const QVariant& )> receiver ) override;

  /** @brief A value the session sent its GUI part: to the receiver set, dropped when none is. */
  void deliver( const QVariant& value ) const;

private:
  CoreClient& m_client;
  QUuid m_sessionId;
  QPointer<PluginSessionMirror> mp_mirror;
  std::function<void( const QVariant& )> m_receiver;
};

#endif // MM_PLUGINGUIPARTLINK_H
