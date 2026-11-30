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

#ifndef MM_SECRETSTOREINTERFACE_H
#define MM_SECRETSTOREINTERFACE_H

#include <QByteArray>
#include <QString>

/**
 * @class SecretStoreInterface
 * @brief Per-installation secret storage, backed by the OS keyring/credential manager.
 *
 * Deliberately a small BeeBEEP-owned abstraction rather than a direct
 * dependency on qtkeychain's own API, same rationale as
 * BluetoothCentralBackendInterface/BluetoothPeripheralBackendInterface:
 * the real adapter (QtKeychainSecretStore) implements this over
 * qtkeychain; a fully in-memory fake implements it for tests, proven
 * fake-to-fake first before anything real is built against it.
 *
 * Deliberately narrow -- three operations, no enumeration of what's
 * stored: every real backend (Secret Service, Credential Manager,
 * Keychain Services, Keystore) is addressed by an opaque key the caller
 * already knows, never discovered. It backs the database encryption
 * password and the E2E identity private key -- deliberately not the local
 * installation QUuid, which LocalIdentityStore keeps in the settings file
 * and which namespaces both of those keys.
 */
class SecretStoreInterface
{
public:
  /**
   * @brief Outcome of a SecretStore operation, distinguishing "nothing there yet" from a real failure.
   */
  enum class Result
  {
    Ok,           /**< Operation succeeded. */
    NotFound,     /**< read() only: no secret stored under this key yet -- not an error, the caller should generate one or prompt for it. */
    AccessDenied, /**< The backend exists but refused this request (locked keyring, user declined an OS prompt, ...). */
    Unavailable   /**< No usable backend at all on this platform/session (e.g. no Secret Service daemon running) -- callers must degrade to prompting, never crash or corrupt state. */
  };

  virtual ~SecretStoreInterface() = default;

  /**
   * @brief Reads a previously stored secret.
   * @param key Opaque identifier the secret was written under.
   * @param out_value Set to the stored bytes on Result::Ok; left untouched otherwise.
   * @return Result::Ok, Result::NotFound, Result::AccessDenied, or Result::Unavailable.
   */
  [[nodiscard]] virtual Result read( const QString& key, QByteArray& out_value ) const = 0;

  /**
   * @brief Writes (creating or overwriting) a secret.
   * @param key Opaque identifier to store the secret under.
   * @param value Bytes to store.
   * @return Result::Ok, Result::AccessDenied, or Result::Unavailable. Never Result::NotFound.
   */
  virtual Result write( const QString& key, const QByteArray& value ) = 0;

  /**
   * @brief Removes a stored secret, if present.
   * @param key Opaque identifier of the secret to remove.
   * @return Result::Ok (including if key was already absent), Result::AccessDenied, or Result::Unavailable.
   */
  virtual Result remove( const QString& key ) = 0;
};

#endif // MM_SECRETSTOREINTERFACE_H
