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

#ifndef MM_OGGOPUSREADER_H
#define MM_OGGOPUSREADER_H

#include "OggOpusStream.h"

#include <QByteArray>

#include <functional>
#include <vector>

/**
 * @class OggOpusReader
 * @brief Reads an Ogg/Opus stream (RFC 7845) out of bytes, and decodes it to the pipeline's samples.
 *
 * The first logical stream only, as a voice note has one: its OpusHead,
 * its OpusTags, every audio packet and the last granule position. What
 * the bytes hold beyond it is ignored.
 */
class OggOpusReader
{
public:
  /** @brief Takes one audio packet, in stream order; false stops the walk. */
  using PacketHandler = std::function<bool( const QByteArray& packet )>;

  /**
   * @brief Walks the stream a packet at a time: nothing is kept but its header fields.
   *
   * **Deliberately no packet list**: a note's packets go to on_packet as
   * they come out of the pages and are dropped, so 24 MiB of tiny packets
   * never become millions of QByteArrays at once. Without on_packet it
   * reads only what decoding starts from: the header fields and the last
   * granule position, so a note's length is known before a sample is decoded.
   * @param bytes The whole Ogg file as stored; untrusted, read page by page.
   * @param header Set to the header fields and finalGranulePosition (as far as the walk went); its packets stay empty.
   * @param on_packet Each audio packet; empty: none is wanted.
   * @return False if no OpusHead opens the stream or the pages end before its comment header.
   */
  [[nodiscard]] static bool walk( const QByteArray& bytes, OggOpusStream& header, const PacketHandler& on_packet = {} );

  /**
   * @brief Reads the stream out of a whole file's bytes, every packet kept: for a note known to be small (the tests' own).
   *
   * A peer's note goes through walk(), never here.
   * @param bytes The whole Ogg file as stored; untrusted, read page by page.
   * @param ok Set to false if no OpusHead opens the stream or the pages end before its comment header.
   * @return The stream; default-constructed on failure.
   */
  [[nodiscard]] static OggOpusStream read( const QByteArray& bytes, bool* ok = nullptr );

  /**
   * @brief Decodes every packet to mono samples at 48 kHz, the pre-skip dropped and the end trimmed to sampleCount().
   * @param stream What read() returned for a good file.
   * @param ok Set to false if a packet fails to decode.
   */
  [[nodiscard]] static std::vector<float> decode( const OggOpusStream& stream, bool* ok = nullptr );
};

#endif // MM_OGGOPUSREADER_H
