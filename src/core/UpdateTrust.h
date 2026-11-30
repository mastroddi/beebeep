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

#ifndef MM_UPDATETRUST_H
#define MM_UPDATETRUST_H

#include <QtGlobal>

/**
 * @struct UpdateTrust
 * @brief What the update check keeps between runs about the files it accepted (the settings' `[Updates]`).
 */
struct UpdateTrust
{
  qint64 floor{ 0 };              ///< The highest serial accepted: a lower one is an older file replayed. 0 before any.
  qint64 floorReset{ 0 };         ///< The highest `floorReset` an offline-signed file was obeyed for: a reset is never replayed. 0 before any.
  bool onlineKeyRevoked{ false }; ///< An offline-signed file ended the online key's trust for the update file, for good.

  [[nodiscard]] bool operator==( const UpdateTrust& ) const noexcept = default;
};

#endif // MM_UPDATETRUST_H
