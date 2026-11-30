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

#ifndef MM_WIRELIST_H
#define MM_WIRELIST_H

#include <QByteArray>
#include <QList>
#include <QStringList>
#include <QUuid>

class QDataStream;

/**
 * @namespace WireList
 * @brief A list read from a peer's bytes: its count checked before any list exists, then one element at a time.
 *
 * **The one way a payload reads a list.** QDataStream's own operator>>
 * for a container reserves whatever count the stream claims before it
 * reads one element: 21 bytes may ask for 68 GB, and a process whose
 * allocation is refused ends. Here the count -- a quint32, the same bytes
 * QDataStream's QList writes, so nothing on the wire changes -- is refused
 * above the caller's cap or above what the bytes left could hold at the
 * element's smallest size, and the list is reserved to that checked count
 * at most. A refusal sets the stream's status (ReadCorruptData), which the
 * payload's own fromByteArray() already checks; the list read is empty.
 * **Never `stream >>` into a container on a peer's bytes.**
 */
namespace WireList
{

/**
 * @brief Reads a quint32 count and checks it before anything is allocated.
 * @param stream The payload's stream, over a buffer (its device says the bytes left).
 * @param max_count The most elements the field may hold.
 * @param min_element_bytes The fewest bytes one element takes on the wire.
 * @return The count, or 0 with the stream's status set when it is refused or truncated.
 */
[[nodiscard]] quint32 readCount( QDataStream& stream, quint32 max_count, qsizetype min_element_bytes );

/** @brief Reads what QDataStream's QList<QUuid> wrote, at most max_count uuids; empty and the stream's status set otherwise. */
[[nodiscard]] QList<QUuid> readUuids( QDataStream& stream, quint32 max_count );

/** @brief Reads what QDataStream's QList<QByteArray> wrote, at most max_count arrays; empty and the stream's status set otherwise. */
[[nodiscard]] QList<QByteArray> readByteArrays( QDataStream& stream, quint32 max_count );

/** @brief Reads what QDataStream's QStringList wrote, at most max_count strings; empty and the stream's status set otherwise. */
[[nodiscard]] QStringList readStrings( QDataStream& stream, quint32 max_count );

} // namespace WireList

#endif // MM_WIRELIST_H
