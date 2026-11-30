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

#ifndef MM_TIP_H
#define MM_TIP_H

#include "TipText.h"

#include <QList>

/**
 * @struct Tip
 * @brief A tip of the day: its id, its section, and its words for each kind of device.
 *
 * The id is stable once given (`tip-<topic>-<n>`): the person's "Got it"
 * is kept by it. A tip with no text for this kind of device is not shown on
 * it (the computer's own tips on a phone).
 */
struct Tip
{
  const char* id = nullptr;
  const char* section = nullptr; ///< The public page's section, in English: never shown in the app
  QList<TipText> texts;
};

#endif // MM_TIP_H
