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


#ifndef MM_ZIPWRITER_H
#define MM_ZIPWRITER_H

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

class QDateTime;
class QIODevice;

/**
 * @class ZipWriter
 * @brief Writes a list of named byte arrays as one zip file any system opens: deflated where that shrinks an entry, stored where not.
 *
 * **Deliberately our own, and a writer only**: Qt's zip classes are private API, and a zip library is one more dependency on
 * five platforms. Writing is the safe half of the format -- nothing untrusted is read -- and a few fixed records: a local header
 * and the bytes per entry, then the central directory and its end record. The deflate stream is qCompress()'s own with its
 * framing cut off (the 4-byte size, the 2-byte zlib header, the 4-byte Adler-32 at the end), which is the raw deflate a zip
 * holds; the CRC-32 is computed here.
 *
 * **Deliberately no zip64**: an archive past 4 GiB, or past 65535 entries, is refused, not written. Names are UTF-8 (flag bit
 * 11) and relative: one isEntryName() refuses is refused here too, so no archive of ours unpacks outside its
 * folder.
 */
class ZipWriter
{
public:
  ZipWriter() = delete;

  /**
   * @brief Writes entries (name -> bytes, in this order) to device, each stamped with time; false, with nothing promised about
   * device's content, when a name is refused, a limit is passed or a write fails.
   */
  [[nodiscard]] static bool write( QIODevice& device, const QList<QPair<QString, QByteArray>>& entries, const QDateTime& time );

  /** @brief The CRC-32 (IEEE 802.3, the zip's and PNG's) of bytes. */
  [[nodiscard]] static quint32 crc32( const QByteArray& bytes ) noexcept;

  /** @brief Whether name may be an entry's: relative, parts split by `/`, none empty, `.` or `..`, no backslash and no colon. */
  [[nodiscard]] static bool isEntryName( const QString& name );
};

#endif // MM_ZIPWRITER_H
