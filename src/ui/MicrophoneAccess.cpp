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


#include "MicrophoneAccess.h"
#include "Log.h"
#if defined( Q_OS_WIN )
#include "WindowsMicrophoneConsentReader.h"
#endif

#include <QCoreApplication>
#include <QDesktopServices>
#include <QPermissions>
#include <QUrl>

#if defined( Q_OS_WIN )
namespace
{
  /** @brief Windows' own page: Settings, Privacy & security, Microphone. */
  constexpr const char* c_windowsPrivacyPage = "ms-settings:privacy-microphone";
}
#endif

MicrophoneAccess::MicrophoneAccess( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "MicrophoneAccess" ) );
#if defined( Q_OS_WIN )
  m_consent = &WindowsMicrophoneConsentReader::read;
  m_openSettings = []() { return QDesktopServices::openUrl( QUrl( QString::fromLatin1( c_windowsPrivacyPage ) ) ); };
#else
  m_consent = []() { return WindowsMicrophoneConsent::Verdict::Allowed; };
#endif
}

void MicrophoneAccess::setSystem( ConsentFunction consent, OpenSettingsFunction open_settings )
{
  m_consent = std::move( consent );
  m_openSettings = std::move( open_settings );
}

WindowsMicrophoneConsent::Verdict MicrophoneAccess::consent() const
{
  return m_consent ? m_consent() : WindowsMicrophoneConsent::Verdict::Allowed;
}

PermissionGate::Status MicrophoneAccess::status() const
{
  if( consent() != WindowsMicrophoneConsent::Verdict::Allowed )
    return PermissionGate::Status::Denied;
  switch( qApp->checkPermission( QMicrophonePermission() ) )
  {
  case Qt::PermissionStatus::Granted:
    return PermissionGate::Status::Granted;
  case Qt::PermissionStatus::Denied:
    return PermissionGate::Status::Denied;
  case Qt::PermissionStatus::Undetermined:
    break;
  }
  return PermissionGate::Status::Undetermined;
}

void MicrophoneAccess::request( QObject* context, std::function<void( bool granted )> answered ) const
{
  if( consent() != WindowsMicrophoneConsent::Verdict::Allowed )
  {
    answered( false );
    return;
  }
  qApp->requestPermission( QMicrophonePermission(), context, [ answered = std::move( answered ) ]( const QPermission& result )
  {
    answered( result.status() == Qt::PermissionStatus::Granted );
  } );
}

QString MicrophoneAccess::deniedText() const
{
  return deniedLine( consent() );
}

bool MicrophoneAccess::canOpenSettings() const
{
  return m_openSettings && consent() == WindowsMicrophoneConsent::Verdict::OffInSettings;
}

QString MicrophoneAccess::settingsActionText() const
{
  //: The button beside the line that says the microphone is off: it opens the system's settings page where it is turned on.
  return tr( "Open settings" );
}

void MicrophoneAccess::openSettings()
{
  if( !m_openSettings || !m_openSettings() )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not open the system's settings for the microphone";
}

QString MicrophoneAccess::deniedLine( WindowsMicrophoneConsent::Verdict verdict )
{
  if( verdict == WindowsMicrophoneConsent::Verdict::OffByPolicy )
    return tr( "An administrator has turned the microphone off on this computer: only they can turn it on" );
#if defined( Q_OS_MACOS )
  //: The operating system's own words: use what that system shows in this language.
  return tr( "BeeBEEP may not use the microphone: allow it in System Settings, Privacy & Security, Microphone" );
#elif defined( Q_OS_WIN )
  //: The operating system's own words: use what that system shows in this language.
  return tr( "Windows is not letting BeeBEEP use the microphone: turn it on in Settings, Privacy & security, Microphone" );
#else
  //: The operating system's own words: use what that system shows in this language.
  return tr( "BeeBEEP may not use the microphone: allow it in the system's settings" );
#endif
}
