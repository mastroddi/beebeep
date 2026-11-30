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

#ifndef MM_FRAMELIMITS_H
#define MM_FRAMELIMITS_H

#include <QByteArray>
#include <QtGlobal>

#include <optional>

/**
 * @namespace FrameLimits
 * @brief How big a frame ConnectionSocket and BluetoothConnectionSocket accept, checked on the length prefix before a single payload byte is buffered.
 *
 * A frame is a QDataStream QByteArray: a big-endian quint32 length
 * (0xFFFFFFFF for a null array), then the bytes. Without a ceiling a peer
 * could announce a 4 GiB frame and every byte it sent would sit in memory
 * waiting for a frame that is never complete.
 *
 * **Sized from the largest legitimate payload, with a wide margin**: a
 * 512x512 avatar is a PNG of at most about 1 MiB (user and group alike), a
 * file chunk at most c_maxFileChunkBytes, a chat message tens of KiB, a relay
 * envelope a few bytes more than what it carries. The HELLO before the
 * handshake is a few hundred bytes.
 */
namespace FrameLimits
{

/** @brief A frame after the handshake: 8 MiB. */
constexpr qint64 c_maxFrameBytes = 8 * 1024 * 1024;
/** @brief A frame before the handshake completes (the HELLO): 64 KiB. */
constexpr qint64 c_maxHandshakeFrameBytes = 64 * 1024;
/** @brief What a compressed frame may decompress to: 16 MiB -- the bound BoundedInflate stops at, whatever the frame claims. */
constexpr qint64 c_maxUncompressedBytes = 16 * 1024 * 1024;
/** @brief The largest FileTransfer/ChunkSize a sender uses, whatever the setting says, so a chunk always fits a frame. */
constexpr qint64 c_maxFileChunkBytes = 1024 * 1024;

/** @brief Size of the length prefix in front of every frame. */
constexpr qsizetype c_lengthPrefixBytes = 4;

/**
 * @brief The frame length announced by prefix.
 * @param prefix At least c_lengthPrefixBytes bytes from the start of a frame.
 * @return The announced payload length; 0 for a null array; std::nullopt if prefix is too short to tell yet.
 */
[[nodiscard]] std::optional<qint64> announcedLength( const QByteArray& prefix );


} // namespace FrameLimits

#endif // MM_FRAMELIMITS_H
