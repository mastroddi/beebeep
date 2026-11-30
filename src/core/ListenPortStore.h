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

#ifndef MM_LISTENPORTSTORE_H
#define MM_LISTENPORTSTORE_H

#include <QtGlobal>

class QSettings;

/**
 * @namespace ListenPortStore
 * @brief Persists this installation's own TCP listen port across restarts, so NetworkManager tends to keep reconnecting peers at the same address.
 *
 * Mirrors the LocalIdentityStore split for the same reason: NetworkManager
 * itself stays settings-agnostic (it lives on its own thread and only ever
 * deals in plain quint16 ports, see NetworkManager::start()'s own
 * three-step fallback), so the one place that actually reads/writes
 * something durable lives here instead. loadPreferred() is meant to be
 * called once, before NetworkManager::start(), to compute the port to try
 * first; save() is meant to be called from
 * Core::onNetworkListeningStarted() (wired to
 * NetworkManager::listeningStarted(), AutoConnection) every time start()
 * actually succeeds -- not just once at process launch -- so a port
 * learned via the fallback chain (or a future in-session rebind) becomes
 * next run's new preferred one too, the same self-healing behavior the legacy
 * codebase's own Settings "ListenerPort" key had.
 */
namespace ListenPortStore
{

/**
 * @brief Returns the port to try first, i.e. the one saved by a previous save() call, or NetworkDefaults::c_listenerPort if none was ever saved.
 * @param settings Backing store; must already be open/usable.
 * @return A port worth trying first -- never a signal for "pick any available port" (that is NetworkManager::start()'s own listen_port == 0 convention, unrelated to this store).
 */
quint16 loadPreferred( QSettings& settings );

/**
 * @brief Records bound_port as the port to prefer on the next run.
 * @param settings Backing store; must already be open/usable.
 * @param bound_port The TCP port NetworkManager::start() actually bound (NetworkManager::listeningStarted()'s own payload).
 */
void save( QSettings& settings, quint16 bound_port );

} // namespace ListenPortStore

#endif // MM_LISTENPORTSTORE_H
