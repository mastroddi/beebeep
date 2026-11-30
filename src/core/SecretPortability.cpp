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

#include "SecretPortability.h"
#include "SecretBytes.h"

#include <QStringList>

namespace
{

/** Keys named exactly. */
const QStringList c_exactKeys = { QStringLiteral( "Network/Password" ), QStringLiteral( "Network/PasswordKeyV2" ) };
/** Groups whose last part is an identity's uuid. */
const QStringList c_perIdentityGroups = { QStringLiteral( "Database/EncryptionPassword/" ), QStringLiteral( "Identity/E2EPrivateKey/" ),
                                          QStringLiteral( "Identity/E2EPublicKey/" ) };

} // anonymous namespace

bool SecretPortability::travels( const QString& key )
{
  if( c_exactKeys.contains( key ) )
    return true;
  for( const QString& group : c_perIdentityGroups )
  {
    if( key.size() > group.size() && key.startsWith( group ) && !key.mid( group.size() ).contains( QLatin1Char( '/' ) ) )
      return true;
  }
  return false;
}

int SecretPortability::keepTravelling( QMap<QString, QByteArray>& entries )
{
  int left_out = 0;
  for( auto it = entries.begin(); it != entries.end(); )
  {
    if( travels( it.key() ) )
    {
      ++it;
      continue;
    }
    SecretBytes::wipe( it.value() );
    it = entries.erase( it );
    ++left_out;
  }
  return left_out;
}
