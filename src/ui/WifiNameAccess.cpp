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

#include "WifiNameAccess.h"
#include "Log.h"

#include <QCoreApplication>
#include <QPermission>

#if defined( Q_OS_ANDROID )
#include <QJniObject>
#endif

namespace
{

//: The sentence before iOS's own question for the location: the iPhone gives the Wi-Fi's name only with it. Not shown yet: iOS reads the name once BeeBEEP has the Wi-Fi information entitlement.
//: The operating system's own words: use what that system shows in this language.
[[maybe_unused]] const char* const c_iosAskText = QT_TRANSLATE_NOOP( "WifiNameAccess", "To recognize this Wi-Fi next time, BeeBEEP needs to read its name: iOS asks for your location to allow it." );

/** @brief The precise location while BeeBEEP is in use: what Android asks before it gives the Wi-Fi's name. */
QLocationPermission preciseLocation()
{
  QLocationPermission permission;
  permission.setAccuracy( QLocationPermission::Precise );
  permission.setAvailability( QLocationPermission::WhenInUse );
  return permission;
}

bool approximateGrantedBySystem()
{
  QLocationPermission permission;
  permission.setAccuracy( QLocationPermission::Approximate );
  permission.setAvailability( QLocationPermission::WhenInUse );
  return qApp->checkPermission( permission ) == Qt::PermissionStatus::Granted;
}

bool locationOnBySystem()
{
#if defined( Q_OS_ANDROID )
  const QJniObject context = QNativeInterface::QAndroidApplication::context();
  const QJniObject manager = context.callObjectMethod( "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;",
                                                       QJniObject::fromString( QStringLiteral( "location" ) ).object<jstring>() );
  return manager.isValid() && manager.callMethod<jboolean>( "isLocationEnabled" );
#else
  return true;
#endif
}

void restartReaderBySystem()
{
#if defined( Q_OS_ANDROID )
  const QJniObject context = QNativeInterface::QAndroidApplication::context();
  QJniObject::callStaticMethod<void>( "net/beebeep/beebeep/BeeWifiName", "restart", "(Landroid/content/Context;)V", context.object() );
#endif
}

} // namespace

WifiNameAccess::WifiNameAccess( bool available, QObject* parent )
 : QObject( parent ),
   m_available( available ),
   m_gate( preciseLocation(), QStringLiteral( "precise location" ), this ),
   m_approximateGranted( &approximateGrantedBySystem ),
   m_locationOn( &locationOnBySystem ),
   m_openSettings( &SystemSettingsOpener::open ),
   m_restartReader( &restartReaderBySystem )
{
  setObjectName( QStringLiteral( "WifiNameAccess" ) );
  connect( &m_gate, &PermissionGate::denied, this, &WifiNameAccess::onAnswered );
  refresh();
}

void WifiNameAccess::setSystem( PermissionGate::StatusFunction status, PermissionGate::RequestFunction request, FactFunction approximate_granted,
                                FactFunction location_on, OpenSettingsFunction open_settings, RestartFunction restart_reader )
{
  m_gate.setSystem( std::move( status ), std::move( request ) );
  m_approximateGranted = std::move( approximate_granted );
  m_locationOn = std::move( location_on );
  m_openSettings = std::move( open_settings );
  m_restartReader = std::move( restart_reader );
  refresh();
}

QString WifiNameAccess::state() const
{
  return m_state;
}

QString WifiNameAccess::askText() const
{
  //: The operating system's own words: use what that system shows in this language.
  return tr( "To recognize this Wi-Fi next time, BeeBEEP needs to read its name: Android calls this the precise location permission." );
}

QString WifiNameAccess::notReadText( const QString& state ) const
{
  if( state == QLatin1String( "locationOff" ) )
    //: The operating system's own words: use what that system shows in this language.
    return tr( "Location is off: BeeBEEP cannot read this Wi-Fi's name, so it stays public. Turn Location on to recognize it." );
  if( state == QLatin1String( "approximate" ) )
    return tr( "Approximate location is not enough to read the Wi-Fi's name, so it stays public. Allow precise location to recognize it." );
  if( state == QLatin1String( "refused" ) || state == QLatin1String( "notAsked" ) )
    //: "Users" is the screen of people; "All" is its choice (a pill) that lists everyone found, not only the contacts.
    return tr( "This Wi-Fi stays public: BeeBEEP cannot recognize it. You can still see who is on it under Users \u2192 All, and invite them." );
  return QString();
}

void WifiNameAccess::noteNotRead( const QString& state )
{
  const QString text = notReadText( state );
  if( text == m_pendingNotice )
    return;
  m_pendingNotice = text;
  emit pendingNoticeChanged();
}

void WifiNameAccess::clearPendingNotice()
{
  if( m_pendingNotice.isEmpty() )
    return;
  m_pendingNotice.clear();
  emit pendingNoticeChanged();
}

void WifiNameAccess::request()
{
  if( !m_available )
    return;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "asks for the precise location, to read the Wi-Fi's name";
  m_gate.whenAllowed( [ this ]()
  {
    if( m_restartReader )
      m_restartReader(); // registered before the grant, the reader keeps the name hidden
    onAnswered();
  } );
}

bool WifiNameAccess::openSettings()
{
  const SystemSettingsOpener::Page page = m_state == QLatin1String( "locationOff" ) ? SystemSettingsOpener::Page::Location
                                                                                    : SystemSettingsOpener::Page::AppPermissions;
  return m_openSettings && m_openSettings( page );
}

void WifiNameAccess::refresh()
{
  QString state = QStringLiteral( "readable" );
  if( m_available )
  {
    switch( m_gate.status() )
    {
    case PermissionGate::Status::Granted:
      state = m_locationOn && !m_locationOn() ? QStringLiteral( "locationOff" ) : QStringLiteral( "readable" );
      break;
    case PermissionGate::Status::Denied:
      state = m_approximateGranted && m_approximateGranted() ? QStringLiteral( "approximate" ) : QStringLiteral( "refused" );
      break;
    case PermissionGate::Status::Undetermined:
      state = m_approximateGranted && m_approximateGranted() ? QStringLiteral( "approximate" ) : QStringLiteral( "notAsked" );
      break;
    }
  }
  if( state == m_state )
    return;
  m_state = state;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the Wi-Fi's name:" << qPrintable( m_state );
  emit stateChanged();
}

void WifiNameAccess::onAnswered()
{
  refresh();
  emit answered( m_state );
}
