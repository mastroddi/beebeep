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


#include "ProcessRunId.h"

#include <QRandomGenerator>

namespace ProcessRunId
{

const QByteArray& value()
{
  static const QByteArray run_id = []()
  {
    QByteArray bytes( c_size, Qt::Uninitialized );
    QRandomGenerator::system()->fillRange( reinterpret_cast<quint32*>( bytes.data() ), c_size / static_cast<int>( sizeof( quint32 ) ) );
    return bytes;
  }();
  return run_id;
}

} // namespace ProcessRunId
