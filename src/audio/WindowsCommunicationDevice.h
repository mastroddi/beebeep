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

#ifndef MM_WINDOWSCOMMUNICATIONDEVICE_H
#define MM_WINDOWSCOMMUNICATIONDEVICE_H

#include <QAudioDevice>
#include <QByteArray>

/**
 * @class WindowsCommunicationDevice
 * @brief Windows' default device for communication, the one a call takes when the person chose none: its id, as Qt names it.
 *
 * Windows keeps two defaults per direction: the default device (music,
 * videos, a ring) and the default *communication* device (calls), set
 * apart in the Sound settings -- a headset is often the second while the
 * speakers stay the first. Qt Multimedia's default is the first
 * (eMultimedia); Teams and Skype take the second for a call, and so does
 * BeeBEEP for a voice: a call and a recording. A ring and a voice note
 * played stay on the first, heard with the headset off.
 *
 * **The id is Qt's own**: Qt Multimedia names a Windows device by its
 * endpoint id string in UTF-8, the same string IMMDevice::GetId() gives, so
 * the answer is looked up in Qt's list as any chosen id is.
 *
 * Windows only; COM is entered on the calling thread for the question and
 * left again (a thread already in COM keeps its own apartment).
 */
class WindowsCommunicationDevice
{
public:
  /** @brief The id of Windows' default communication device for mode; empty when there is none or Windows will not say. */
  [[nodiscard]] static QByteArray defaultId( QAudioDevice::Mode mode );
};

#endif // MM_WINDOWSCOMMUNICATIONDEVICE_H
