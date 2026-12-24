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

#ifndef MM_SHAREDIMAGE_H
#define MM_SHAREDIMAGE_H

#include "SharedImageRefusal.h"

#include <QByteArray>
#include <QImage>

/**
 * @class SharedImage
 * @brief The image a mini-app's page handed over, judged and drawn anew: a clean picture, or why the bytes are refused.
 *
 * **Only a PNG or a JPEG, told by its own bytes**: what a page can make
 * itself, and nothing else has a reason to come from one -- narrower than
 * SafePictureReader's list. **Its size read from its header first**: a
 * small file can announce a picture that fills the memory, so one over
 * c_maxPixels is refused before anything is decoded.
 *
 * **Deliberately drawn into a new image**: the bytes a page chose are
 * never what is sent. What travels beside the pixels -- texts, a colour
 * profile, a position, data after the picture's end -- is left behind;
 * the colours are turned to sRGB and the orientation applied, so the
 * picture looks the same without them.
 */
class SharedImage
{
public:
  /** @brief The most pixels an image may have: a 4K screen's twice over, 64 MB decoded. */
  static constexpr qint64 c_maxPixels = 16 * 1000 * 1000;

  /** @brief Judges and draws bytes. Any thread: a large image takes a while. */
  [[nodiscard]] static SharedImage fromBytes( const QByteArray& bytes );

  /** @brief The clean picture; null when refused. */
  [[nodiscard]] const QImage& picture() const noexcept { return m_picture; }
  /** @brief SharedImageRefusal::None, TooLarge or NotSupported. */
  [[nodiscard]] SharedImageRefusal refusal() const noexcept { return m_refusal; }

private:
  QImage m_picture;
  SharedImageRefusal m_refusal{ SharedImageRefusal::NotSupported };
};

#endif // MM_SHAREDIMAGE_H
