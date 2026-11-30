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

#ifndef MM_PLUGINGUILINK_H
#define MM_PLUGINGUILINK_H

#include <QObject>
#include <QVariant>

#include <functional>

/**
 * @class PluginGuiLink
 * @brief What a plugin's GUI part (PluginInterface::createGuiPart()) has of its session: the mirrored state, and opaque values both ways.
 *
 * Owned by BeeBEEP, on the GUI thread, valid for the GUI part's life.
 * The session's state object lives on Core's thread and is never handed
 * to the GUI part: it reads the session through state(), the mirror its
 * screen would bind to without a GUI part, and talks to it by values.
 * **Both ways are queued**: a value sent arrives in a later turn of the
 * other thread, in the order it was sent, without waiting for the state's
 * publication -- the path for bulk data (a frame), not for what a screen
 * shows.
 */
class PluginGuiLink
{
public:
  virtual ~PluginGuiLink() = default;

  /** @brief The session's mirrored state: a QObject whose properties are the state object's values as last published. */
  [[nodiscard]] virtual QObject* state() const = 0;
  /** @brief Hands value to PluginSessionInterface::onGuiPartMessage() on Core's thread; dropped when the session no longer runs. */
  virtual void sendToSession( const QVariant& value ) = 0;
  /** @brief What receives PluginHostInterface::sendToGuiPart()'s values, on the GUI thread; none set: they are dropped. */
  virtual void setSessionMessageReceiver( std::function<void( const QVariant& )> receiver ) = 0;
};

#endif // MM_PLUGINGUILINK_H
