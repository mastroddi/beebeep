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



#ifndef MM_ANDROIDMEDIAPICKERBACKEND_H
#define MM_ANDROIDMEDIAPICKERBACKEND_H

#include "MediaPickerBackendInterface.h"

/**
 * @class AndroidMediaPickerBackend
 * @brief MediaPickerBackendInterface on Android's photo picker: photos and videos, several at once, or one photo alone; no permission asked.
 *
 * The Java class BeeMediaPicker opens the system's picker from BeeActivity
 * and reads its answer there; each item is copied off Android's main
 * thread, as IosMediaPickerBackend does: a photo decoded by ImageDecoder
 * (HEIC, JPEG, PNG..., turned upright), scaled to 1600 px on its long side
 * and written as a JPEG at quality 80, which leaves its metadata behind; a
 * video copied as it is, with a 300 px JPEG of a frame near its start for
 * the strip. The names come from MediaPicker::freePathFor(), called back
 * from Java. done() is called on the thread that called pick(), Qt's main
 * thread, once every item is copied or has failed.
 *
 * **Deliberately no AndroidX `activity` dependency** for its
 * `PickVisualMedia`: the same three steps, as intents. Android's own
 * `ACTION_PICK_IMAGES` (Android 13, or 11 and 12 with the SDK extension
 * that carries it), else Google Play's backport of it, else the documents'
 * picker (`ACTION_OPEN_DOCUMENT`) -- none of them asks for a permission.
 */
class AndroidMediaPickerBackend : public MediaPickerBackendInterface
{
public:
  using Done = std::function<void( const QList<PickedMedia>& items, const QString& error )>;

  AndroidMediaPickerBackend();
  ~AndroidMediaPickerBackend() override;
  AndroidMediaPickerBackend( const AndroidMediaPickerBackend& ) = delete;
  AndroidMediaPickerBackend& operator=( const AndroidMediaPickerBackend& ) = delete;

  [[nodiscard]] bool isAvailable() const override { return true; }
  void pick( Kind kind, int max_items, const QString& folder, Done done ) override;

  /** @brief The Java picker's answer, on Qt's main thread: to the pick waiting for it, once. */
  void finish( const QList<PickedMedia>& items, const QString& error );

private:
  Done m_done;
};

#endif // MM_ANDROIDMEDIAPICKERBACKEND_H
