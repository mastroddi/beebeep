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

#ifndef MM_BACKUPINFOPAYLOAD_H
#define MM_BACKUPINFOPAYLOAD_H

#include <QByteArray>
#include <QString>

/**
 * @class BackupInfoPayload
 * @brief A backup file's first entry: when the file was made and by which build -- what a restore and support can read of it.
 *
 * A leading quint8 format version, then the fields, QDataStream pinned to
 * Qt_6_0/BigEndian; **fields only grow**, each read gated by the version,
 * trailing bytes ignored.
 */
class BackupInfoPayload
{
public:
  BackupInfoPayload() = default;

  /**
   * @param created_utc_seconds When the file was made, seconds since the epoch, UTC.
   * @param application_version The writer's version, e.g. "6.0.0".
   */
  BackupInfoPayload( qint64 created_utc_seconds, const QString& application_version );

  [[nodiscard]] inline qint64 createdUtcSeconds() const noexcept { return m_createdUtcSeconds; }
  [[nodiscard]] inline const QString& applicationVersion() const noexcept { return m_applicationVersion; }

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a payload built by toByteArray(), by this or a newer build.
   * @param bytes The entry's content (untrusted).
   * @param ok Set to false only for a truncated or malformed stream.
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static BackupInfoPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  qint64 m_createdUtcSeconds = 0;
  QString m_applicationVersion;
};

#endif // MM_BACKUPINFOPAYLOAD_H
