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



#include "AnnounceId.h"
#include "SigningIdentity.h"

#include <limits>

AnnounceId::AnnounceId() = default;
AnnounceId::~AnnounceId() = default;
AnnounceId::AnnounceId( AnnounceId&& ) noexcept = default;
AnnounceId& AnnounceId::operator=( AnnounceId&& ) noexcept = default;

AnnounceId AnnounceId::fresh()
{
  AnnounceId announce_id;
  bool ok = false;
  auto key = std::make_unique<SigningIdentity>( SigningIdentity::fresh( &ok ) );
  if( !ok || !key->isValid() )
    return announce_id;
  announce_id.m_id = key->publicKey();
  announce_id.mp_key = std::move( key );
  return announce_id;
}

bool AnnounceId::isValid() const noexcept
{
  return mp_key != nullptr;
}

const QByteArray& AnnounceId::id() const noexcept
{
  return m_id;
}

const SigningIdentity& AnnounceId::signingIdentity() const noexcept
{
  return *mp_key;
}

quint64 AnnounceId::next() noexcept
{
  if( m_sequence < std::numeric_limits<quint64>::max() )
    ++m_sequence;
  return m_sequence;
}

quint64 AnnounceId::last() const noexcept
{
  return m_sequence;
}
