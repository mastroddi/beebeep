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


#ifndef MM_WINDOWSMICROPHONECONSENTREADER_H
#define MM_WINDOWSMICROPHONECONSENTREADER_H

#include "WindowsMicrophoneConsent.h"

/**
 * @class WindowsMicrophoneConsentReader
 * @brief Windows only: reads the microphone's privacy settings from the registry and judges them (WindowsMicrophoneConsent).
 *
 * **Read at each use, never kept**: the person may turn the switch on in
 * Settings and come straight back to answer the call; a reading costs
 * four registry values. Through QSettings' 64-bit registry view, so a
 * 32-bit build would read the same keys.
 */
class WindowsMicrophoneConsentReader
{
public:
  WindowsMicrophoneConsentReader() = delete;

  /** @brief The verdict on the settings as they are now. */
  [[nodiscard]] static WindowsMicrophoneConsent::Verdict read();
};

#endif // MM_WINDOWSMICROPHONECONSENTREADER_H
