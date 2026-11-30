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

#ifndef MM_BACKUPSECRETSPAYLOAD_H
#define MM_BACKUPSECRETSPAYLOAD_H

#include <QByteArray>
#include <QMap>
#include <QString>

/**
 * @class BackupSecretsPayload
 * @brief A backup's Secrets entry: the secret store's entries that travel, by key, in clear inside the file's seal.
 *
 * Layout (QDataStream, Qt_6_0, BigEndian): quint8 version (1), quint32
 * count, then per entry: QString key, QByteArray value. Keys in the map's
 * order, each once; a key twice, an empty key or more than c_maxSecrets
 * entries is damage.
 *
 * **Deliberately wiped and never copied**: the values are identity keys
 * and database passwords. The class cannot be copied, only moved, and its
 * destructor wipes every value it holds (SecretBytes::wipe()); toByteArray()
 * fills one buffer of its exact size, never grown, and those bytes are the
 * caller's to wipe once written. What a value was
 * read from or handed in as is the caller's too: a QByteArray shares its
 * bytes until written, so wiping one copy leaves the others.
 */
class BackupSecretsPayload
{
public:
  /** @brief The most entries: two identities' keys, two passwords and a few more. */
  static constexpr quint32 c_maxSecrets = 256;
  /** @brief The longest value: a key or a password is far shorter. */
  static constexpr qsizetype c_maxValueBytes = 64 * 1024;

  BackupSecretsPayload() = default;

  /** @param secrets The entries, key to value; the payload takes its own copy and wipes it. */
  explicit BackupSecretsPayload( const QMap<QString, QByteArray>& secrets );

  ~BackupSecretsPayload();
  BackupSecretsPayload( const BackupSecretsPayload& ) = delete;
  BackupSecretsPayload& operator=( const BackupSecretsPayload& ) = delete;
  BackupSecretsPayload( BackupSecretsPayload&& other ) noexcept;
  BackupSecretsPayload& operator=( BackupSecretsPayload&& other ) noexcept;

  /** @return The entries; a copy taken from it is the caller's to wipe. */
  [[nodiscard]] inline const QMap<QString, QByteArray>& secrets() const noexcept { return m_secrets; }

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a payload built by toByteArray(), by this or a newer build.
   * @param bytes The entry's content (untrusted).
   * @param ok Set to false for a truncated or malformed stream, an empty key, a key twice, too many entries or too long a value.
   * @return The payload; default-constructed on failure, with what was read wiped.
   */
  [[nodiscard]] static BackupSecretsPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  void wipe() noexcept;

  QMap<QString, QByteArray> m_secrets;
};

#endif // MM_BACKUPSECRETSPAYLOAD_H
