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


#ifndef MM_PICKEDMEDIA_H
#define MM_PICKEDMEDIA_H

#include <QString>

/**
 * @struct PickedMedia
 * @brief One photo or video the person picked from the gallery, as BeeBEEP's own copy: what MediaPickerBackendInterface hands MediaPicker.
 */
struct PickedMedia
{
  /** The copy in the picker's folder: the file that is sent, named as the receiver will see it. */
  QString path;
  /** A small picture of a video for the composer's strip, in the same folder; empty for a photo, which is its own picture. */
  QString thumbnailPath;
  bool video = false;
};

#endif // MM_PICKEDMEDIA_H
