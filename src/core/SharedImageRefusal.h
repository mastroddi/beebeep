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


#ifndef MM_SHAREDIMAGEREFUSAL_H
#define MM_SHAREDIMAGEREFUSAL_H

#include <QtGlobal>

/**
 * @brief Why an image an app on the plugin bridge shares is refused: the app's own mistake, told by a fixed word (PluginBridgeWords::imageRefusalWord()).
 *
 * **Never the person's no, nor the administrator's**: those are the plain
 * answer "not taken", with no reason, so an app learns nothing of either.
 */
enum class SharedImageRefusal : quint8
{
  None = 0,         /**< Not refused. */
  NotOffered = 1,   /**< This app has no way to share an image: only a mini-app's page does. */
  TooLarge = 2,     /**< Too many bytes, or too many pixels. */
  NotSupported = 3, /**< Not a PNG or a JPEG, or one that cannot be read. */
  Busy = 4,         /**< One is already waiting for its answer. */
  NumRefusals       /**< Sentinel one past the last real refusal -- range check only. */
};

#endif // MM_SHAREDIMAGEREFUSAL_H
