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

#include "GioSettingsReader.h"
#include "Log.h"

namespace
{
constexpr int c_gioMajorVersion = 0; // libgio-2.0.so.0
}

GioSettingsReader::GioSettingsReader( const QString& schema_id, const QString& key )
 : m_gio( QStringLiteral( "gio-2.0" ), c_gioMajorVersion ),
   m_key( key.toUtf8() )
{
  if( !m_gio.load() )
  {
    qCDebug( lcUi ) << "GioSettingsReader finds no GIO library:" << qPrintable( m_gio.errorString() );
    return;
  }

  using SourceGetDefaultFunction = void* (*)();
  using SourceLookupFunction = void* (*)( void*, const char*, int );
  using SchemaHasKeyFunction = int (*)( void*, const char* );
  using SchemaUnrefFunction = void (*)( void* );
  using SettingsNewFunction = void* (*)( const char* );

  const auto source_get_default = reinterpret_cast<SourceGetDefaultFunction>( m_gio.resolve( "g_settings_schema_source_get_default" ) );
  const auto source_lookup = reinterpret_cast<SourceLookupFunction>( m_gio.resolve( "g_settings_schema_source_lookup" ) );
  const auto schema_has_key = reinterpret_cast<SchemaHasKeyFunction>( m_gio.resolve( "g_settings_schema_has_key" ) );
  const auto schema_unref = reinterpret_cast<SchemaUnrefFunction>( m_gio.resolve( "g_settings_schema_unref" ) );
  const auto settings_new = reinterpret_cast<SettingsNewFunction>( m_gio.resolve( "g_settings_new" ) );
  mp_getBoolean = reinterpret_cast<GetBooleanFunction>( m_gio.resolve( "g_settings_get_boolean" ) );
  mp_objectUnref = reinterpret_cast<UnrefFunction>( m_gio.resolve( "g_object_unref" ) );
  if( !source_get_default || !source_lookup || !schema_has_key || !schema_unref || !settings_new || !mp_getBoolean || !mp_objectUnref )
  {
    qCWarning( lcUi ) << "GioSettingsReader finds GIO without the GSettings functions it needs";
    return;
  }

  void* source = source_get_default();
  void* schema = source ? source_lookup( source, schema_id.toUtf8().constData(), 1 ) : nullptr;
  if( !schema )
  {
    qCDebug( lcUi ) << "GioSettingsReader finds no schema" << schema_id;
    return;
  }
  const bool has_key = schema_has_key( schema, m_key.constData() ) != 0;
  schema_unref( schema );
  if( !has_key )
  {
    qCDebug( lcUi ) << "GioSettingsReader finds no key" << key << "in" << schema_id;
    return;
  }

  mp_settings = settings_new( schema_id.toUtf8().constData() );
}

GioSettingsReader::~GioSettingsReader()
{
  // The library itself stays loaded: GLib's types cannot be unloaded.
  if( mp_settings )
    mp_objectUnref( mp_settings );
}

bool GioSettingsReader::isValid() const noexcept
{
  return mp_settings != nullptr;
}

bool GioSettingsReader::boolValue( bool fallback ) const
{
  if( !mp_settings )
    return fallback;
  return mp_getBoolean( mp_settings, m_key.constData() ) != 0;
}
