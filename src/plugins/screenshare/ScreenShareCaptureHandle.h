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

#ifndef MM_SCREENSHARECAPTUREHANDLE_H
#define MM_SCREENSHARECAPTUREHANDLE_H

#include "ScreenShareCaptureFrames.h"

#include <QMetaType>
#include <QString>

#include <memory>

/**
 * @struct ScreenShareCaptureHandle
 * @brief The GUI part's answer to the session's capture request: the started capture's frames, or why there is none.
 *
 * Crosses from the GUI thread to Core's inside a QVariant
 * (PluginGuiLink::sendToSession()): the frames are the one object both
 * sides share, guarded by their own mutex (ScreenShareCaptureFrames).
 */
struct ScreenShareCaptureHandle
{
  std::shared_ptr<ScreenShareCaptureFrames> frames; ///< Null when the capture did not start.
  QString error;        ///< Why it did not start; empty when it did.
  bool refused = false; ///< The system refused BeeBEEP the screen, rather than a capture that broke.
};

Q_DECLARE_METATYPE( ScreenShareCaptureHandle )

#endif // MM_SCREENSHARECAPTUREHANDLE_H
