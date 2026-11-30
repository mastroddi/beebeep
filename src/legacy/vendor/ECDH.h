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

// Vendored from the old BeeBEEP 5.x tree (src/ecdh/ECDH.h, svn r1592). The
// curve selection block is the original; the Qt `ECDH::Keys` class is not
// vendored (LegacyKeyExchange is its port) and the two remaining functions
// moved to the LegacyEcdh namespace.

#ifndef MM_LEGACY_ECDH_H
#define MM_LEGACY_ECDH_H

#include <QtGlobal>


/*
  Crypto using elliptic curves defined over the finite binary field GF(2^m) where m is prime.
  The curves used are the anomalous binary curves (ABC-curves) or also called Koblitz curves.
  This class of curves was chosen because it yields efficient implementation of operations.
  Curves available - their different NIST/SECG names and eqivalent symmetric security level:
      NIST      SEC Group     strength
    ------------------------------------
      K-163     sect163k1      80 bit
      B-163     sect163r2      80 bit
      K-233     sect233k1     112 bit
      B-233     sect233r1     112 bit
      K-283     sect283k1     128 bit
      B-283     sect283r1     128 bit
      K-409     sect409k1     192 bit
      B-409     sect409r1     192 bit
      K-571     sect571k1     256 bit
      B-571     sect571r1     256 bit
  Curve parameters from:
    http://www.secg.org/sec2-v2.pdf
    http://csrc.nist.gov/publications/fips/fips186-3/fips_186-3.pdf
  Reference:
    https://www.ietf.org/rfc/rfc4492.txt
*/

#define ECDH_CURVE_NIST_B163  1
#define ECDH_CURVE_NIST_K163  2
#define ECDH_CURVE_NIST_B233  3
#define ECDH_CURVE_NIST_K233  4
#define ECDH_CURVE_NIST_B283  5
#define ECDH_CURVE_NIST_K283  6
#define ECDH_CURVE_NIST_B409  7
#define ECDH_CURVE_NIST_K409  8
#define ECDH_CURVE_NIST_B571  9
#define ECDH_CURVE_NIST_K571 10

/* Curve selected (must be the same for all BeeBEEP in your network) */
#define ECDH_CURVE ECDH_CURVE_NIST_K163

#if defined(ECDH_CURVE) && (ECDH_CURVE != 0)
 #if   (ECDH_CURVE == ECDH_CURVE_NIST_K163) || (ECDH_CURVE == ECDH_CURVE_NIST_B163)
  #define ECDH_CURVE_DEGREE       163
  #define ECDH_PRIVATE_KEY_SIZE   24
 #elif (ECDH_CURVE == ECDH_CURVE_NIST_K233) || (ECDH_CURVE == ECDH_CURVE_NIST_B233)
  #define ECDH_CURVE_DEGREE       233
  #define ECDH_PRIVATE_KEY_SIZE   32
 #elif (ECDH_CURVE == ECDH_CURVE_NIST_K283) || (ECDH_CURVE == ECDH_CURVE_NIST_B283)
  #define ECDH_CURVE_DEGREE       283
  #define ECDH_PRIVATE_KEY_SIZE   36
 #elif (ECDH_CURVE == ECDH_CURVE_NIST_K409) || (ECDH_CURVE == ECDH_CURVE_NIST_B409)
  #define ECDH_CURVE_DEGREE       409
  #define ECDH_PRIVATE_KEY_SIZE   52
 #elif (ECDH_CURVE == ECDH_CURVE_NIST_K571) || (ECDH_CURVE == ECDH_CURVE_NIST_B571)
  #define ECDH_CURVE_DEGREE       571
  #define ECDH_PRIVATE_KEY_SIZE   72
 #endif
#endif

#define ECDH_PUBLIC_KEY_SIZE (2*ECDH_PRIVATE_KEY_SIZE)

/**
 * @namespace LegacyEcdh
 * @brief Elliptic-curve Diffie-Hellman over the NIST binary curves, exactly as the old BeeBEEP 5.x generation computes it.
 *
 * **Byte order fixed to little-endian**: the original casts its `quint8`
 * key buffers straight to `quint32*`, which is undefined behavior in C++20
 * (strict aliasing, and unaligned access on ARM) and ties the byte layout
 * to the host's endianness. Every x86/ARM build of the old generation is
 * little-endian, so these two functions convert each buffer to and from
 * little-endian 32-bit words explicitly instead -- the same bytes on the
 * wire, with no aliasing. The field arithmetic in ECDH.cpp is otherwise the
 * original, untouched.
 */
namespace LegacyEcdh
{

/**
 * @brief Computes public_key (ECDH_PUBLIC_KEY_SIZE bytes) from private_key (ECDH_PRIVATE_KEY_SIZE bytes).
 *
 * **Deliberately modifies private_key**: as in the original, the bits above
 * the curve order's degree are cleared in place, and the caller must keep
 * using the cleared key for generateSharedKey().
 */
void generatePublicKey( quint8* public_key, quint8* private_key );

/**
 * @brief Computes the shared point (ECDH_PUBLIC_KEY_SIZE bytes) into output.
 * @return False, leaving output untouched, if others_pub is the point at infinity or not on the curve.
 */
[[nodiscard]] bool generateSharedKey( const quint8* private_key, const quint8* others_pub, quint8* output );

} // namespace LegacyEcdh

#endif // MM_LEGACY_ECDH_H
