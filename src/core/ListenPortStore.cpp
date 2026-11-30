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

#include "ListenPortStore.h"
#include "NetworkDefaults.h"

#include <QSettings>

namespace
{
constexpr auto c_settingsKey = "Network/ListenPort";
}

namespace ListenPortStore
{

quint16 loadPreferred( QSettings& settings )
{
  const quint16 saved_port = static_cast<quint16>( settings.value( QLatin1String( c_settingsKey ), 0 ).toUInt() );
  return saved_port != 0 ? saved_port : NetworkDefaults::c_listenerPort;
}

void save( QSettings& settings, quint16 bound_port )
{
  settings.setValue( QLatin1String( c_settingsKey ), bound_port );
}

} // namespace ListenPortStore
