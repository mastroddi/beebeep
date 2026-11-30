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


#ifndef MM_NOKEYRINGSECRETSTORE_H
#define MM_NOKEYRINGSECRETSTORE_H

#include "SecretStoreInterface.h"

/**
 * @class NoKeyringSecretStore
 * @brief The keyring of a run that must not use one: every operation is Unavailable, and nothing reaches the OS.
 *
 * **Deliberately not the platform's store, never constructed**: a portable
 * copy keeps its master secret in its own settings file and leaves nothing
 * on the computer it runs on, so CoreBootstrap gives MasterSecretStore this
 * one in place of the OS keyring -- a slip that asked it would find no
 * keyring, never the account's entry.
 */
class NoKeyringSecretStore : public SecretStoreInterface
{
public:
  [[nodiscard]] Result read( const QString& key, QByteArray& out_value ) const override;
  Result write( const QString& key, const QByteArray& value ) override;
  Result remove( const QString& key ) override;
};

#endif // MM_NOKEYRINGSECRETSTORE_H
