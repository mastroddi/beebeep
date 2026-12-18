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

import QtQuick

// What the catalogue shows here, one place for its screen, the Apps tab's row
// and the tab's badge, so that none promises what another does not list.
QtObject
{
  /** **None with the games off**: the catalogue does not say an entry's kind, and every one it lists is a game. None on iOS, until Apple's rule is read (offersMiniApps). */
  readonly property bool showsMiniApps: catalogueController.offersMiniApps && pluginController.miniAppsAllowed && pluginController.gamesOn
  /** The Mini Apps to update; 0 where the screen would not list them. */
  readonly property int updateCount: catalogueController.available && catalogueController.fetchAllowed && showsMiniApps ? catalogueController.updateCount : 0
}
