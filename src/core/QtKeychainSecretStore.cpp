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

#include "QtKeychainSecretStore.h"
#include "Log.h"

#include <keychain.h>

#include <QEventLoop>

#include <functional>
#include <optional>

namespace
{

/**
 * Fixed qtkeychain "service" namespace every BeeBEEP secret is stored
 * under -- see this class's own header comment.
 */
const QLatin1String c_serviceName( "BeeBEEP" );

/**
 * @brief Starts a qtkeychain job and waits for it on a private event loop, since SecretStoreInterface's own contract is synchronous.
 *
 * **Deliberately survives the wait ending before the job does**: a quit
 * while exec() runs (QCoreApplication::exit(), e.g. from a SIGTERM) stops
 * every running event loop, this private one included, and makes any later
 * one return at once. The job's backend still calls back into it
 * afterwards -- libsecret's lookup callback holds a raw pointer to the
 * job, with nothing to cancel it -- so the job must not be destroyed here:
 * it is heap-allocated and deletes itself once finished (qtkeychain's own
 * autoDelete), and this returns std::nullopt instead of a result the job
 * never produced. Otherwise an interrupted read would report Ok with an
 * empty value, and the late callback would crash the process.
 * **A wait cut short is AccessDenied, never NoBackendAvailable**: the
 * keyring was not proven absent (most often its unlock prompt was still
 * up), and "no keyring" lets a caller keep the master secret in the
 * settings file for good.
 * @param job Heap-allocated and not yet started; autoDelete must stay on. Never touch it after this returns.
 * @param on_finished Called with the finished job, before it deletes itself, to copy out any result it carries.
 * @return The job's error(), or QKeychain::AccessDenied if the wait ended before the job finished.
 */
QKeychain::Error runJobSynchronously( QKeychain::Job* job, const std::function<void( const QKeychain::Job& )>& on_finished = {} )
{
  std::optional<QKeychain::Error> error;
  QEventLoop loop;

  // loop is the connection's context object: if this returns before the job
  // finishes, the connection is gone with loop, so the lambda never reaches
  // this stack frame.
  QObject::connect( job, &QKeychain::Job::finished, &loop, [ &error, &loop, &on_finished ]( QKeychain::Job* finished_job )
  {
    error = finished_job->error();
    if( on_finished )
      on_finished( *finished_job );
    loop.quit();
  } );

  job->start();
  loop.exec();

  if( !error )
  {
    qCWarning( lcDatabase ) << "QtKeychainSecretStore: the wait for key" << job->key() << "ended before the keyring answered (application quitting?) -- reporting it refused";
    return QKeychain::AccessDenied;
  }

  return *error;
}

/**
 * @brief Maps a qtkeychain error onto SecretStoreInterface's own, coarser result.
 *
 * QKeychain::CouldNotDeleteEntry is folded into AccessDenied (the entry
 * existed but the backend refused to remove it), never Unavailable --
 * QtKeychainSecretStore::remove() itself special-cases EntryNotFound
 * separately, before this ever runs, so SecretStoreInterface::remove()'s own
 * "already absent is still Ok" contract holds.
 */
SecretStoreInterface::Result toSecretStoreResult( QKeychain::Error error )
{
  switch( error )
  {
  case QKeychain::NoError:
    return SecretStoreInterface::Result::Ok;
  case QKeychain::EntryNotFound:
    return SecretStoreInterface::Result::NotFound;
  case QKeychain::AccessDeniedByUser:
  case QKeychain::AccessDenied:
  case QKeychain::CouldNotDeleteEntry:
    return SecretStoreInterface::Result::AccessDenied;
  case QKeychain::NoBackendAvailable:
  case QKeychain::NotImplemented:
  case QKeychain::OtherError:
  default:
    return SecretStoreInterface::Result::Unavailable;
  }
}

} // anonymous namespace

SecretStoreInterface::Result QtKeychainSecretStore::read( const QString& key, QByteArray& out_value ) const
{
  auto* job = new QKeychain::ReadPasswordJob( c_serviceName );
  job->setKey( key );

  QByteArray value;
  const QKeychain::Error error = runJobSynchronously( job, [ &value ]( const QKeychain::Job& finished_job )
  {
    value = static_cast<const QKeychain::ReadPasswordJob&>( finished_job ).binaryData();
  } );

  if( error == QKeychain::NoError )
    out_value = value;

  return toSecretStoreResult( error );
}

SecretStoreInterface::Result QtKeychainSecretStore::write( const QString& key, const QByteArray& value )
{
  auto* job = new QKeychain::WritePasswordJob( c_serviceName );
  job->setKey( key );
  job->setBinaryData( value );

  return toSecretStoreResult( runJobSynchronously( job ) );
}

SecretStoreInterface::Result QtKeychainSecretStore::remove( const QString& key )
{
  auto* job = new QKeychain::DeletePasswordJob( c_serviceName );
  job->setKey( key );

  const QKeychain::Error error = runJobSynchronously( job );
  if( error == QKeychain::EntryNotFound )
    return SecretStoreInterface::Result::Ok; // already absent -- matches SecretStoreInterface::remove()'s own contract

  return toSecretStoreResult( error );
}
