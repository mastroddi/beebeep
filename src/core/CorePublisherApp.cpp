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

#include "CorePublisher.h"
#include "Core.h"
#include "CoreServices.h"
#include "CoreStateApp.h"

void CorePublisher::rebuildApp( CoreState& state ) const
{
  state.m_app = CoreStateApp::fromCore( m_core, mp_services ? mp_services->consoleServer() : nullptr,
                                        mp_chatArchiveService );
}

void CorePublisher::setServices( CoreServices* p_services ) noexcept
{
  mp_services = p_services;
}

void CorePublisher::setServiceHost( ServiceHost* p_service_host ) noexcept
{
  mp_serviceHost = p_service_host;
}

void CorePublisher::setChatArchiveService( ChatArchiveService* p_chat_archive_service ) noexcept
{
  mp_chatArchiveService = p_chat_archive_service;
}
