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

#ifndef MM_SMARTPASSWORDPROTECTION_H
#define MM_SMARTPASSWORDPROTECTION_H

#include <QString>

#include <optional>

/**
 * @class SmartPasswordProtection
 * @brief Says how well a network password protects the network -- weak, medium or strong -- from an estimate of the guesses it costs.
 *
 * The meter under the network password field reads it, and so does the
 * administrator's minimum (`[Network] MinimumPasswordProtection`). **Only
 * advice by default**: any password can be applied unless that minimum
 * says otherwise.
 *
 * **The rule**: the password is split on spaces, hyphens, underscores and
 * dots into tokens. A token, case-folded with the usual swaps undone (0/o,
 * 1/i/l, 3/e, 4/a, 5/s, @/a, $/s) and stripped of trailing digits, that is
 * one of the common passwords and words counts 8 bits, plus 4 for a year
 * 1950-2039 at its end or 3.3 a trailing digit otherwise; a token of digits
 * alone that is such a year counts 4. Any other token counts its length
 * times log2 of its own pool (26 small letters, 26 capitals, 10 digits, 33
 * symbols, 100 more for anything beyond ASCII), a run of three or more
 * equal, consecutive or keyboard-row characters counting as one. **Two
 * readings, the lower wins**: the sum of the tokens; and, with two or more
 * tokens of three or more letters, 11 bits a word (a dictionary guesser's
 * view of a phrase) plus the other tokens. Weak below 40 bits, medium to
 * 59, strong from 60 -- six ordinary words, or twelve random characters.
 *
 * **Deliberately no cap on a short dense token**: an expert's twelve random
 * characters are strong, and the dictionary and run checks are what catch
 * the passwords that only look random.
 */
class SmartPasswordProtection
{
public:
  /** How well a password protects. Local only: never on the wire nor stored but by name in the rc. */
  enum class Level
  {
    Weak = 0,
    Medium = 1,
    Strong = 2
  };

  SmartPasswordProtection() = delete;

  /** @brief The level of @p password. */
  [[nodiscard]] static Level assess( const QString& password );

  /** @brief The estimate behind assess(), in bits -- exposed for the rule's own tests. */
  [[nodiscard]] static double estimatedBits( const QString& password );

  /** @brief The level an rc value names: `medium` or `strong`, case ignored; empty for anything else (`weak` is no minimum). */
  [[nodiscard]] static std::optional<Level> minimumFromName( const QString& name );
};

#endif // MM_SMARTPASSWORDPROTECTION_H
