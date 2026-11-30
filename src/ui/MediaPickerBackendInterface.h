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


#ifndef MM_MEDIAPICKERBACKENDINTERFACE_H
#define MM_MEDIAPICKERBACKENDINTERFACE_H

#include "PickedMedia.h"

#include <QList>
#include <QString>

#include <functional>

/**
 * @class MediaPickerBackendInterface
 * @brief What MediaPicker needs from the platform: the system's own picker of photos and videos, each item picked copied into a folder of BeeBEEP's.
 *
 * The same shape as ScreenshotBackendInterface: one real adapter per
 * platform that has such a picker (IosMediaPickerBackend,
 * AndroidMediaPickerBackend), one fake for the tests, and MediaPicker's own
 * rules (one pick at a time, the folder, what is removed and when) proven
 * against the fake.
 */
class MediaPickerBackendInterface
{
public:
  /** @brief What the picker offers: the composer's photos and videos, or an avatar's photos alone. */
  enum class Kind
  {
    PhotosAndVideos,
    Photos
  };

  virtual ~MediaPickerBackendInterface() = default;

  /** @brief Whether the platform has a picker of its own here. */
  [[nodiscard]] virtual bool isAvailable() const = 0;
  /**
   * @brief Opens the system's picker for up to max_items items of kind; each one picked is copied into folder (a photo as a scaled JPEG, a video as it is).
   * @param kind Which items the picker offers.
   * @param max_items The most items one pick takes; the person cannot choose more.
   * @param folder Where the copies are written; the caller owns them afterwards.
   * @param done Called once, on the thread that called pick(): the copies in the order picked -- none when the person cancelled -- and, when some or all could not be copied, why.
   */
  virtual void pick( Kind kind, int max_items, const QString& folder, std::function<void( const QList<PickedMedia>& items, const QString& error )> done ) = 0;
};

#endif // MM_MEDIAPICKERBACKENDINTERFACE_H
