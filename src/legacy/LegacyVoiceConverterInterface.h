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

#ifndef MM_LEGACYVOICECONVERTERINTERFACE_H
#define MM_LEGACYVOICECONVERTERINTERFACE_H

#include <QByteArray>
#include <QtGlobal>

/**
 * @class LegacyVoiceConverterInterface
 * @brief Converts a voice note at the bridge's edge: BeeBEEP's Ogg/Opus to the WAV a BeeBEEP 5.x plays in its own player, and a 5.x's WAV back to Ogg/Opus.
 *
 * **An interface, implemented by the application**: the codec lives in the
 * audio library, which the application links and the core library never
 * does (neither the relay nor the core's tests carry it). Where no
 * implementation is given, a note goes to a 5.x as recorded and a 5.x's
 * WAV is kept as it came.
 *
 * Both calls are const, keep no state and may run on any thread at once.
 */
class LegacyVoiceConverterInterface
{
public:
  virtual ~LegacyVoiceConverterInterface() = default;

  /**
   * @brief The WAV a 5.x gets for note.
   *
   * **The same note gives the same bytes every time**: the bridge promises
   * the WAV's size and SHA-256 in its offer and makes the WAV again when
   * the 5.x asks, rather than keeping it.
   * @param note A voice note, whole.
   * @return The WAV; empty if note is not Ogg/Opus or does not decode.
   */
  [[nodiscard]] virtual QByteArray toLegacyWav( const QByteArray& note ) const = 0;

  /**
   * @brief Whether note plays longer than a 5.x shows a voice note, by its own stated length: nothing decoded.
   *
   * Such a note goes to a 5.x as an ordinary file, never as a WAV voice note.
   */
  [[nodiscard]] virtual bool isTooLongForALegacyVoiceNote( const QByteArray& note ) const = 0;

  /**
   * @brief The Ogg/Opus note for a 5.x's WAV.
   * @param wav The WAV as received, whole.
   * @param waveform Set to the note's bars (one byte each), when it converts.
   * @param duration_ms Set to the WAV's length as its bytes hold it, converted or not; 0 when it is no WAV this side reads.
   * @return The Ogg/Opus note; empty if wav is not a WAV this side reads.
   */
  [[nodiscard]] virtual QByteArray fromLegacyWav( const QByteArray& wav, QByteArray* waveform, qint64* duration_ms ) const = 0;
};

#endif // MM_LEGACYVOICECONVERTERINTERFACE_H
