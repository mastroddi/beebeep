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

#ifndef MM_UPDATEFILESIGNER_H
#define MM_UPDATEFILESIGNER_H

#include <QtGlobal>

/**
 * @brief Which of the update file's two compiled-in keys signed the bytes as fetched (UpdateFileSignatures::verify()).
 *
 * **A fact, not a bool**: the two keys do not have the same powers
 * (SmartUpdateTrust), because they are not kept the same way.
 */
enum class UpdateFileSigner : quint8
{
  None = 0,    ///< No signature verifies under either key.
  Online = 1,  ///< The build machines' key (the plugins' key) only.
  Offline = 2, ///< The maintainer's offline key only.
  Both = 3     ///< One signature under each.
};

#endif // MM_UPDATEFILESIGNER_H
