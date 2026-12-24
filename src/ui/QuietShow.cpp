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

#include "QuietShow.h"

#include <QVariant>
#include <QWindow>

namespace
{
/** What Qt's platforms read of a window being shown, QWidget's Qt::WA_ShowWithoutActivating: a QWindow has no call of its own for it. */
const char* const c_showWithoutActivating = "_q_showWithoutActivating";
} // anonymous namespace

namespace QuietShow
{

void show( QWindow* window, Qt::WindowStates states )
{
  if( !window )
    return;
  const QVariant before = window->property( c_showWithoutActivating );
  window->setProperty( c_showWithoutActivating, true );
  window->setWindowStates( states );
  window->setVisible( true );
  window->setProperty( c_showWithoutActivating, before );
}

} // namespace QuietShow
