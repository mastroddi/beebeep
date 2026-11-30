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


#include "MiniAppAppearance.h"

void MiniAppAppearance::setLocale( const QString& locale )
{
  const std::lock_guard<std::mutex> lock( m_mutex );
  m_locale = locale.isEmpty() ? QStringLiteral( "en" ) : locale;
}

void MiniAppAppearance::setColorScheme( bool dark )
{
  const std::lock_guard<std::mutex> lock( m_mutex );
  m_dark = dark;
}

QJsonObject MiniAppAppearance::toJson() const
{
  const std::lock_guard<std::mutex> lock( m_mutex );
  return QJsonObject{ { "locale", m_locale }, { "colorScheme", m_dark ? QStringLiteral( "dark" ) : QStringLiteral( "light" ) } };
}
