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

#ifndef MM_SENDSOURCECHECK_H
#define MM_SENDSOURCECHECK_H

#include "CoreTypes.h"

#include <QString>

/**
 * @class SendSourceCheck
 * @brief Whether the person's original is still the file that was offered: its size and last change against the offer's.
 *
 * **Deliberately a stat, never a hash**: it runs at every serve, before
 * the first chunk and again before the last, and costs microseconds. A
 * volume with a coarse clock (FAT's two seconds) can hide an edit that
 * keeps the size; the receiver's hash check is the last guard there, and
 * a retry then hashes the original again (Core::recoverSendBytes()).
 */
class SendSourceCheck
{
public:
  /** @brief What a serve finds at the original's path. */
  enum class Verdict
  {
    Same,    /**< Size and last change as offered: served. */
    Changed, /**< There, but edited since the offer: nothing sent, the sender may send it as it is now. */
    Missing  /**< Gone, moved or unreadable: nothing sent. */
  };

  SendSourceCheck() = delete;

  /**
   * @brief Compares path's size and last change with the offer's.
   * @param path The original's path.
   * @param size The size hashed for the offer.
   * @param modified_msecs The last change hashed for the offer, ms since the epoch (UTC); 0 compares the size alone.
   */
  [[nodiscard]] static Verdict verdict( const QString& path, FileSizeType size, qint64 modified_msecs );
};

#endif // MM_SENDSOURCECHECK_H
