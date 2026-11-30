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

#ifndef MM_KEYCHAINMASTERSECRET_H
#define MM_KEYCHAINMASTERSECRET_H

#include "MasterSecretPayload.h"
#include "SecretStoreInterface.h"

#include <QByteArray>

/**
 * @class KeychainMasterSecret
 * @brief The one keychain item BeeBEEP keeps on Apple platforms: the master secret that unlocks `beebeep.secrets`, read or
 * created once at start.
 *
 * **Why one item**: the Apple keychain asks "allow access" once per item for every differently signed build that reads it
 * (a development build, then the Developer ID one). With the database password and the two E2E keys as three items that
 * was three prompts and more; with this one item and the rest in EncryptedFileSecretStore it is one, and none at all for
 * a user whose items only ever met one signature. The same 32 random bytes unlock every data folder of the account.
 *
 * **Never a new master over an existing store**: the store file existing with no item means the item was lost, and a new
 * one would only make the store unreadable twice over -- Missing tells the caller to set the file aside first.
 */
class KeychainMasterSecret
{
public:
  /** @brief What resolve() found. */
  enum class Outcome
  {
    Read,        /**< The item was there: its bytes are the master secret. */
    Created,     /**< No item and no store file: fresh random bytes, written to the keychain. */
    Missing,     /**< No item, but a store file exists: nothing was created -- the file is unreadable without the lost item. */
    Denied,      /**< The keychain refused a read or the new item's write (a declined prompt, a locked keychain, a quit during its wait): nothing may be minted this run. */
    Unavailable, /**< No keychain backend answers, for the read or the new item's write: the caller falls back to the settings file. */
    Unreadable   /**< An item BeeBEEP cannot read as a master (another size, a later build's form) while a store file exists: nothing may be minted, set aside or written this run. */
  };

  /** @brief The item's key in the keychain (service "BeeBEEP", like every other item of BeeBEEP's). */
  static constexpr auto c_key = "BeeBEEP/MasterSecret";

  /** @brief The size of a created master secret, in bytes. */
  static constexpr int c_size = 32;

  /**
   * @brief Reads the master secret, or creates it when neither it nor a store exists.
   * @param keychain The keychain backend (AppleKeychainSecretStore in production).
   * @param store_file_exists Whether `beebeep.secrets` is already in the data folder.
   * @param out_master Set to the master secret on Read and Created; left untouched otherwise.
   * @param out_payload Optional: set on Read to the whole entry, the master and any identity kept beside it, on Created to the fresh master alone; left untouched otherwise.
   */
  [[nodiscard]] static Outcome resolve( SecretStoreInterface& keychain, bool store_file_exists, QByteArray& out_master,
                                        MasterSecretPayload* out_payload = nullptr );

  /**
   * @brief Makes the entry hold wanted -- the master and, beside it, the default folder's identity or none -- with at
   * most one write, and none when the entry already holds the same (current, as resolve() read or created it).
   *
   * **The same by meaning, never by bytes**: a plain master and the versioned form of the same master with no
   * identity are the same, so an entry written by an earlier build is not rewritten for nothing.
   * @return Result::Ok when nothing needed writing or the write succeeded; the keychain's refusal otherwise.
   */
  [[nodiscard]] static SecretStoreInterface::Result keep( SecretStoreInterface& keychain, const MasterSecretPayload& current,
                                                          const MasterSecretPayload& wanted );
};

#endif // MM_KEYCHAINMASTERSECRET_H
