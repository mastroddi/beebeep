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

#include "StartAtLoginMainApp.h"

#include "Log.h"

#import <Foundation/Foundation.h>
#import <Security/Security.h>
#import <ServiceManagement/ServiceManagement.h>

namespace
{

/**
 * Developer ID (the Developer ID intermediate, a Developer ID Application leaf) or
 * the Mac App Store (Apple's own Mac application signing leaf).
 */
constexpr auto c_releaseRequirement =
  "(anchor apple generic and certificate 1[field.1.2.840.113635.100.6.2.6] exists"
  " and certificate leaf[field.1.2.840.113635.100.6.1.13] exists)"
  " or (anchor apple generic and certificate leaf[field.1.2.840.113635.100.6.1.9] exists)";

/** The launch agent earlier builds registered; its property list stays in the bundle. */
SMAppService* earlierAgentService()
{
  return [SMAppService agentServiceWithPlistName:@"net.beebeep.beebeep.login.plist"];
}

SMAppService* loginItemService()
{
  return [SMAppService mainAppService];
}

StartAtLoginMainApp::AgentState agentState( SMAppServiceStatus status )
{
  switch( status )
  {
  case SMAppServiceStatusEnabled:
    return StartAtLoginMainApp::AgentState::Enabled;
  case SMAppServiceStatusRequiresApproval:
    return StartAtLoginMainApp::AgentState::RequiresApproval;
  case SMAppServiceStatusNotFound:
    return StartAtLoginMainApp::AgentState::NotFound;
  case SMAppServiceStatusNotRegistered:
    break;
  }
  return StartAtLoginMainApp::AgentState::NotRegistered;
}

} // anonymous namespace

std::unique_ptr<StartAtLoginStoreInterface> StartAtLoginMainApp::create()
{
  if( !isSignedForRelease() )
  {
    qCWarning( lcUi ) << "StartAtLoginMainApp not offered: this build is not signed Developer ID or Mac App Store,"
                      << "and its registration would leave a record a released build fails at every login";
    return nullptr;
  }
  moveLaunchAgent();
  return std::make_unique<StartAtLoginMainApp>();
}

bool StartAtLoginMainApp::isSignedForRelease()
{
  SecCodeRef self_code = nullptr;
  if( SecCodeCopySelf( kSecCSDefaultFlags, &self_code ) != errSecSuccess || !self_code )
    return false;
  SecRequirementRef requirement = nullptr;
  const OSStatus made = SecRequirementCreateWithString( (__bridge CFStringRef)[NSString stringWithUTF8String:c_releaseRequirement], kSecCSDefaultFlags, &requirement );
  bool satisfied = false;
  if( made == errSecSuccess && requirement )
  {
    satisfied = SecCodeCheckValidity( self_code, kSecCSDefaultFlags, requirement ) == errSecSuccess;
    CFRelease( requirement );
  }
  else
  {
    qCWarning( lcUi ) << "StartAtLoginMainApp cannot read its own signing requirement:" << made;
  }
  CFRelease( self_code );
  return satisfied;
}

StartAtLoginMainApp::AgentMove StartAtLoginMainApp::agentMoveFor( AgentState agent_state ) noexcept
{
  switch( agent_state )
  {
  case AgentState::Enabled:
    return AgentMove::UnregisterAndTurnOn;
  case AgentState::RequiresApproval:
    return AgentMove::UnregisterOnly; // the person turned it off in System Settings: it stays off
  case AgentState::NotRegistered:
  case AgentState::NotFound:
    break;
  }
  return AgentMove::Nothing;
}

void StartAtLoginMainApp::moveLaunchAgent()
{
  const AgentMove move = agentMoveFor( agentState( earlierAgentService().status ) );
  if( move == AgentMove::Nothing )
    return;
  NSError* error = nil;
  if( ![earlierAgentService() unregisterAndReturnError:&error] )
  {
    qCWarning( lcUi ) << "StartAtLoginMainApp cannot remove the earlier launch agent:" << qPrintable( QString::fromNSString( error.localizedDescription ) );
    return; // left as it was: the next start tries again
  }
  if( move == AgentMove::UnregisterOnly )
  {
    qCInfo( lcUi ) << "StartAtLoginMainApp removed the earlier launch agent, held off in System Settings: start at login stays off";
    return;
  }
  error = nil;
  if( [loginItemService() registerAndReturnError:&error] )
    qCInfo( lcUi ) << "StartAtLoginMainApp moved start at login from the earlier launch agent to the login item";
  else
    qCWarning( lcUi ) << "StartAtLoginMainApp removed the earlier launch agent but cannot turn the login item on:"
                      << qPrintable( QString::fromNSString( error.localizedDescription ) );
}

bool StartAtLoginMainApp::isOn() const
{
  return loginItemService().status == SMAppServiceStatusEnabled; // awaiting approval in System Settings is not on
}

QString StartAtLoginMainApp::registeredExecutable() const
{
  return QString();
}

bool StartAtLoginMainApp::turnOn( const QString& )
{
  if( loginItemService().status == SMAppServiceStatusEnabled ) // turned on in System Settings meanwhile: registering again is refused
    return true;
  NSError* error = nil;
  if( [loginItemService() registerAndReturnError:&error] )
    return true;
  qCWarning( lcUi ) << "StartAtLoginMainApp cannot register:" << qPrintable( QString::fromNSString( error.localizedDescription ) );
  return false;
}

bool StartAtLoginMainApp::turnOff()
{
  NSError* error = nil;
  if( [loginItemService() unregisterAndReturnError:&error] || loginItemService().status == SMAppServiceStatusNotRegistered )
    return true;
  qCWarning( lcUi ) << "StartAtLoginMainApp cannot unregister:" << qPrintable( QString::fromNSString( error.localizedDescription ) );
  return false;
}

bool StartAtLoginMainApp::isHeldOffBySystem() const
{
  return loginItemService().status == SMAppServiceStatusRequiresApproval; // an application may not undo what the person turned off there
}

void StartAtLoginMainApp::openSystemSettings()
{
  [SMAppService openSystemSettingsLoginItems];
}
