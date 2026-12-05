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

#ifndef MM_LEGACYVOICECONVERTER_H
#define MM_LEGACYVOICECONVERTER_H

#include "LegacyVoiceConverterInterface.h"

/**
 * @class LegacyVoiceConverter
 * @brief LegacyVoiceConverterInterface through VoiceNoteTranscoder: the 16 kHz mono WAV toward a 5.x, the encoder's default Opus from one.
 */
class LegacyVoiceConverter : public LegacyVoiceConverterInterface
{
public:
  [[nodiscard]] QByteArray toLegacyWav( const QByteArray& note ) const override;
  [[nodiscard]] bool isTooLongForALegacyVoiceNote( const QByteArray& note ) const override;
  [[nodiscard]] QByteArray fromLegacyWav( const QByteArray& wav, QByteArray* waveform, qint64* duration_ms ) const override;
};

#endif // MM_LEGACYVOICECONVERTER_H
