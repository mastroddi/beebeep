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

#ifndef MM_SECURITYMANAGER_H
#define MM_SECURITYMANAGER_H

#include "AesGcm.h"

#include <QByteArray>
#include <QCache>
#include <QMutex>
#include <QString>
#include <QtGlobal>
#include <atomic>
#include <optional>

/**
 * @class SecurityManager
 * @brief Authenticated encryption of text and binary buffers using AES-256-GCM (OpenSSL EVP).
 *
 * Offers two flavours:
 *
 *  - Password based (encryptText/encryptBuffer and their decrypt
 *    counterparts): a key is derived from a password via PBKDF2-HMAC-SHA256
 *    on every call. Intended for data at rest (e.g. sensitive columns in
 *    the local SQLite database), where paying the KDF cost per call is
 *    acceptable and desirable. encryptBufferArgon2id() derives it with
 *    Argon2id instead, for a password a person may have chosen (the
 *    secret store's file): every guess then costs memory, not only time.
 *    decryptBuffer() reads both: the blob names its KDF and its cost.
 *
 *  - Raw key based (encryptBufferWithKey/encryptTextWithKey and their
 *    decrypt counterparts): the caller supplies an already-established
 *    32 byte session key directly, no KDF involved. Intended for the P2P
 *    message transport, where a KDF on every inbound/outbound message
 *    would be prohibitively expensive. The session key itself is expected
 *    to come from a separate key-exchange step (not part of this class).
 *    The blob is a version byte and a random 96-bit nonce (both AAD), the
 *    ciphertext and the tag: 29 bytes on top of the plaintext.
 */
class SecurityManager
{
public:
  /**
   * @brief Constructs the instance with a fixed PBKDF2 iteration count used for every encryptText/encryptBuffer call, and the Argon2id memory encryptBufferArgon2id() spends.
   * @param kdf_iterations Iteration count to use; falls back to c_defaultKdfIterations if zero, bounded to c_maxKdfIterations (what the reader accepts) above it.
   * @param argon2_memory_kib Argon2id's memory in KiB; falls back to c_defaultArgon2MemoryKib if zero, bounded to what Argon2id::derive() accepts. The tests pass a small one.
   */
  explicit SecurityManager( quint32 kdf_iterations = c_defaultKdfIterations, quint32 argon2_memory_kib = c_defaultArgon2MemoryKib );

  /**
   * @brief Clears the derived-key cache before destruction.
   */
  ~SecurityManager();

  // Shared by reference across threads, never copied.
  SecurityManager( const SecurityManager& ) = delete;
  SecurityManager& operator=( const SecurityManager& ) = delete;
  SecurityManager( SecurityManager&& ) = delete;
  SecurityManager& operator=( SecurityManager&& ) = delete;

  // Password based (KDF + AES-256-GCM). For data at rest.

  /**
   * @brief Encrypts text under a password, deriving a fresh key via PBKDF2 on every call.
   * @param text Plaintext to encrypt.
   * @param password Password the returned blob will be decryptable with; must not be empty.
   * @return Self-describing blob (format, salt, nonce, ciphertext, tag), or an empty array on error.
   */
  [[nodiscard]] QByteArray encryptText( const QString& text,
                                        const QByteArray& password ) const;

  /**
   * @brief Decrypts and authenticates a blob produced by encryptText.
   * @param encrypted_array Blob previously returned by encryptText.
   * @param password Password used at encryption time.
   * @return Decrypted text; a null QString if decryption or authentication failed, distinct from a valid empty message.
   */
  [[nodiscard]] QString decryptText( const QByteArray& encrypted_array,
                                     const QByteArray& password ) const;

  /**
   * @brief Encrypts a binary buffer under a password, deriving a fresh key via PBKDF2 on every call.
   * @param buffer Plaintext bytes to encrypt.
   * @param password Password the returned blob will be decryptable with; must not be empty.
   * @return Self-describing blob (format, salt, nonce, ciphertext, tag), or an empty array on error.
   */
  [[nodiscard]] QByteArray encryptBuffer( const QByteArray& buffer,
                                          const QByteArray& password ) const;

  /**
   * @brief Encrypts a binary buffer under a password, deriving the key with Argon2id (c_defaultArgon2TimeCost passes, the constructor's memory, c_defaultArgon2Lanes lanes).
   *
   * **For a password a person may have chosen**: the blob is the same format as encryptBuffer()'s, its KDF byte 2 and its
   * cost in the header (memory in KiB in the 32-bit field, passes and lanes in the byte beside it), all authenticated --
   * decryptBuffer() reads it, and a later build may raise the cost without a new format.
   * @param buffer Plaintext bytes to encrypt.
   * @param password Password the returned blob will be decryptable with; must not be empty.
   * @return Self-describing blob, or an empty array on error.
   */
  [[nodiscard]] QByteArray encryptBufferArgon2id( const QByteArray& buffer,
                                                  const QByteArray& password ) const;

  /** @brief Whether @p blob is a password blob whose key is derived with Argon2id (encryptBufferArgon2id()); false for PBKDF2's and for anything else. */
  [[nodiscard]] static bool isArgon2idBlob( const QByteArray& blob ) noexcept;

  /** @brief What a password blob is, read from its header alone: classifyPasswordBlob(). */
  enum class PasswordBlobFormat
  {
    Ours,    ///< This build's version, a KDF and cipher it knows, a cost in the range it accepts: decryptBuffer() can try it.
    Newer,   ///< Our magic, but a later version, KDF, cipher or a cost above this reader's range: written by a later BeeBEEP.
    Foreign  ///< Not a password blob of ours (too short, another magic, an earlier version, a malformed header).
  };

  /**
   * @brief Classifies a password blob (encryptBuffer(), encryptBufferArgon2id()) by its header, without any password.
   *
   * **Deliberately apart from a wrong password**: a file a later BeeBEEP sealed must never read as "the wrong secret",
   * which leads its owner to set it aside and start over. The version 3 is a database value's (encryptForDatabase()):
   * Newer here too, so a later password blob takes the version 4.
   * @param blob The stored bytes.
   * @return Ours, Newer or Foreign.
   */
  [[nodiscard]] static PasswordBlobFormat classifyPasswordBlob( const QByteArray& blob ) noexcept;

  /**
   * @brief Decrypts and authenticates a blob produced by encryptBuffer or encryptBufferArgon2id (its header names its KDF).
   * @param encrypted_buffer Blob previously returned by encryptBuffer.
   * @param password Password used at encryption time.
   * @return Decrypted bytes; a null QByteArray if decryption or authentication failed, distinct from valid empty content.
   */
  [[nodiscard]] QByteArray decryptBuffer( const QByteArray& encrypted_buffer,
                                          const QByteArray& password ) const;

  /**
   * @brief Encrypts one database value under a password, a caller-supplied salt and the context of where the value is stored.
   *
   * The password based header with the version 3 (a database value),
   * then one **context-format byte**, then the ciphertext and the tag. The
   * GCM additional data is that header (41 bytes) followed by @p context:
   * the bytes that name the value's place (its table, column and row), so
   * a value moved or swapped to another place fails its tag. **The context
   * itself is never stored**: the reader builds it again from where it
   * read the value, in the format the byte names. The salt is the
   * caller's, fixed per database file, so deriveKey()'s cache pays the
   * PBKDF2 once per process, not once per row.
   * @param buffer Plaintext bytes to encrypt.
   * @param password Must not be empty.
   * @param salt Exactly c_saltSize bytes, the database file's own.
   * @param context_format The format @p context is built in, stored in the blob for the reader.
   * @param context The value's place, as that format builds it.
   * @return The blob, or an empty array on error.
   */
  [[nodiscard]] QByteArray encryptForDatabase( const QByteArray& buffer, const QByteArray& password, const QByteArray& salt,
                                               quint8 context_format, const QByteArray& context ) const;

  /** @brief The context-format byte of a database blob (encryptForDatabase()); empty for anything shorter than a database blob's overhead or not of version 3. */
  [[nodiscard]] static std::optional<quint8> databaseContextFormatOf( const QByteArray& blob ) noexcept;

  /** @brief What a stored database value is, read from its header alone: classifyDatabaseBlob(). */
  enum class DatabaseBlobFormat
  {
    Ours,    ///< This build's version, context format, KDF, cipher and cost range: decryptForDatabase() can try it.
    Newer,   ///< Our magic, but a later version, context format, KDF, cipher or cost: written by a later BeeBEEP.
    Foreign, ///< Not a database value at all (too short, another magic, a zero cost): damaged.
    Older    ///< Our magic, but an earlier version or context format 0: written before this format (or a damaged byte -- the two look the same there).
  };

  /**
   * @brief Classifies a database blob by its header, without any key.
   * @param blob A stored value.
   * @param known_context_format The highest context format this build builds (DatabaseSealContext::c_format).
   * @return Newer only for a header a later writer could have made under the growth rules: the version, the context format, the
   *         KDF or cipher id, or a cost above what this reader accepts. **Deliberately apart from a wrong password**: a newer value
   *         must never lead to "start over".
   */
  [[nodiscard]] static DatabaseBlobFormat classifyDatabaseBlob( const QByteArray& blob, quint8 known_context_format ) noexcept;

  /**
   * @brief Decrypts and authenticates a database blob against the context of the place it was read from.
   * @param encrypted_buffer A blob from encryptForDatabase().
   * @param password The password used at encryption time.
   * @param context The place the value was read from, built in the format databaseContextFormatOf() names.
   * @return The plaintext; a null QByteArray on any failure -- another password, a modified byte, or another place.
   */
  [[nodiscard]] QByteArray decryptForDatabase( const QByteArray& encrypted_buffer, const QByteArray& password, const QByteArray& context ) const;

  // Raw key based (AES-256-GCM only, no KDF). For the message transport.

  /**
   * @brief Encrypts text under an already-established session key, without any key derivation.
   * @param text Plaintext to encrypt.
   * @param key Raw AES-256-GCM key, exactly c_keySize bytes.
   * @return Self-describing blob (format, nonce, ciphertext, tag), or an empty array on error.
   */
  [[nodiscard]] QByteArray encryptTextWithKey( const QString& text,
                                               const QByteArray& key ) const;

  /**
   * @brief Decrypts and authenticates a blob produced by encryptTextWithKey.
   * @param encrypted_array Blob previously returned by encryptTextWithKey.
   * @param key Raw AES-256-GCM key used at encryption time, exactly c_keySize bytes.
   * @return Decrypted text; a null QString if decryption or authentication failed, distinct from a valid empty message.
   */
  [[nodiscard]] QString decryptTextWithKey( const QByteArray& encrypted_array,
                                            const QByteArray& key ) const;

  /**
   * @brief Encrypts a binary buffer under an already-established session key, without any key derivation.
   * @param buffer Plaintext bytes to encrypt.
   * @param key Raw AES-256-GCM key, exactly c_keySize bytes.
   * @param associated_data Authenticated beside the blob's header, not encrypted nor carried: what the caller sends in clear and a hop must not change (a relay envelope's own header). Non-empty marks the blob as format 3, so it opens only with the same bytes given again.
   * @return Self-describing blob (format, nonce, ciphertext, tag), or an empty array on error.
   */
  [[nodiscard]] QByteArray encryptBufferWithKey( const QByteArray& buffer,
                                                 const QByteArray& key,
                                                 const QByteArray& associated_data = QByteArray() ) const;

  /**
   * @brief Decrypts and authenticates a blob produced by encryptBufferWithKey.
   * @param encrypted_buffer Blob previously returned by encryptBufferWithKey.
   * @param key Raw AES-256-GCM key used at encryption time, exactly c_keySize bytes.
   * @param associated_data The same bytes given at encryption; any difference fails authentication.
   * @return Decrypted bytes; a null QByteArray if decryption or authentication failed, distinct from valid empty content.
   */
  [[nodiscard]] QByteArray decryptBufferWithKey( const QByteArray& encrypted_buffer,
                                                 const QByteArray& key,
                                                 const QByteArray& associated_data = QByteArray() ) const;

  /**
   * @brief Returns the PBKDF2 iteration count this instance was configured with.
   * @return Configured iteration count.
   */
  [[nodiscard]] quint32 kdfIterations() const noexcept { return m_kdfIterations; }

  /**
   * @brief Enables or disables caching of derived password keys; disabling also clears the cache.
   * @param enabled True to keep future derived keys cached, false to derive on every call.
   */
  void setKeyCacheEnabled( bool enabled );

  /**
   * @brief Reports whether derived password keys are currently being cached.
   * @return True if the key cache is enabled.
   */
  [[nodiscard]] bool isKeyCacheEnabled() const noexcept;

  /**
   * @brief Discards every cached derived key.
   */
  void clearKeyCache();

  /**
   * @brief Returns the number of derived keys currently held in the cache.
   * @return Cache entry count, bounded by c_keyCacheCapacity.
   */
  [[nodiscard]] int keyCacheSize() const;

  /** OWASP 2023 floor for PBKDF2-HMAC-SHA256. */
  static constexpr quint32 c_defaultKdfIterations = 210000;

  /** Ceiling accepted when decrypting. */
  static constexpr quint32 c_maxKdfIterations = 10000000;

  /** Argon2id's cost in encryptBufferArgon2id(): RFC 9106's second recommended setting (3 passes, 64 MiB, 4 lanes), about 0.13 s on an Apple M1. */
  static constexpr quint32 c_defaultArgon2TimeCost = 3;
  static constexpr quint32 c_defaultArgon2MemoryKib = 64 * 1024;
  static constexpr quint32 c_defaultArgon2Lanes = 4;

  /** AES-256-GCM key size in bytes: required length of the raw session key. */
  static constexpr int c_keySize = AesGcm::c_keySize;

  static constexpr int c_saltSize = 16;
  static constexpr int c_nonceSize = AesGcm::c_nonceSize;
  static constexpr int c_tagSize = AesGcm::c_tagSize;

  /** Bytes a password based blob carries on top of the plaintext. */
  static constexpr int c_headerSize = 40;
  static constexpr int c_overhead = c_headerSize + c_tagSize;

  /** Bytes a database blob carries on top of the plaintext: the password based header, the context-format byte, the tag. */
  static constexpr int c_databaseHeaderSize = c_headerSize + 1;
  static constexpr int c_databaseOverhead = c_databaseHeaderSize + c_tagSize;

  /** Bytes a key based blob carries on top of the plaintext: the version byte and the nonce, then the tag. */
  static constexpr int c_keyHeaderSize = 1 + c_nonceSize;
  static constexpr int c_keyOverhead = c_keyHeaderSize + c_tagSize;

  /**
   * Derived keys are kept for at most this many password/salt pairs.
   * **Small on purpose**: every blob here is local -- each database file
   * keeps one salt (beebeep.db, beecache.db, beelegacy.db: one entry each,
   * hit on every row after the first) and the secret store's file is read
   * once -- and nothing from the network reaches this class's password
   * path any more, so no stranger can fill it with salts never seen again.
   */
  static constexpr int c_keyCacheCapacity = 8;


private:
  struct DerivedKey
  {
    quint8 cipherKey[ c_keySize ];

    DerivedKey();
    ~DerivedKey();
  };

  /**
   * Fills key from the cache or a fresh derivation; false (key left zeroed) when the derivation fails -- a caller then refuses, never seals under that key.
   * kdf, cost_byte and cost_word are the header's own: PBKDF2 (cost_byte 0, cost_word the iterations) or Argon2id (cost_byte
   * passes << 4 | lanes, cost_word the memory in KiB).
   */
  [[nodiscard]] bool deriveKey( const QByteArray& password_utf8,
                                const quint8* salt,
                                quint8 kdf,
                                quint8 cost_byte,
                                quint32 cost_word,
                                DerivedKey& key ) const;

  [[nodiscard]] QByteArray cacheKeyFor( const QByteArray& password_utf8,
                                        const quint8* salt,
                                        quint8 kdf,
                                        quint8 cost_byte,
                                        quint32 cost_word ) const;

  const quint32 m_kdfIterations;
  const quint32 m_argon2MemoryKib;
  std::atomic<bool> m_keyCacheEnabled;

  mutable QMutex m_cacheMutex;
  mutable QCache<QByteArray, DerivedKey> m_keyCache;
};

#endif // MM_SECURITYMANAGER_H
