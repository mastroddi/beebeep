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


#include "WindowsMicrophoneConsentReader.h"

#include <QSettings>

namespace
{
  constexpr const char* c_consentStoreKey = "Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\microphone";
  constexpr const char* c_policyKey = "HKEY_LOCAL_MACHINE\\SOFTWARE\\Policies\\Microsoft\\Windows\\AppPrivacy";

  /** @brief A value of a registry key, empty when the key or the value is absent. */
  [[nodiscard]] QVariant valueOf( const QString& key, const QString& name )
  {
    const QSettings registry( key, QSettings::Registry64Format );
    return registry.value( name );
  }
}

WindowsMicrophoneConsent::Verdict WindowsMicrophoneConsentReader::read()
{
  const QString consent_store = QString::fromLatin1( c_consentStoreKey );
  const QString value = QStringLiteral( "Value" );
  const QString device = valueOf( QStringLiteral( "HKEY_LOCAL_MACHINE\\" ) + consent_store, value ).toString();
  const QString apps = valueOf( QStringLiteral( "HKEY_CURRENT_USER\\" ) + consent_store, value ).toString();
  const QString desktop_apps = valueOf( QStringLiteral( "HKEY_CURRENT_USER\\" ) + consent_store + QStringLiteral( "\\NonPackaged" ), value ).toString();
  const int policy = valueOf( QString::fromLatin1( c_policyKey ), QStringLiteral( "LetAppsAccessMicrophone" ) ).toInt();
  return WindowsMicrophoneConsent::judge( device, apps, desktop_apps, policy );
}
