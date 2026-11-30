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


#include "Core.h"
#include "HandedFutureWatcher.h"
#include "Log.h"
#include "SetAside.h"
#include "ThreadHandOff.h"

#include <QSettings>
#include <QtConcurrent>

namespace
{

/** Two lists of entries are the same when they name the same folders, at the same sizes. */
[[nodiscard]] bool sameEntries( const QList<SetAsideEntry>& a, const QList<SetAsideEntry>& b )
{
  return std::equal( a.cbegin(), a.cend(), b.cbegin(), b.cend(),
                     []( const SetAsideEntry& x, const SetAsideEntry& y ) { return x.name == y.name && x.bytes == y.bytes; } );
}

} // anonymous namespace

void Core::refreshSetAsideEntries()
{
  if( !mp_settings )
    return;
  auto* watcher = new HandedFutureWatcher<QList<SetAsideEntry>>( this );
  connect( watcher, &QFutureWatcher<QList<SetAsideEntry>>::finished, this, [ this, watcher ]()
  {
    watcher->handed().acquire();
    const QList<SetAsideEntry> entries = watcher->result();
    watcher->deleteLater();
    if( sameEntries( entries, m_setAsideEntries ) )
      return;
    m_setAsideEntries = entries;
    emit setAsideEntriesChanged();
  } );
  using Promise = QPromise<QList<SetAsideEntry>>;
  watcher->setFuture( QtConcurrent::run( ThreadHandOff::wrapTask<Promise>( [ handed = watcher->handed(), folder = dataFolderPath() ]( Promise& promise )
  {
    promise.addResult( SetAside::entries( folder ) );
    handed.release();
  } ) ) );
}

const QList<SetAsideEntry>& Core::setAsideEntries() const noexcept
{
  return m_setAsideEntries;
}

void Core::deleteSetAside( const QString& entry_name )
{
  if( !mp_settings )
    return;
  auto* watcher = new HandedFutureWatcher<bool>( this );
  connect( watcher, &QFutureWatcher<bool>::finished, this, [ this, watcher, entry_name ]()
  {
    watcher->handed().acquire();
    if( !watcher->result() )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "the set-aside entry" << qPrintable( entry_name ) << "was not deleted";
    watcher->deleteLater();
    refreshSetAsideEntries();
  } );
  using Promise = QPromise<bool>;
  watcher->setFuture( QtConcurrent::run( ThreadHandOff::wrapTask<Promise>( [ handed = watcher->handed(), folder = dataFolderPath(), entry_name ]( Promise& promise )
  {
    promise.addResult( SetAside::remove( folder, entry_name ) );
    handed.release();
  } ) ) );
}
