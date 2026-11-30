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

#include "StartAtLoginLaunchAgent.h"

#include "Log.h"

#import <Foundation/Foundation.h>
#import <ServiceManagement/ServiceManagement.h>

namespace
{

SMAppService* agentService()
{
  return [SMAppService agentServiceWithPlistName:@"net.beebeep.beebeep.login.plist"];
}

} // anonymous namespace

bool StartAtLoginLaunchAgent::isOn() const
{
  return agentService().status == SMAppServiceStatusEnabled; // awaiting approval in System Settings is not on
}

QString StartAtLoginLaunchAgent::registeredExecutable() const
{
  return QString();
}

bool StartAtLoginLaunchAgent::turnOn( const QString& )
{
  if( agentService().status == SMAppServiceStatusEnabled ) // turned on in System Settings meanwhile: registering again is refused
    return true;
  NSError* error = nil;
  if( [agentService() registerAndReturnError:&error] )
    return true;
  qCWarning( lcUi ) << "StartAtLoginLaunchAgent cannot register:" << qPrintable( QString::fromNSString( error.localizedDescription ) );
  return false;
}

bool StartAtLoginLaunchAgent::turnOff()
{
  NSError* error = nil;
  if( [agentService() unregisterAndReturnError:&error] || agentService().status == SMAppServiceStatusNotRegistered )
    return true;
  qCWarning( lcUi ) << "StartAtLoginLaunchAgent cannot unregister:" << qPrintable( QString::fromNSString( error.localizedDescription ) );
  return false;
}

bool StartAtLoginLaunchAgent::isHeldOffBySystem() const
{
  return agentService().status == SMAppServiceStatusRequiresApproval; // an application may not undo what the person turned off there
}

void StartAtLoginLaunchAgent::openSystemSettings()
{
  [SMAppService openSystemSettingsLoginItems];
}
