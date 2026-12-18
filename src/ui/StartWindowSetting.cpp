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
#include "StartWindowSetting.h"
#include "Log.h"

#include <QSettings>

namespace
{
constexpr auto c_startKey = "Window/Start";
constexpr auto c_normal = "normal";
} // anonymous namespace

StartWindowSetting::StartWindowSetting( QSettings& settings, std::optional<QString> rc_policy, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_rcPolicy( std::move( rc_policy ) )
{
  setObjectName( QStringLiteral( "StartWindowSetting" ) );
  const QString stored = settings.value( QLatin1String( c_startKey ) ).toString();
  m_start = isKnown( stored ) ? stored : QLatin1String( c_normal );
}

QString StartWindowSetting::start() const
{
  return m_rcPolicy.value_or( m_start );
}

bool StartWindowSetting::isLocked() const noexcept
{
  return m_rcPolicy.has_value();
}

void StartWindowSetting::setStart( const QString& start )
{
  if( isLocked() )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "refuses to change how the window starts: the administrator sets it";
    return;
  }
  if( !isKnown( start ) || start == m_start )
    return;

  m_start = start;
  m_settings.setValue( QLatin1String( c_startKey ), start );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the window starts" << start;
  emit startChanged();
}

bool StartWindowSetting::isKnown( const QString& word )
{
  return word == QLatin1String( c_normal ) || word == QLatin1String( "minimized" ) || word == QLatin1String( "tray" );
}
