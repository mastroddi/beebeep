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

#ifndef MM_BLUETOOTHWRITEPROOF_H
#define MM_BLUETOOTHWRITEPROOF_H

#include <QtGlobal>

/**
 * @class BluetoothWriteProof
 * @brief What one central's writes prove about the link's ATT MTU, for a peripheral whose platform does not say it.
 *
 * Qt's Apple peripheral never reports an MTU: mtu() answers 0, mtuChanged()
 * never comes, and the value CoreBluetooth holds per central stays inside
 * Qt. A value of N bytes in one write needs an ATT MTU of at least N + 3,
 * and the MTU is the same both ways, so what a central wrote is room this
 * side may use for its notifications.
 *
 * **Deliberately a lower bound, never the MTU itself**: it grows only as far
 * as the central's frames do. That is enough: on an iPad 7 peripheral the
 * throughput stopped growing well below the largest write.
 *
 * **A long write proves too much, and only hurts its author**: a central's
 * prepared write arrives as one value over MTU - 3. BeeBEEP's central never
 * sends one; a hostile central that does gets notifications cut to its real
 * MTU, which breaks its own stream. The proof lives in that central's link, so
 * the next central starts from nothing.
 *
 * **Only up**: a proof is never withdrawn, a smaller write proves nothing new.
 */
class BluetoothWriteProof
{
public:
  /**
   * @brief Takes a write the central made.
   * @param value_size The whole value's bytes.
   * @return True when it proved more than before.
   */
  [[nodiscard]] bool noteWrite( qsizetype value_size ) noexcept;

  /** @brief The ATT MTU proved so far, 0 before any write. */
  [[nodiscard]] int mtu() const noexcept { return m_mtu; }

  /**
   * @brief The MTU a link answers.
   * @param platform_mtu What the platform says: 0 or -1 when it says nothing.
   * @return The platform's value when it has one, else the proof, else platform_mtu as it came.
   */
  [[nodiscard]] int linkMtu( int platform_mtu ) const noexcept;

private:
  int m_mtu = 0;
};

#endif // MM_BLUETOOTHWRITEPROOF_H
