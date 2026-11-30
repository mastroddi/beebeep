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

#ifndef MM_AUDIOLOG_H
#define MM_AUDIOLOG_H

#include <QLoggingCategory>

/**
 * @brief The audio library's own logging category, "beebeep.audio".
 *
 * **Deliberately its own file, not a line of core's Log.h**: the library
 * links no `core` -- the call plugin links it and must never link `core` --
 * so it cannot declare its category where every other subsystem does.
 * Core's message handler still formats and files its lines, as it does any
 * category's, once the application has installed it.
 */
Q_DECLARE_LOGGING_CATEGORY( lcAudio )

#endif // MM_AUDIOLOG_H
