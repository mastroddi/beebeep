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

#ifndef MM_WINDOWSQUIETREADERINTERFACE_H
#define MM_WINDOWSQUIETREADERINTERFACE_H

#include "WindowsQuietFacts.h"

/**
 * @class WindowsQuietReaderInterface
 * @brief Reads what Windows says about quiet right now; decides nothing.
 *
 * **An owned interface because the system's API has no seam**: the user
 * notification state, the Focus profile (a COM object) and the session's
 * lock cannot be stood in for in a test, so the real adapter
 * (WindowsQuietReader, Windows only) and an in-memory fake both implement
 * this, and WindowsQuietProbe is tested on the fake.
 *
 * **Called on the GUI thread, right before a beep**: an implementation
 * answers in well under a millisecond once warm, and never waits on
 * anything.
 */
class WindowsQuietReaderInterface
{
public:
  virtual ~WindowsQuietReaderInterface() = default;

  /** @brief The facts now; a fact that cannot be read stays at its Unread default. */
  [[nodiscard]] virtual WindowsQuietFacts read() = 0;
};

#endif // MM_WINDOWSQUIETREADERINTERFACE_H
