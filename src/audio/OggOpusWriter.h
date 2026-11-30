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

#ifndef MM_OGGOPUSWRITER_H
#define MM_OGGOPUSWRITER_H

#include <QByteArray>
#include <QString>

#include <memory>

class QIODevice;

/**
 * @class OggOpusWriter
 * @brief Writes Opus packets into an Ogg/Opus stream (RFC 7845) on a device: a voice note's file.
 *
 * The identification header (`OpusHead`: one channel, the encoder's
 * pre-skip, 48 kHz) and the comment header (`OpusTags`: libopus's vendor
 * string) each on a page of their own, then the audio pages, each packet's
 * granule position the samples decoded up to its end, counted from the
 * stream's start at 48 kHz, pre-skip included.
 *
 * **One packet held back**: the last packet's granule position is the
 * true end of the voice (pre-skip plus the samples really recorded), lower
 * than what the packets decode to -- the encoder pads its last frame -- and
 * that end is known only at finish(). So each packet is written when the
 * next arrives, and finish() writes the held one with the true end and the
 * end-of-stream flag.
 */
class OggOpusWriter
{
public:
  /**
   * @param device Open for writing; not owned, outlives the writer.
   * @param pre_skip The encoder's look-ahead in samples at 48 kHz (OpusFrameEncoder::lookaheadSamples()).
   * @param serial_number The Ogg stream's serial: any number, random for a file of its own.
   */
  OggOpusWriter( QIODevice* device, int pre_skip, quint32 serial_number );
  ~OggOpusWriter();

  OggOpusWriter( const OggOpusWriter& ) = delete;
  OggOpusWriter& operator=( const OggOpusWriter& ) = delete;
  OggOpusWriter( OggOpusWriter&& ) = delete;
  OggOpusWriter& operator=( OggOpusWriter&& ) = delete;

  /** @brief Writes the two header pages; false if the device refuses a byte. */
  [[nodiscard]] bool writeHeaders();

  /**
   * @brief Adds one audio packet that decodes to packet_samples samples at 48 kHz.
   * @return False if the device refused a byte or the headers were not written.
   */
  [[nodiscard]] bool writePacket( const QByteArray& packet, int packet_samples );

  /**
   * @brief Ends the stream: the held packet with the end-of-stream flag and the true end.
   * @param recorded_samples The samples really recorded, at 48 kHz, without the pre-skip.
   * @return False if the device refused a byte or nothing was ever written.
   */
  [[nodiscard]] bool finish( qint64 recorded_samples );

  [[nodiscard]] const QString& errorString() const noexcept { return m_errorString; }

  /** @brief The OpusHead packet for one channel at 48 kHz with this pre-skip (RFC 7845 section 5.1). */
  [[nodiscard]] static QByteArray opusHead( int pre_skip );

  /** @brief The OpusTags packet with this vendor string and no comment (RFC 7845 section 5.2). */
  [[nodiscard]] static QByteArray opusTags( const QByteArray& vendor );

private:
  bool submit( const QByteArray& packet, qint64 granule_position, bool begin_of_stream, bool end_of_stream, bool flush );
  bool writePages( bool flush );

  QIODevice* mp_device;
  int m_preSkip;
  /** @brief libogg's stream state, an anonymous struct that cannot be declared here. */
  struct Stream;
  std::unique_ptr<Stream> mp_stream;
  bool m_streamInitialised = false;
  bool m_headersWritten = false;
  bool m_finished = false;
  qint64 m_packetNumber = 0;
  qint64 m_decodedSamples = 0;
  QByteArray m_heldPacket;
  qint64 m_heldGranule = 0;
  int m_heldSamples = 0;
  bool m_hasHeldPacket = false;
  QString m_errorString;
};

#endif // MM_OGGOPUSWRITER_H
