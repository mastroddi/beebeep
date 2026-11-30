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

#ifndef MM_UNKNOWNTYPENOTICEPAYLOAD_H
#define MM_UNKNOWNTYPENOTICEPAYLOAD_H

#include <QByteArray>
#include <QString>

/**
 * @class UnknownTypeNoticePayload
 * @brief Network payload carried by a Message::Type::UnknownTypeNotice: "I could not read type N, I am <appVersion>".
 *
 * A receiver that meets a Message::Type it does not know -- direct, or
 * inside a relay envelope -- answers its sender with this, once per
 * (peer, type) per run. The sender learns the receiver's version and
 * stops sending it that type.
 *
 * **type() is the raw wire value**, never a Message::Type: by definition
 * the writer does not know it as one. The reader checks it against its
 * own range before acting on it.
 */
class UnknownTypeNoticePayload
{
public:
  /** @brief Constructs an empty payload. */
  UnknownTypeNoticePayload() = default;

  /**
   * @brief Constructs a notice for one type.
   * @param type The raw Message::Type value this side could not read.
   * @param app_version This side's own UserSystemInfo::appVersion().
   */
  UnknownTypeNoticePayload( qint32 type, const QString& app_version );

  /** @brief The raw type value the notice's writer could not read. */
  [[nodiscard]] inline qint32 type() const noexcept;

  /** @brief The notice's writer's own appVersion, possibly empty. */
  [[nodiscard]] inline const QString& appVersion() const noexcept;

  /**
   * @brief Serializes this payload into its binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag, false only if the buffer is truncated or below the oldest readable version.
   * @return The reconstructed payload; default-constructed on failure.
   */
  [[nodiscard]] static UnknownTypeNoticePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  qint32 m_type{ -1 };
  QString m_appVersion;
};

inline qint32 UnknownTypeNoticePayload::type() const noexcept { return m_type; }
inline const QString& UnknownTypeNoticePayload::appVersion() const noexcept { return m_appVersion; }

#endif // MM_UNKNOWNTYPENOTICEPAYLOAD_H
