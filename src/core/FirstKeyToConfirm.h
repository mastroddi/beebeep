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

#ifndef MM_FIRSTKEYTOCONFIRM_H
#define MM_FIRSTKEYTOCONFIRM_H

#include "CoreTypes.h"

#include <QDateTime>
#include <QMetaType>
#include <QString>

/**
 * @struct FirstKeyToConfirm
 * @brief One 5.x colleague whose first key of the new BeeBEEP waits for the person: what the review shows to judge by.
 *
 * Built by Core::firstKeysToConfirm() from the user's row (when and where
 * the key first showed up, kept with it) and from the bridge (whether the
 * colleague's BeeBEEP 5.x is connected right now, and from where -- known
 * only while that link is up, never stored).
 *
 * **A flag is a contradiction found, its absence no proof**: isFlagged()
 * is true when the 5.x client is online while the new key showed up
 * somewhere else -- another host, over Bluetooth, or a place not known
 * yet. The same host is not flagged (both programs on one computer), yet
 * two people can share one address (a terminal server, a NAT): the choice
 * stays the person's, row by row.
 */
struct FirstKeyToConfirm
{
  VNumber userId{ ID_INVALID };   /**< The colleague's row. */
  QDateTime since;                /**< When the key was pinned to wait (User::keyToConfirmSince()). */
  QString fromHost;               /**< The first direct network link's host address; empty when not known or over Bluetooth. */
  bool overBluetooth{ false };    /**< The first direct link was Bluetooth, nearby. */
  bool legacyOnline{ false };     /**< The colleague's BeeBEEP 5.x is connected through the bridge right now. */
  QString legacyOnlineFrom;       /**< That 5.x link's host address; empty when not known. */

  /** @brief Whether the 5.x client is online right now from another place than the one the new key showed up at. */
  [[nodiscard]] bool isFlagged() const noexcept { return legacyOnline && ( overBluetooth || fromHost.isEmpty() || legacyOnlineFrom != fromHost ); }
};

Q_DECLARE_METATYPE( FirstKeyToConfirm )

#endif // MM_FIRSTKEYTOCONFIRM_H
