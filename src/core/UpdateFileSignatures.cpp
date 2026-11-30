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

#include "UpdateFileSignatures.h"

#include "Ed25519Utils.h"

namespace UpdateFileSignatures
{

UpdateFileSigner verify( const QByteArray& bytes, const QByteArray& signatures, const QByteArray& online_key, const QByteArray& offline_key )
{
  const qsizetype size = Ed25519Utils::c_signatureSize;
  if( signatures.isEmpty() || signatures.size() % size != 0 || signatures.size() / size > c_maxSignatures )
    return UpdateFileSigner::None;

  bool online = false;
  bool offline = false;
  for( qsizetype offset = 0; offset < signatures.size(); offset += size )
  {
    const QByteArray signature = signatures.mid( offset, size );
    online = online || Ed25519Utils::verify( online_key, bytes, signature );
    offline = offline || Ed25519Utils::verify( offline_key, bytes, signature );
  }
  if( online && offline )
    return UpdateFileSigner::Both;
  return online ? UpdateFileSigner::Online : offline ? UpdateFileSigner::Offline : UpdateFileSigner::None;
}

} // namespace UpdateFileSignatures
