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

#include "HelloPayload.h"

HelloIntent localIntent( EncryptionPolicy encryption_policy, CompressionPolicy compression_policy, quint16 listen_port )
{
  HelloIntent intent;
  intent.wantEncryption = encryption_policy != EncryptionPolicy::Forbidden;
  intent.requireEncryption = encryption_policy == EncryptionPolicy::Required;
  intent.wantCompression = compression_policy != CompressionPolicy::Forbidden;
  intent.requireCompression = compression_policy == CompressionPolicy::Required;
  intent.listenPort = listen_port;
  return intent;
}

bool negotiatePolicyAxis( bool local_forbidden, bool local_required,
                          bool peer_wants, bool peer_requires,
                          bool& effective_value )
{
  if( local_required && !peer_wants )
    return false;

  if( local_forbidden && peer_requires )
    return false;

  effective_value = !local_forbidden && peer_wants;
  return true;
}
