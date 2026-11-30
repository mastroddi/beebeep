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

#include "AppleKeychainSecretStore.h"
#include "Log.h"

#include <QMutexLocker>
#include <QString>

#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>

#include <memory>
#include <type_traits>

namespace
{

/**
 * Keychain "service" every BeeBEEP secret is stored under -- the same one
 * QtKeychainSecretStore uses, see this class's own header comment.
 */
constexpr QLatin1StringView c_serviceName( "BeeBEEP" );

/** @brief A Core Foundation object this code created or copied, released when it goes out of scope. */
template<typename T>
using OwnedCFRef = std::unique_ptr<std::remove_pointer_t<T>, void ( * )( CFTypeRef )>;

/**
 * @brief Builds the query every operation starts from: one generic-password item, addressed by service and account.
 */
OwnedCFRef<CFMutableDictionaryRef> newItemQuery( const QString& key )
{
  OwnedCFRef<CFMutableDictionaryRef> query( CFDictionaryCreateMutable( kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks ), CFRelease );
  const OwnedCFRef<CFStringRef> service( QString( c_serviceName ).toCFString(), CFRelease );
  const OwnedCFRef<CFStringRef> account( key.toCFString(), CFRelease );

  CFDictionarySetValue( query.get(), kSecClass, kSecClassGenericPassword );
  CFDictionarySetValue( query.get(), kSecAttrService, service.get() );
  CFDictionarySetValue( query.get(), kSecAttrAccount, account.get() );
  return query;
}

/**
 * @brief Sets, on iOS, the class every item is kept in: readable after the first unlock (see the class's comment); nothing elsewhere.
 */
void setAccessibleClass( CFMutableDictionaryRef attributes )
{
#if defined( Q_OS_IOS )
  CFDictionarySetValue( attributes, kSecAttrAccessible, kSecAttrAccessibleAfterFirstUnlock );
#else
  Q_UNUSED( attributes );
#endif
}

/**
 * @brief Maps a Security.framework status onto SecretStoreInterface's own, coarser result, logging anything that is not a plain success or a missing item.
 *
 * The same folding QtKeychainSecretStore's qtkeychain mapping applies:
 * a declined or impossible prompt and "no keychain available" are
 * AccessDenied, so a refused read never sends the master secret to the
 * settings file (MasterSecretStore); only an error that says nothing about
 * the user is Unavailable.
 */
SecretStoreInterface::Result toSecretStoreResult( OSStatus status, const char* operation, const QString& key )
{
  switch( status )
  {
  case errSecSuccess:
    return SecretStoreInterface::Result::Ok;
  case errSecItemNotFound:
    return SecretStoreInterface::Result::NotFound;
  default:
    break;
  }

  const OwnedCFRef<CFStringRef> message( SecCopyErrorMessageString( status, nullptr ), CFRelease );
  qCWarning( lcDatabase ) << "AppleKeychainSecretStore:" << operation << "for key" << key << "failed with status" << status
                          << qPrintable( message ? QString::fromCFString( message.get() ) : QString() );

  switch( status )
  {
  case errSecUserCanceled:
  case errSecInteractionNotAllowed:
  case errSecAuthFailed:
  case errSecNotAvailable:
    return SecretStoreInterface::Result::AccessDenied;
  default:
    return SecretStoreInterface::Result::Unavailable;
  }
}

} // anonymous namespace

SecretStoreInterface::Result AppleKeychainSecretStore::read( const QString& key, QByteArray& out_value ) const
{
  const QMutexLocker locker( &m_cacheMutex );
  const auto cached = m_cache.constFind( key );
  if( cached != m_cache.cend() )
  {
    out_value = cached.value();
    return SecretStoreInterface::Result::Ok;
  }

  const OwnedCFRef<CFMutableDictionaryRef> query = newItemQuery( key );
  CFDictionarySetValue( query.get(), kSecReturnData, kCFBooleanTrue );
  CFDictionarySetValue( query.get(), kSecMatchLimit, kSecMatchLimitOne );

  CFTypeRef found = nullptr;
  const OSStatus status = SecItemCopyMatching( query.get(), &found );
  const OwnedCFRef<CFTypeRef> owned_found( found, CFRelease );

  const SecretStoreInterface::Result result = toSecretStoreResult( status, "read", key );
  if( result != SecretStoreInterface::Result::Ok )
    return result;

  if( !found || CFGetTypeID( found ) != CFDataGetTypeID() )
  {
    qCWarning( lcDatabase ) << "AppleKeychainSecretStore: read for key" << key << "returned no data -- reporting it unavailable";
    return SecretStoreInterface::Result::Unavailable;
  }

  out_value = QByteArray::fromCFData( static_cast<CFDataRef>( found ) );
  m_cache.insert( key, out_value );
#if defined( Q_OS_IOS )
  // An item an earlier build wrote keeps the default class until updated: once per key and process, the attribute
  // alone. A refusal changes nothing read: the secret is here, the next start tries again.
  if( !m_classChecked.contains( key ) )
  {
    m_classChecked.insert( key );
    const OwnedCFRef<CFMutableDictionaryRef> item = newItemQuery( key );
    const OwnedCFRef<CFMutableDictionaryRef> changes( CFDictionaryCreateMutable( kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks ), CFRelease );
    setAccessibleClass( changes.get() );
    const OSStatus update_status = SecItemUpdate( item.get(), changes.get() );
    if( update_status != errSecSuccess )
      qCWarning( lcDatabase ) << "AppleKeychainSecretStore: could not bring the item for key" << key << "to the after-first-unlock class, status" << update_status;
  }
#endif
  return SecretStoreInterface::Result::Ok;
}

SecretStoreInterface::Result AppleKeychainSecretStore::write( const QString& key, const QByteArray& value )
{
  const QMutexLocker locker( &m_cacheMutex );
  const auto cached = m_cache.constFind( key );
  if( cached != m_cache.cend() && cached.value() == value )
    return SecretStoreInterface::Result::Ok;

  const OwnedCFRef<CFMutableDictionaryRef> query = newItemQuery( key );
  const OwnedCFRef<CFDataRef> data( value.toCFData(), CFRelease );

  // Update first: overwriting is the common case after the first run, and
  // a separate existence check would only add a round trip and a race.
  const OwnedCFRef<CFMutableDictionaryRef> changes( CFDictionaryCreateMutable( kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks ), CFRelease );
  CFDictionarySetValue( changes.get(), kSecValueData, data.get() );
  setAccessibleClass( changes.get() );

  OSStatus status = SecItemUpdate( query.get(), changes.get() );
  if( status == errSecItemNotFound )
  {
    CFDictionarySetValue( query.get(), kSecValueData, data.get() );
    setAccessibleClass( query.get() );
    status = SecItemAdd( query.get(), nullptr );
  }

  const SecretStoreInterface::Result result = toSecretStoreResult( status, "write", key );
  if( result == SecretStoreInterface::Result::Ok )
    m_cache.insert( key, value );
  else
    m_cache.remove( key ); // what the keychain holds now is unknown: the next read asks it
  return result;
}

SecretStoreInterface::Result AppleKeychainSecretStore::remove( const QString& key )
{
  const QMutexLocker locker( &m_cacheMutex );
  m_cache.remove( key );
  const OwnedCFRef<CFMutableDictionaryRef> query = newItemQuery( key );
  const OSStatus status = SecItemDelete( query.get() );

  if( status == errSecItemNotFound )
    return SecretStoreInterface::Result::Ok; // already absent -- matches SecretStoreInterface::remove()'s own contract

  return toSecretStoreResult( status, "remove", key );
}
