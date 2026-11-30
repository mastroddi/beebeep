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

#include "CrashPlatformFacts.h"
#include "Log.h"
#include "WindowsFaultEvent.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QList>

#include <memory>
#include <type_traits>

#include <windows.h>
#include <winevt.h>

namespace
{

constexpr DWORD c_maxEventsRead = 32;      // the newest ones since the run started: more would be another program's bad day
constexpr DWORD c_readTimeoutMsecs = 2000; // the log answers at a start: a stuck service costs this, never the start

struct EventHandleCloser
{
  void operator()( EVT_HANDLE handle ) const noexcept { EvtClose( handle ); }
};
using EventHandle = std::unique_ptr<std::remove_pointer_t<EVT_HANDLE>, EventHandleCloser>;

/** @brief One event as XML; empty when it could not be rendered. */
[[nodiscard]] QString renderedXml( EVT_HANDLE event )
{
  DWORD bytes_used = 0;
  DWORD properties = 0;
  EvtRender( nullptr, event, EvtRenderEventXml, 0, nullptr, &bytes_used, &properties );
  if( GetLastError() != ERROR_INSUFFICIENT_BUFFER )
    return QString();
  QByteArray buffer( static_cast<qsizetype>( bytes_used ), Qt::Uninitialized );
  if( !EvtRender( nullptr, event, EvtRenderEventXml, bytes_used, buffer.data(), &bytes_used, &properties ) )
    return QString();
  return QString::fromWCharArray( reinterpret_cast<const wchar_t*>( buffer.constData() ) );
}

} // namespace

QJsonObject CrashPlatformFacts::since( const QDateTime& started_at )
{
  if( !started_at.isValid() )
    return QJsonObject();

  const QString query = QStringLiteral( "*[System[Provider[@Name='Application Error'] and (EventID=1000) and TimeCreated[@SystemTime>='%1']]]" )
                          .arg( started_at.toUTC().toString( QStringLiteral( "yyyy-MM-ddTHH:mm:ss.zzz'Z'" ) ) );
  const EventHandle results( EvtQuery( nullptr, L"Application", reinterpret_cast<LPCWSTR>( query.utf16() ), EvtQueryChannelPath | EvtQueryReverseDirection ) );
  if( !results )
  {
    qCWarning( lcApp ) << "CrashPlatformFacts : the Application log cannot be read, error" << GetLastError();
    return QJsonObject();
  }

  QList<WindowsFaultEvent> events;
  for( DWORD count = 0; count < c_maxEventsRead; ++count )
  {
    EVT_HANDLE raw_event = nullptr;
    DWORD returned = 0;
    if( !EvtNext( results.get(), 1, &raw_event, c_readTimeoutMsecs, 0, &returned ) )
      break; // ERROR_NO_MORE_ITEMS, or the timeout: what was read stands
    const EventHandle event( raw_event );
    if( const std::optional<WindowsFaultEvent> read = WindowsFaultEvent::fromXml( renderedXml( event.get() ) ) )
      events.append( *read );
  }

  const QString program_name = QFileInfo( QCoreApplication::applicationFilePath() ).fileName();
  const std::optional<WindowsFaultEvent> own = WindowsFaultEvent::matching( events, program_name, started_at );
  qCDebug( lcApp ) << "CrashPlatformFacts :" << events.size() << "fault events since the run started, its own" << ( own ? "found" : "not found" );
  return own ? own->toJson() : QJsonObject();
}
