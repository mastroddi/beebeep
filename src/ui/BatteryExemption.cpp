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


#include "BatteryExemption.h"
#include "Log.h"
#include "SystemSettingsOpener.h"

#include <QSettings>

#if defined( Q_OS_ANDROID )
#include <QCoreApplication>
#include <QJniObject>
#endif

namespace
{
const char* const c_askedKey = "Android/BatteryExemptionAsked";

#if defined( Q_OS_ANDROID )
/** One of the context's system services by its name ("power", "activity"). */
QJniObject systemService( const char* name )
{
  const QJniObject context = QNativeInterface::QAndroidApplication::context();
  return context.callObjectMethod( "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;",
                                   QJniObject::fromString( QString::fromLatin1( name ) ).object<jstring>() );
}

BatteryExemption::State androidBatteryState()
{
  const QJniObject activity_manager = systemService( "activity" );
  if( activity_manager.isValid() && activity_manager.callMethod<jboolean>( "isBackgroundRestricted", "()Z" ) )
    return BatteryExemption::State::Restricted;
  const QJniObject power_manager = systemService( "power" );
  const QJniObject context = QNativeInterface::QAndroidApplication::context();
  const QJniObject package_name = context.callObjectMethod( "getPackageName", "()Ljava/lang/String;" );
  if( power_manager.isValid()
      && power_manager.callMethod<jboolean>( "isIgnoringBatteryOptimizations", "(Ljava/lang/String;)Z", package_name.object<jstring>() ) )
    return BatteryExemption::State::Exempt;
  return BatteryExemption::State::Optimized;
}
#endif
} // anonymous namespace

BatteryExemption::BatteryExemption( QSettings& settings, bool available, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_available( available ),
   m_asked( settings.value( QLatin1String( c_askedKey ), false ).toBool() ),
#if defined( Q_OS_ANDROID )
   m_readState( &androidBatteryState ),
#else
   m_readState( []() { return State::Exempt; } ),
#endif
   m_request( []() { return SystemSettingsOpener::open( SystemSettingsOpener::Page::BatteryExemption ); } ),
   m_openSettings( []() { return SystemSettingsOpener::open( SystemSettingsOpener::Page::AppPermissions ); } )
{
  setObjectName( QStringLiteral( "BatteryExemption" ) );
  refresh();
}

void BatteryExemption::setSystem( StateFunction state, RequestFunction request, OpenSettingsFunction open_settings )
{
  m_readState = std::move( state );
  m_request = std::move( request );
  m_openSettings = std::move( open_settings );
  refresh();
}

bool BatteryExemption::isAvailable() const noexcept
{
  return m_available;
}

BatteryExemption::State BatteryExemption::state() const noexcept
{
  return m_state;
}

bool BatteryExemption::isExempt() const noexcept
{
  return m_state == State::Exempt;
}

bool BatteryExemption::isRestricted() const noexcept
{
  return m_state == State::Restricted;
}

bool BatteryExemption::isAskPending() const noexcept
{
  return m_askPending;
}

void BatteryExemption::askOnce()
{
  if( !m_available || m_asked )
    return;
  refresh();
  if( m_state != State::Optimized ) // exempt already, or Restricted: only the system's page undoes that
    return;
  m_asked = true;
  m_settings.setValue( QLatin1String( c_askedKey ), true ); // before the sentence: a restart in the middle of it never asks again
  qCDebug( lcUi ) << qPrintable( objectName() ) << "asks once to let BeeBEEP run in the background";
  setAskPending( true );
}

void BatteryExemption::refresh()
{
  const State state = m_available ? m_readState() : State::Exempt;
  if( state == m_state )
    return;
  m_state = state;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "battery use"
                  << ( state == State::Exempt ? "unrestricted" : state == State::Restricted ? "restricted" : "optimized" );
  emit stateChanged();
}

void BatteryExemption::request()
{
  if( !m_available )
    return;
  setAskPending( false );
  if( !m_asked )
  {
    m_asked = true; // the page's button before the sentence: asked all the same
    m_settings.setValue( QLatin1String( c_askedKey ), true );
  }
  if( m_request() )
    return;
  qCWarning( lcUi ) << qPrintable( objectName() ) << "the system's question is missing: opening BeeBEEP's page instead";
  openSettings();
}

void BatteryExemption::dismiss()
{
  if( m_askPending )
    qCDebug( lcUi ) << qPrintable( objectName() ) << "not now: never asked again by BeeBEEP itself";
  setAskPending( false );
}

void BatteryExemption::openSettings()
{
  if( !m_openSettings() )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not open BeeBEEP's page in the system's settings";
}

void BatteryExemption::setAskPending( bool pending )
{
  if( pending == m_askPending )
    return;
  m_askPending = pending;
  emit askPendingChanged();
}
