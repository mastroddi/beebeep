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

#include "AnnouncerKey.h"

#include <QCryptographicHash>

namespace
{
#if !defined( QT_NO_DEBUG )
// The test announcer's seed: public, so a Debug build's only.
constexpr char c_debugTestAnnouncerSeedText[] = "beebeep-debug-test-announcer-v1";
#endif
} // anonymous namespace

namespace AnnouncerKey
{
QByteArray publicKey()
{
#if defined( QT_NO_DEBUG )
  return QByteArray(); // the real key is compiled in here once it is made
#else
  return debugTestAnnouncer().publicKey();
#endif
}

#if !defined( QT_NO_DEBUG )
SigningIdentity debugTestAnnouncer()
{
  const QByteArray seed = QCryptographicHash::hash( QByteArray( c_debugTestAnnouncerSeedText ), QCryptographicHash::Sha256 );
  return SigningIdentity::fromSeed( seed );
}
#endif
} // namespace AnnouncerKey
