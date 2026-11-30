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


#include "WindowsMicrophoneConsent.h"

namespace
{
  /** @brief Whether a switch's value refuses: only "Deny" does, whatever its case. */
  [[nodiscard]] bool refuses( const QString& value )
  {
    return value.compare( QLatin1String( "Deny" ), Qt::CaseInsensitive ) == 0;
  }
}

WindowsMicrophoneConsent::Verdict WindowsMicrophoneConsent::judge( const QString& device, const QString& apps, const QString& desktop_apps, int policy )
{
  if( policy == c_policyForceDeny )
    return Verdict::OffByPolicy;
  if( policy == c_policyForceAllow )
    return Verdict::Allowed;
  if( refuses( device ) || refuses( apps ) || refuses( desktop_apps ) )
    return Verdict::OffInSettings;
  return Verdict::Allowed;
}
