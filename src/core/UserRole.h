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

#ifndef MM_USERROLE_H
#define MM_USERROLE_H

#include <QFlags>

/**
 * @class UserRole
 * @brief Defines functional privileges and specialized network capabilities assigned to a peer.
 */
class UserRole
{
public:
  /**
   * @enum Role
   * @brief Bitmask flags representing specific user attributes and administrative capabilities.
   */
  enum Role {
    None             = 0x00, /**< Standard peer with default messaging privileges. */
    Helper           = 0x01, /**< Receives automated alerts, F1 calls, and emergency notifications (e.g., Help Desk / Hospitals). */
    Relay            = 0x02, /**< Bridge/router node used to route traffic across different subnets or VLANs. */
    AutomatedService = 0x08, /**< Bots, CI/CD integrations, or automated system scripts. */
    GroupAdmin       = 0x10, /**< Administrator of user groups or organizational units. */
    Restricted       = 0x20  /**< Guest or restricted user with limited communication privileges. */
  };

  /**
   * @brief Type alias for combination of Role flags.
   */
  Q_DECLARE_FLAGS( Roles, Role )
};

Q_DECLARE_OPERATORS_FOR_FLAGS( UserRole::Roles )

#endif // MM_USERROLE_H
