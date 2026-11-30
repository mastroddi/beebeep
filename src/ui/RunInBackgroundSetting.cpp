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

#include "RunInBackgroundSetting.h"
#include "Log.h"

#include <QSettings>

namespace
{
  const char* const c_settingsKey = "Android/RunInBackground";
  constexpr bool c_defaultEnabled = true;
}

RunInBackgroundSetting::RunInBackgroundSetting( QSettings& settings, bool available, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_available( available ),
   m_enabled( settings.value( QLatin1String( c_settingsKey ), c_defaultEnabled ).toBool() )
{
  setObjectName( QStringLiteral( "RunInBackgroundSetting" ) );
}

bool RunInBackgroundSetting::isAvailable() const noexcept
{
  return m_available;
}

bool RunInBackgroundSetting::isEnabled() const noexcept
{
  return m_enabled;
}

void RunInBackgroundSetting::setEnabled( bool enabled )
{
  if( m_enabled == enabled )
    return;
  m_enabled = enabled;
  m_settings.setValue( QLatin1String( c_settingsKey ), m_enabled );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "run in the background:" << m_enabled;
  emit enabledChanged();
}
