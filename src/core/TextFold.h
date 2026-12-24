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

#ifndef MM_TEXTFOLD_H
#define MM_TEXTFOLD_H

#include <QList>
#include <QString>
#include <QStringView>

#include <utility>

/**
 * @class TextFold
 * @brief A text as a search compares it: case and accents left out.
 *
 * Each code point decomposed (NFKD), its combining marks dropped, then
 * case-folded: "perche" equals "Perch\u00E9", "strasse" equals
 * "Stra\u00DFe", "\u03C3" the Greek final sigma, "\u0435" the Cyrillic
 * "\u0451". The one rule of every search of BeeBEEP (a chat's text, the
 * names of a list, the preset messages), so they all find the same.
 *
 * **Deliberately code point by code point**: each folded unit can say the
 * range of the original text it came from, so a match can be given back
 * in the text as written, never in the folded one.
 */
class TextFold
{
public:
  /** A folded unit's origin: the start and the end of the code point it came from, in the original text's units. */
  using Origin = std::pair<qsizetype, qsizetype>;

  TextFold() = delete;

  /**
   * @brief Appends text's folded form to folded.
   * @param text The text as written.
   * @param folded Receives the folded units, after what it holds.
   * @param origins When given, one Origin per unit appended.
   */
  static void append( QStringView text, QString& folded, QList<Origin>* origins = nullptr );

  /** @brief text folded. */
  [[nodiscard]] static QString folded( QStringView text );
};

#endif // MM_TEXTFOLD_H
