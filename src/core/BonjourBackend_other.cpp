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

#include "BonjourBackend.h"

struct BonjourBackend::Private
{
};

BonjourBackend::BonjourBackend( QObject* parent )
  : QObject( parent )
  , mp( std::make_unique<Private>() )
{
  setObjectName( "BonjourBackend" );
}

BonjourBackend::~BonjourBackend() = default;

void BonjourBackend::setObserver( BonjourObserverInterface* )
{
}

bool BonjourBackend::registerService( const QString&, quint16, const QByteArray& )
{
  return false; // no backend on this platform yet -- see BonjourBackend.h
}

void BonjourBackend::unregisterService()
{
}

bool BonjourBackend::startBrowsing()
{
  return false;
}

void BonjourBackend::stopBrowsing()
{
}

void BonjourBackend::setPreferIPv6( bool )
{
}
