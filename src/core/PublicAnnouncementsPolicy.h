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

#ifndef MM_PUBLICANNOUNCEMENTSPOLICY_H
#define MM_PUBLICANNOUNCEMENTSPOLICY_H

#include <optional>

/**
 * @struct PublicAnnouncementsPolicy
 * @brief The administrator's word on what this device takes from strangers over Bluetooth: each switch locked only when the rc sets it.
 *
 * Read from the rc file (RcPolicy::publicAnnouncementsPolicy(),
 * `[PublicAnnouncements]`). A school turns people nearby off for every
 * tablet; a person cannot turn it back on. A plain data holder: bare
 * fields.
 *
 * **Deliberately hearsSos not optional**: a call for help from a stranger
 * is heard whatever the person chooses, so there is no person's value for
 * the rc to lock over -- only the administrator turns it off.
 */
struct PublicAnnouncementsPolicy
{
  std::optional<bool> hearsPeopleNearby; /**< Set: whether strangers' beeps over Bluetooth are heard, locked; unset, the person's own choice. */
  std::optional<bool> showsBusinesses;        /**< Set: whether venues' announcements are shown (and relayed), locked; unset, the person's own choice. */
  bool hearsSos{ true };                 /**< Whether a stranger's call for help is heard: true unless the administrator says false. */

  [[nodiscard]] bool operator==( const PublicAnnouncementsPolicy& other ) const = default;
};

#endif // MM_PUBLICANNOUNCEMENTSPOLICY_H
