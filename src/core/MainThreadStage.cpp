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

#include "MainThreadStage.h"

#include <atomic>

namespace
{

std::atomic<const char*> g_currentStage{ nullptr };

} // anonymous namespace

MainThreadStage::MainThreadStage( const char* name ) noexcept
  : mp_previous( g_currentStage.exchange( name ) )
{
}

MainThreadStage::~MainThreadStage()
{
  g_currentStage.store( mp_previous );
}

const char* MainThreadStage::current() noexcept
{
  return g_currentStage.load();
}

const char* MainThreadStage::currentForLog() noexcept
{
  const char* stage = current();
  return stage != nullptr ? stage : "no named stage";
}
