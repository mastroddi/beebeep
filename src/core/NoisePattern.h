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


#ifndef MM_NOISEPATTERN_H
#define MM_NOISEPATTERN_H

#include <QtGlobal>

/**
 * @enum NoisePattern
 * @brief The two Noise handshake patterns a Bluetooth link runs, as the byte its handshake frames carry.
 *
 * Explicit values, append-only, a trailing sentinel to range-check
 * untrusted input; 0 is never a pattern.
 */
enum class NoisePattern : quint8
{
  IK = 1, /**< The dialer knows the acceptor's static key: a contact. Neither static key in clear, nothing to a stranger. */
  XX = 2, /**< Neither knows the other: a search. Both static keys encrypted, the acceptor's to whoever initiated. */
  NumNoisePatterns
};

#endif // MM_NOISEPATTERN_H
