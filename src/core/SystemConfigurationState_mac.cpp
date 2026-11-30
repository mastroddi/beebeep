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

#include "SystemConfigurationState.h"

#include <QString>

#include <memory>

#include <CoreFoundation/CoreFoundation.h>
#include <SystemConfiguration/SystemConfiguration.h>

namespace
{

/** The pattern of every network service's IPv4 state key. */
const CFStringRef c_serviceIPv4Pattern = CFSTR( "State:/Network/Service/.*/IPv4" );

/** Owns a Core Foundation object: CFRelease() when it goes out of scope. */
using CFOwner = std::unique_ptr<const void, decltype( &CFRelease )>;

/** Called for each entry of one service's state: its string values into the map. */
void addStringEntry( const void* key, const void* value, void* context )
{
  if( CFGetTypeID( key ) != CFStringGetTypeID() || CFGetTypeID( value ) != CFStringGetTypeID() )
    return;
  static_cast<QVariantMap*>( context )->insert( QString::fromCFString( static_cast<CFStringRef>( key ) ), QString::fromCFString( static_cast<CFStringRef>( value ) ) );
}

/** Called for each matched key of the store: a dictionary value becomes one state. */
void addServiceState( const void* key, const void* value, void* context )
{
  Q_UNUSED( key )
  if( CFGetTypeID( value ) != CFDictionaryGetTypeID() )
    return;
  QVariantMap state;
  CFDictionaryApplyFunction( static_cast<CFDictionaryRef>( value ), addStringEntry, &state );
  static_cast<QList<QVariantMap>*>( context )->append( state );
}

}

namespace SystemConfigurationState
{

QList<QVariantMap> serviceIPv4States()
{
  SCDynamicStoreRef store = SCDynamicStoreCreate( kCFAllocatorDefault, CFSTR( "BeeBEEP" ), nullptr, nullptr );
  if( !store )
    return {};
  const CFOwner store_owner( store, &CFRelease );

  const void* pattern_values[] = { c_serviceIPv4Pattern };
  CFArrayRef patterns = CFArrayCreate( kCFAllocatorDefault, pattern_values, 1, &kCFTypeArrayCallBacks );
  if( !patterns )
    return {};
  const CFOwner patterns_owner( patterns, &CFRelease );

  CFDictionaryRef values = SCDynamicStoreCopyMultiple( store, nullptr, patterns );
  if( !values )
    return {};
  const CFOwner values_owner( values, &CFRelease );

  QList<QVariantMap> states;
  CFDictionaryApplyFunction( values, addServiceState, &states );
  return states;
}

} // namespace SystemConfigurationState
