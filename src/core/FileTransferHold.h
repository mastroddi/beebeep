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

#ifndef MM_FILETRANSFERHOLD_H
#define MM_FILETRANSFERHOLD_H

#include <QMetaType>
#include <QtGlobal>

/**
 * @enum FileTransferHold
 * @brief Who keeps a Paused transfer paused: only a person's pause outlives a lost link and a restart.
 *
 * Persisted in file_transfers.held_by: explicit values, append-only. A
 * stored value outside the range reads as None.
 */
enum class FileTransferHold : quint8
{
  None = 0,        /**< Nobody: a lost link, a size limit or a restart paused it, and it resumes by itself. */
  ThisPerson = 1,  /**< The person on this device: stays until they resume it. */
  OtherPerson = 2, /**< The person at the other end: this side neither asks again nor offers Resume. */
  NumFileTransferHolds
};

Q_DECLARE_METATYPE( FileTransferHold )

#endif // MM_FILETRANSFERHOLD_H
