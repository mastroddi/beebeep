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

#ifndef MM_CORETYPES_H
#define MM_CORETYPES_H

#include <QtGlobal>

/**
 * @file CoreTypes.h
 * @brief Global type aliases and protocol identifiers for BeeBEEP Core.
 */

/**
 * @typedef VNumber
 * @brief Standard unsigned 64-bit integer type used for unique object IDs (Users, Messages, Chats).
 */
using VNumber = quint64;
using VNumberToJson = qint64;

/**
 * @typedef FileSizeType
 * @brief Standard signed 64-bit integer type used for file sizes in bytes across P2P transfers.
 */
using FileSizeType = qint64;

// Protocol Message IDs

/** @brief Reserved identifier representing an invalid, null, or uninitialized object. */
inline constexpr VNumber ID_INVALID      = 0;

/** @brief Reserved identifier representing the local user instance running on the current host. */
inline constexpr VNumber ID_LOCAL_USER   = 1;

/** @brief Reserved identifier representing the default broadcast / general chat room. */
inline constexpr VNumber ID_DEFAULT_CHAT = 2;

/** @brief Reserved identifier representing BeeBEEP itself as the source of a local-only Notification (see Notification::sourceId()), never a real peer or chat. */
inline constexpr VNumber ID_SYSTEM       = 3;

/**
 * @brief Reserved identifier for the writer of a BEEP row known only by what its packet said (ChatMessage::publicSender()): a stranger or a venue over Bluetooth, never a User.
 */
inline constexpr VNumber ID_PUBLIC_SENDER = 4;

/** @brief Starting numeric offset for dynamically assigned entity identifiers (Users, Messages). */
inline constexpr VNumber ID_START        = 1000;

#endif // MM_CORETYPES_H
