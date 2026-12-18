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

#include "WindowShower.h"
#include "Log.h"

#include <QGuiApplication>
#include <QLibrary>
#include <QWindow>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>

struct xcb_connection_t;

namespace
{

constexpr int c_xcbMajorVersion = 1; // libxcb.so.1
constexpr uint8_t c_replace = 0;
constexpr uint8_t c_format = 32; // bits of each value
constexpr uint32_t c_cardinal = 6; // the type CARDINAL, the same on every X server
constexpr uint32_t c_window = 33; // the type WINDOW
constexpr uint32_t c_wmHints = 35; // WM_HINTS, the property and its type
constexpr uint32_t c_wmHintsSize = 9; // its values: flags, input, initial_state, ...
constexpr uint32_t c_stateHint = 2; // the flag that says initial_state counts
constexpr uint32_t c_normalState = 1;

// What these functions take and give, as xcb's stable interface lays it out.
struct Cookie { unsigned int sequence; };
struct AtomReply { uint8_t responseType; uint8_t pad; uint16_t sequence; uint32_t length; uint32_t atom; };
struct PropertyReply { uint8_t responseType; uint8_t format; uint16_t sequence; uint32_t length; uint32_t type; uint32_t bytesAfter; uint32_t valueLength; uint8_t pad[ 12 ]; };

using InternAtom = Cookie (*)( xcb_connection_t*, uint8_t, uint16_t, const char* );
using InternAtomReply = AtomReply* (*)( xcb_connection_t*, Cookie, void** );
using GetProperty = Cookie (*)( xcb_connection_t*, uint8_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t );
using GetPropertyReply = PropertyReply* (*)( xcb_connection_t*, Cookie, void** );
using GetPropertyValue = void* (*)( const PropertyReply* );
using ChangeProperty = Cookie (*)( xcb_connection_t*, uint8_t, uint32_t, uint32_t, uint32_t, uint8_t, uint32_t, const void* );

/** xcb hands its replies over to be freed. */
struct Freed
{
  void operator()( void* reply ) const { std::free( reply ); }
};

} // namespace

// Documented at its declaration, which exists on this system only: the API reference leaves it out.
//! @cond
void WindowShower::prepareForX11sMap( const QWindow& window )
{
#if QT_CONFIG( xcb )
  const auto* x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
  xcb_connection_t* connection = x11 ? x11->connection() : nullptr;
  QLibrary xcb( QStringLiteral( "xcb" ), c_xcbMajorVersion ); // found at run time, never linked: Qt's own X11 plugin has it loaded
  const auto intern_atom = reinterpret_cast<InternAtom>( xcb.resolve( "xcb_intern_atom" ) );
  const auto intern_atom_reply = reinterpret_cast<InternAtomReply>( xcb.resolve( "xcb_intern_atom_reply" ) );
  const auto get_property = reinterpret_cast<GetProperty>( xcb.resolve( "xcb_get_property" ) );
  const auto get_property_reply = reinterpret_cast<GetPropertyReply>( xcb.resolve( "xcb_get_property_reply" ) );
  const auto get_property_value = reinterpret_cast<GetPropertyValue>( xcb.resolve( "xcb_get_property_value" ) );
  const auto change_property = reinterpret_cast<ChangeProperty>( xcb.resolve( "xcb_change_property" ) );
  if( !connection || !intern_atom || !intern_atom_reply || !get_property || !get_property_reply || !get_property_value || !change_property )
  {
    qCWarning( lcUi ) << "WindowShower finds no xcb to speak with -- the window may take the keyboard";
    return;
  }

  const auto atom_of = [ & ]( const char* name ) -> uint32_t
  {
    const std::unique_ptr<AtomReply, Freed> reply( intern_atom_reply( connection, intern_atom( connection, 0, static_cast<uint16_t>( std::strlen( name ) ), name ), nullptr ) );
    return reply ? reply->atom : 0;
  };
  // Null when the window does not have it.
  const auto read = [ & ]( uint32_t property, uint32_t type, uint32_t values )
  {
    std::unique_ptr<PropertyReply, Freed> reply( get_property_reply( connection, get_property( connection, 0, static_cast<uint32_t>( window.winId() ), property, type, 0, values ), nullptr ) );
    if( reply && ( reply->format != c_format || reply->valueLength != values ) )
      reply.reset();
    return reply;
  };
  const auto write = [ & ]( uint32_t of_window, uint32_t property, uint32_t type, uint32_t values, const uint32_t* first )
  {
    change_property( connection, c_replace, of_window, property, type, c_format, values, first );
  };
  const auto own_window = static_cast<uint32_t>( window.winId() );

  if( const auto hints = read( c_wmHints, c_wmHints, c_wmHintsSize ) )
  {
    auto* first = static_cast<uint32_t*>( get_property_value( hints.get() ) );
    first[ 0 ] |= c_stateHint;
    first[ 2 ] = c_normalState;
    write( own_window, c_wmHints, c_wmHints, c_wmHintsSize, first );
  }

  // The user's time lies in a window of its own where the window manager knows of it, as Qt writes it.
  const auto time_window = read( atom_of( "_NET_WM_USER_TIME_WINDOW" ), c_window, 1 );
  const uint32_t holder = time_window ? *static_cast<const uint32_t*>( get_property_value( time_window.get() ) ) : own_window;
  constexpr uint32_t c_never = 0;
  write( holder, atom_of( "_NET_WM_USER_TIME" ), c_cardinal, 1, &c_never );
#else
  Q_UNUSED( window )
#endif
}
//! @endcond
