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

#ifndef MM_POWERSAVEPROBEINTERFACE_H
#define MM_POWERSAVEPROBEINTERFACE_H

/**
 * @class PowerSaveProbeInterface
 * @brief Tells whether the device is saving power right now -- Low Power Mode on macOS/iOS, Battery Saver elsewhere.
 *
 * Same seam as LocalNetworkProbeInterface: one real adapter per platform
 * (PowerSaveProbe, one implementation file each), a fake for tests.
 * **Deliberately polled**: Core asks every few ticks, since a read is cheap
 * on every platform and a change notification exists only on some of them.
 */
class PowerSaveProbeInterface
{
public:
  virtual ~PowerSaveProbeInterface() = default;

  /** @brief True while the system asks apps to save power. Must return quickly: called on the thread Core lives on. */
  [[nodiscard]] virtual bool isPowerSaving() = 0;
};

#endif // MM_POWERSAVEPROBEINTERFACE_H
