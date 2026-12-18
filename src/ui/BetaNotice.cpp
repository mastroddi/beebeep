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

#include "BetaNotice.h"

#include "Log.h"
#include "SmartUpdateNotice.h"

#include <QSettings>

namespace
{
constexpr auto c_hiddenForSettingsKey = "Updates/BetaNoticeHiddenFor";
}

BetaNotice::BetaNotice( QSettings& settings, const QString& own_version, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_release( SmartUpdateNotice::isBeta( own_version ) ? SmartUpdateNotice::releaseOf( own_version ) : QString() )
{
  setObjectName( QStringLiteral( "BetaNotice" ) );
  if( m_release.isEmpty() )
    return;
  const QString hidden_for = m_settings.value( QLatin1String( c_hiddenForSettingsKey ) ).toString();
  m_due = hidden_for != m_release;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "a beta version:" << own_version << ( m_due ? "-- the notice is shown" : "-- the notice is hidden for it" );
}

QString BetaNotice::text() const
{
  //: The notice at start of a beta or development version.
  return tr( "This is a beta version. Always update to the latest version available, to avoid compatibility problems." );
}

void BetaNotice::close( bool dont_show_again )
{
  if( dont_show_again && !m_release.isEmpty() )
  {
    m_settings.setValue( QLatin1String( c_hiddenForSettingsKey ), m_release );
    qCDebug( lcUi ) << qPrintable( objectName() ) << "the notice is hidden for" << m_release;
  }
  if( !m_due )
    return;
  m_due = false;
  emit dueChanged();
}
