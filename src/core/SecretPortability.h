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

#ifndef MM_SECRETPORTABILITY_H
#define MM_SECRETPORTABILITY_H

#include <QByteArray>
#include <QMap>
#include <QString>

/**
 * @class SecretPortability
 * @brief Which entries of the secret store are the person's and travel in a backup: SettingsPortability's counterpart for `beebeep.secrets`.
 *
 * Travels: each identity's database password and E2E key pair (one per
 * uuid: a folder that used a separate identity holds two), the network
 * password and the key it is sealed under. **Never the master**, which
 * is not an entry but what unlocks them, and **never a key no row names**:
 * whatever a later feature stores, or an administrator puts there, stays
 * on this computer until a row here says otherwise.
 */
class SecretPortability
{
public:
  SecretPortability() = delete;

  /** @return True when key is one a backup carries. */
  [[nodiscard]] static bool travels( const QString& key );

  /**
   * @brief Keeps the entries that travel; the others' values are wiped and dropped.
   * @param entries The store's entries (EncryptedFileSecretStore::entries()); left with those that travel.
   * @return How many were left out.
   */
  static int keepTravelling( QMap<QString, QByteArray>& entries );
};

#endif // MM_SECRETPORTABILITY_H
