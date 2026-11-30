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


#ifndef MM_IOSMEDIAPICKERBACKEND_H
#define MM_IOSMEDIAPICKERBACKEND_H

#include "MediaPickerBackendInterface.h"

/**
 * @class IosMediaPickerBackend
 * @brief MediaPickerBackendInterface on iOS's PHPickerViewController: photos and videos, several at once, or one photo alone; no permission asked.
 *
 * Each item picked is read through its NSItemProvider's file
 * representation, which iOS removes once the reading block returns, so the
 * copy is made inside it, off the main thread: a photo (HEIC, JPEG, PNG...)
 * decoded by ImageIO, turned upright, scaled to c_photoLongSidePixels on
 * its long side and written as a JPEG -- which also leaves its metadata
 * behind, the place it was taken among them, as WhatsApp does; a video
 * copied as it is, with a small JPEG of its first frame for the strip.
 * done() is called on the main thread, Qt's own on iOS, once every item is
 * copied or has failed.
 */
class IosMediaPickerBackend : public MediaPickerBackendInterface
{
public:
  [[nodiscard]] bool isAvailable() const override { return true; }
  void pick( Kind kind, int max_items, const QString& folder, std::function<void( const QList<PickedMedia>& items, const QString& error )> done ) override;
};

#endif // MM_IOSMEDIAPICKERBACKEND_H
