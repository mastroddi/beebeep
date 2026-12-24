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

#ifndef MM_WINDOWSSPEAKERVOLUME_H
#define MM_WINDOWSSPEAKERVOLUME_H

#include <QByteArray>
#include <QString>

/**
 * @class WindowsSpeakerVolume
 * @brief What Windows keeps a speaker at, for this program and for everyone: words for the log.
 *
 * Windows has a volume and a mute for each program on each output, and
 * remembers them: a program muted once on the second speaker stays silent
 * there with no error, while the Volume mixer shows the slider of another.
 * **Only read, never set**: the volume is the person's.
 *
 * Windows only; COM is entered on the calling thread for the question and
 * left again (a thread already in COM keeps its own apartment).
 */
class WindowsSpeakerVolume
{
public:
  /**
   * @brief "this program 1.00, the speaker 0.53", with "(muted)" where it is, or which question Windows did not answer.
   * @param device_id A speaker's QAudioDevice::id(): Windows' own endpoint id, in UTF-8.
   */
  [[nodiscard]] static QString describe( const QByteArray& device_id );
};

#endif // MM_WINDOWSSPEAKERVOLUME_H
