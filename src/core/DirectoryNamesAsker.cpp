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
#include "DirectoryNamesAsker.h"
#include "BoundedThreadStop.h"
#include "Log.h"
#include "ThreadHandOff.h"
#include "ThreadsLeftRunning.h"

#include <QThread>

namespace
{
constexpr int c_stopMsecs = 50; // only for a thread that is ending already
}

DirectoryNamesAsker::DirectoryNamesAsker( std::function<DirectoryNames()> ask, QObject* parent )
 : QObject( parent ),
   mp_wayBack( std::make_shared<WayBack>() )
{
  mp_wayBack->receiver = this;
  mp_thread.reset( QThread::create( [ ask = std::move( ask ), way_back = mp_wayBack ]()
  {
    const DirectoryNames names = ask();
    const std::lock_guard<std::mutex> lock( way_back->mutex );
    if( DirectoryNamesAsker* receiver = way_back->receiver ) // an event posted to one destroyed later goes with it
      QMetaObject::invokeMethod( receiver, ThreadHandOff::wrap( [ receiver, names ]() { emit receiver->answered( names ); } ), Qt::QueuedConnection );
  } ) );
  mp_thread->setObjectName( QStringLiteral( "DirectoryNames" ) );
}

DirectoryNamesAsker::~DirectoryNamesAsker()
{
  {
    const std::lock_guard<std::mutex> lock( mp_wayBack->mutex );
    mp_wayBack->receiver = nullptr;
  }
  if( BoundedThreadStop::stopWithin( mp_thread, c_stopMsecs, lcApp(), "DirectoryNamesAsker" ) == BoundedThreadStop::Outcome::LeftRunning )
    ThreadsLeftRunning::note();
}

void DirectoryNamesAsker::start()
{
  mp_thread->start();
}
