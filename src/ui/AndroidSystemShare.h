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


#ifndef MM_ANDROIDSYSTEMSHARE_H
#define MM_ANDROIDSYSTEMSHARE_H

#include "SystemShareInterface.h"

/**
 * @class AndroidSystemShare
 * @brief SystemShareInterface on Android's Sharesheet: an ACTION_SEND of the file, through a chooser.
 *
 * The Java class BeeShare turns the path into a content URI of the app's
 * file provider (authority `<package>.qtprovider`, the one Qt's own "Open"
 * uses), grants the chosen app the right to read it, and starts the
 * chooser from the activity; Quick Share is one of its targets. done() is
 * called at once: the chooser opens or it does not, nothing more comes back.
 *
 * **Deliberately no anchor**: a phone's Sharesheet rises from the bottom
 * of the screen, whatever the window and the rect say.
 */
class AndroidSystemShare : public SystemShareInterface
{
public:
  [[nodiscard]] bool isAvailable() const override { return true; }
  void share( const QString& file_path, const QString& mime_type, QWindow* window, const QRectF& anchor_rect,
              std::function<void( const QString& error )> done ) override;
};

#endif // MM_ANDROIDSYSTEMSHARE_H
