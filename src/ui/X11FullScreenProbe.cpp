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

#include "X11FullScreenProbe.h"
#include "Log.h"

#include <QGuiApplication>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace
{
constexpr int c_xcbMajorVersion = 1; // libxcb.so.1
constexpr uint32_t c_mostStates = 32; // a window has a handful

/** xcb hands its replies over to be freed. */
struct Freed
{
  void operator()( void* reply ) const { std::free( reply ); }
};
}

X11FullScreenProbe::X11FullScreenProbe()
 : m_xcb( QStringLiteral( "xcb" ), c_xcbMajorVersion )
{
#if QT_CONFIG( xcb )
  const auto* x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
  if( x11 == nullptr || x11->connection() == nullptr || !m_xcb.load() )
    return;

  mp_internAtom = reinterpret_cast<InternAtom>( m_xcb.resolve( "xcb_intern_atom" ) );
  mp_internAtomReply = reinterpret_cast<InternAtomReply>( m_xcb.resolve( "xcb_intern_atom_reply" ) );
  mp_getProperty = reinterpret_cast<GetProperty>( m_xcb.resolve( "xcb_get_property" ) );
  mp_getPropertyReply = reinterpret_cast<GetPropertyReply>( m_xcb.resolve( "xcb_get_property_reply" ) );
  mp_getPropertyValue = reinterpret_cast<GetPropertyValue>( m_xcb.resolve( "xcb_get_property_value" ) );
  const auto get_setup = reinterpret_cast<GetSetup>( m_xcb.resolve( "xcb_get_setup" ) );
  const auto roots_iterator = reinterpret_cast<RootsIterator>( m_xcb.resolve( "xcb_setup_roots_iterator" ) );
  if( !mp_internAtom || !mp_internAtomReply || !mp_getProperty || !mp_getPropertyReply || !mp_getPropertyValue || !get_setup || !roots_iterator )
  {
    qCWarning( lcUi ) << "X11FullScreenProbe finds xcb without the functions it needs";
    return;
  }

  mp_connection = x11->connection();
  const ScreenIterator screens = roots_iterator( get_setup( mp_connection ) );
  m_root = screens.remaining > 0 ? screens.data->root : 0;
  m_activeWindow = atomOf( "_NET_ACTIVE_WINDOW" );
  m_state = atomOf( "_NET_WM_STATE" );
  m_fullScreen = atomOf( "_NET_WM_STATE_FULLSCREEN" );
#endif
}

uint32_t X11FullScreenProbe::atomOf( const char* name ) const
{
  const std::unique_ptr<AtomReply, Freed> reply( mp_internAtomReply( mp_connection, mp_internAtom( mp_connection, 0, static_cast<uint16_t>( std::strlen( name ) ), name ), nullptr ) );
  return reply ? reply->atom : 0;
}

bool X11FullScreenProbe::isFullScreenInFront() const
{
  if( mp_connection == nullptr || m_root == 0 )
    return false;

  // Null when the window went meanwhile.
  const auto read = [ this ]( uint32_t window, uint32_t property, uint32_t most )
  {
    std::unique_ptr<PropertyReply, Freed> reply( mp_getPropertyReply( mp_connection, mp_getProperty( mp_connection, 0, window, property, 0, 0, most ), nullptr ) );
    if( reply && ( reply->format != 32 || reply->valueLength == 0 ) )
      reply.reset();
    return reply;
  };

  const auto active = read( m_root, m_activeWindow, 1 );
  const uint32_t window = active ? *static_cast<const uint32_t*>( mp_getPropertyValue( active.get() ) ) : 0;
  if( window == 0 )
    return false;
  const auto states = read( window, m_state, c_mostStates );
  if( !states )
    return false;
  const auto* first = static_cast<const uint32_t*>( mp_getPropertyValue( states.get() ) );
  return std::find( first, first + states->valueLength, m_fullScreen ) != first + states->valueLength;
}
