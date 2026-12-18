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

#include "StartAtLogin.h"

#include "Log.h"
#include "SmartStartWindow.h"

#include <QCoreApplication>
#include <QFile>
#include <QGuiApplication>

namespace
{

constexpr auto c_lastStartedBuildKey = "Window/LastStartedBuild";

} // anonymous namespace

StartAtLogin::StartAtLogin( std::unique_ptr<StartAtLoginStoreInterface> store, const QString& executable, bool default_on, const StartFacts& start_facts, QObject* parent )
  : QObject( parent )
  , mp_store( std::move( store ) )
  , m_executable( executable )
  , m_isDefaultOn( default_on )
  , m_startFacts( start_facts )
{
  setObjectName( "StartAtLogin" );
  // The entry is changed in the system's own settings, with this application behind them: coming back is the moment to ask again.
  if( qGuiApp )
    connect( qGuiApp, &QGuiApplication::applicationStateChanged, this, [ this ]( Qt::ApplicationState state ) { if( state == Qt::ApplicationActive ) emit onChanged(); } );
}

QString StartAtLogin::currentExecutable()
{
  const QString app_image = qEnvironmentVariable( "APPIMAGE" );
  return app_image.isEmpty() ? QCoreApplication::applicationFilePath() : app_image;
}

bool StartAtLogin::defaultOn( std::optional<bool> administrator, bool portable ) noexcept
{
  return administrator.value_or( !portable );
}

bool StartAtLogin::noteStartOfBuild( QSettings& settings, const QString& build )
{
  const bool is_new = settings.value( QLatin1String( c_lastStartedBuildKey ) ).toString() != build;
  if( is_new )
    settings.setValue( QLatin1String( c_lastStartedBuildKey ), build );
  return is_new;
}

bool StartAtLogin::isAvailable() const noexcept
{
  return mp_store != nullptr;
}

bool StartAtLogin::isDefaultOn() const noexcept
{
  return m_isDefaultOn;
}

bool StartAtLogin::isOn() const
{
  return mp_store && mp_store->isOn() && namesAProgramThatIsThere();
}

bool StartAtLogin::namesAProgramThatIsThere() const
{
  const QString registered = mp_store->registeredExecutable();
  return registered.isEmpty() || registered == m_executable || QFile::exists( registered );
}

bool StartAtLogin::isHeldOffBySystem() const
{
  return mp_store && mp_store->isHeldOffBySystem();
}

void StartAtLogin::openSystemSettings()
{
  if( mp_store )
    mp_store->openSystemSettings();
}

void StartAtLogin::setOn( bool on )
{
  if( !mp_store )
    return;
  const bool done = on ? mp_store->turnOn( m_executable ) : mp_store->turnOff();
  if( !done )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "the system's login entry could not be" << ( on ? "written" : "removed" );
  emit onChanged(); // a failure too: the switch the person moved goes back to what the system says
}

bool StartAtLogin::isStartKnown() const noexcept
{
  return m_startFacts.startKnown;
}

void StartAtLogin::learnStart( bool started_at_login )
{
  if( m_startFacts.startKnown )
    return;
  m_startFacts.startedAtLogin = started_at_login;
  m_startFacts.startKnown = true;
  emit startKnownChanged();
}

QString StartAtLogin::windowAtStart( bool tray_available, bool needs_the_person, const QString& chosen_start ) const
{
  const SmartStartWindow::Chosen chosen = chosen_start == QLatin1String( "minimized" ) ? SmartStartWindow::Chosen::Minimized
                                          : chosen_start == QLatin1String( "tray" ) ? SmartStartWindow::Chosen::Tray
                                                                                     : SmartStartWindow::Chosen::Normal;
  const SmartStartWindow::Way way = SmartStartWindow::choose( { .startedAtLogin = m_startFacts.startedAtLogin, .trayAvailable = tray_available,
                                                                .firstStartOfThisBuild = m_startFacts.firstStartOfThisBuild, .needsThePerson = needs_the_person,
                                                                .chosen = chosen } );
  if( m_startFacts.startedAtLogin || chosen != SmartStartWindow::Chosen::Normal )
    qCDebug( lcUi ) << qPrintable( objectName() ) << "starts -- at login" << m_startFacts.startedAtLogin << "chosen" << chosen_start << "tray" << tray_available
                    << "new build" << m_startFacts.firstStartOfThisBuild << "needs the person" << needs_the_person;
  switch( way )
  {
  case SmartStartWindow::Way::Hidden:
    return QStringLiteral( "hidden" );
  case SmartStartWindow::Way::Minimized:
    return QStringLiteral( "minimized" );
  case SmartStartWindow::Way::Open:
    break;
  }
  return QStringLiteral( "open" );
}

void StartAtLogin::followMovedExecutable()
{
  if( !mp_store || !mp_store->isOn() )
    return;
  if( namesAProgramThatIsThere() )
    return; // **Deliberately only a path that is gone**: a second copy run by hand must not take the entry from the one installed
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the executable has moved -- the login entry now names" << qPrintable( m_executable );
  if( !mp_store->turnOn( m_executable ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "the login entry could not follow the executable";
}
