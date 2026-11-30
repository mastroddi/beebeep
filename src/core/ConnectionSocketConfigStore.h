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

#ifndef MM_CONNECTIONSOCKETCONFIGSTORE_H
#define MM_CONNECTIONSOCKETCONFIGSTORE_H

#include "ConnectionSocketConfig.h"

#include <QMutex>

/**
 * @class ConnectionSocketConfigStore
 * @brief Thread-safe holder for a single ConnectionSocketConfig shared by every ConnectionSocket.
 *
 * Not a singleton: explicitly owned (typically by Application) and shared by
 * reference with whatever creates ConnectionSocket instances, on whichever
 * thread that happens to be. snapshot() hands out a value copy under a mutex,
 * so reading the current config while another thread calls update() is safe.
 *
 * Deliberately snapshot based rather than exposing live, per-field access: a
 * ConnectionSocket takes a snapshot once at construction and keeps using it
 * for the lifetime of that connection. Changing policy while a handshake or
 * an established connection is in flight never mutates state a socket is
 * actively using; only connections created after update() see the new values.
 */
class ConnectionSocketConfigStore
{
public:
  /**
   * @brief Constructs the store with an initial configuration.
   * @param initial Configuration new snapshots return until the next update().
   */
  explicit ConnectionSocketConfigStore( const ConnectionSocketConfig& initial = ConnectionSocketConfig() );

  ConnectionSocketConfigStore( const ConnectionSocketConfigStore& ) = delete;
  ConnectionSocketConfigStore& operator=( const ConnectionSocketConfigStore& ) = delete;

  /**
   * @brief Returns a value copy of the current configuration. Safe to call from any thread.
   * @return Current configuration snapshot.
   */
  [[nodiscard]] ConnectionSocketConfig snapshot() const;

  /**
   * @brief Replaces the current configuration. Safe to call from any thread.
   * @param config New configuration; future snapshot() calls return this until the next update().
   */
  void update( const ConnectionSocketConfig& config );

private:
  mutable QMutex m_mutex;
  ConnectionSocketConfig m_config;
};

#endif // MM_CONNECTIONSOCKETCONFIGSTORE_H
