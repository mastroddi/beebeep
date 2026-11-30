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

#ifndef MM_GIOSETTINGSREADER_H
#define MM_GIOSETTINGSREADER_H

#include <QByteArray>
#include <QLibrary>
#include <QString>

/**
 * @class GioSettingsReader
 * @brief Reads a boolean key of one GSettings schema (GNOME's settings), with GIO loaded at run time.
 *
 * **Deliberately no link to GIO**: BeeBEEP does not depend on GLib's
 * libraries to build or to start; where `libgio-2.0` is present (every
 * GNOME desktop) this class opens it with QLibrary and resolves the few C
 * functions it needs, whose interface GLib has kept unchanged since 2.32.
 * A missing library, function, schema or key leaves the reader invalid,
 * and boolValue() answers its fallback -- GIO aborts the process on an
 * unknown schema or key, so both are looked up before they are used.
 *
 * **A read is cheap and always current**: GSettings' dconf backend reads
 * the value from a mapped file and checks at each read whether it
 * changed, so no change signal (and no GLib main loop) is needed.
 */
class GioSettingsReader
{
public:
  /**
   * @brief Opens GIO and the schema; invalid when either is missing.
   * @param schema_id The schema, e.g. "org.gnome.desktop.notifications".
   * @param key The boolean key boolValue() reads, e.g. "show-banners".
   */
  GioSettingsReader( const QString& schema_id, const QString& key );
  ~GioSettingsReader();
  GioSettingsReader( const GioSettingsReader& ) = delete;
  GioSettingsReader& operator=( const GioSettingsReader& ) = delete;
  GioSettingsReader( GioSettingsReader&& ) = delete;
  GioSettingsReader& operator=( GioSettingsReader&& ) = delete;

  /** @brief Whether GIO, the schema and the key were all found. */
  [[nodiscard]] bool isValid() const noexcept;

  /**
   * @brief The key's current value, or fallback when the reader is invalid.
   * @param fallback What to answer without GIO, the schema or the key.
   */
  [[nodiscard]] bool boolValue( bool fallback ) const;

private:
  using GetBooleanFunction = int (*)( void*, const char* );
  using UnrefFunction = void (*)( void* );

  QLibrary m_gio;
  QByteArray m_key;
  void* mp_settings{ nullptr };
  GetBooleanFunction mp_getBoolean{ nullptr };
  UnrefFunction mp_objectUnref{ nullptr };
};

#endif // MM_GIOSETTINGSREADER_H
