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

#ifndef MM_BACKUPSETTINGSPAYLOAD_H
#define MM_BACKUPSETTINGSPAYLOAD_H

#include <QByteArray>
#include <QVariantMap>

/**
 * @class BackupSettingsPayload
 * @brief A backup's Settings entry: the travelling keys of `beebeep6.ini` (SettingsPortability::travelling()), each value in a form this payload names.
 *
 * Layout (QDataStream, Qt_6_0, BigEndian): quint8 version (1), quint32
 * count, then per key: QString key, quint8 value type, QByteArray the
 * value's bytes in that type's form. Keys in the map's order, each once.
 *
 * **Deliberately no QVariant on the stream**: the import reads a file from
 * outside, and a streamed variant builds whatever type the file names. A
 * value is one of a closed list (ValueType); a value of another type is
 * dropped when written and counted, a type this build does not know is
 * skipped when read (its bytes have a length) and counted, so a later build
 * may add one. A known type whose bytes do not decode, a key twice, more
 * than c_maxValues keys, a list of more than c_maxListStrings strings: the
 * entry is damaged. A longer list is dropped when written, as a value of no
 * form is.
 */
class BackupSettingsPayload
{
public:
  /** @brief The forms a value takes: explicit values, append-only. */
  enum class ValueType : quint8
  {
    String = 1,     /**< QString. */
    StringList = 2, /**< QStringList: quint32 count, then each QString. */
    ByteArray = 3,  /**< QByteArray. */
    Bool = 4,       /**< quint8, 0 or 1. */
    Integer = 5,    /**< qint64: every integer type up to its range. */
    Double = 6,     /**< double: float and double. */
    NumValueTypes   /**< Sentinel: the types this build knows are below it. */
  };

  /** @brief The most keys an entry holds: the ini holds a few hundred. */
  static constexpr quint32 c_maxValues = 4096;

  /** @brief The most strings a StringList value holds: the longest that travels (the tips seen, the recent emoji) holds a few dozen. */
  static constexpr quint32 c_maxListStrings = 1024;

  BackupSettingsPayload() = default;

  /** @param values What SettingsPortability::travelling() gave; a value of no ValueType is dropped and counted. */
  explicit BackupSettingsPayload( const QVariantMap& values );

  /** @return Every key kept, with its value; an integer as qint64. */
  [[nodiscard]] inline const QVariantMap& values() const noexcept { return m_values; }

  /** @return The values dropped: written, of no ValueType; read, of a type this build does not know. */
  [[nodiscard]] inline int droppedCount() const noexcept { return m_droppedCount; }

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a payload built by toByteArray(), by this or a newer build.
   * @param bytes The entry's content (untrusted).
   * @param ok Set to false for a truncated or malformed stream, a known type that does not decode, a key twice or too many keys.
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static BackupSettingsPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QVariantMap m_values;
  int m_droppedCount = 0;
};

#endif // MM_BACKUPSETTINGSPAYLOAD_H
