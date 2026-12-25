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

#include "ProcessEnd.h"
#include "Log.h"
#include "ThreadsLeftRunning.h"

void ProcessEnd::finish( int exit_code, const std::optional<QStringList>& relaunch, const std::function<bool( const QString&, const QStringList& )>& start_detached,
                         const std::function<void( int )>& end_now )
{
  if( relaunch && !relaunch->isEmpty() && !start_detached( relaunch->first(), relaunch->mid( 1 ) ) )
    qCWarning( lcApp ) << "BeeBEEP could not start again -- open it again by hand";

  // **The one place a thread left running decides the end**: everything of ours is torn down and the run marker removed
  // (the quit was clean), but a thread still inside a device (BoundedThreadStop) must not meet the statics' destruction --
  // Qt Multimedia's and ours -- which can crash under it. The log flushes line by line, so nothing is lost.
  if( const int left_running = ThreadsLeftRunning::count(); left_running > 0 )
  {
    qCWarning( lcApp ) << "BeeBEEP:" << left_running << "thread(s) left running -- ending without the global teardown";
    end_now( exit_code );
  }
}
