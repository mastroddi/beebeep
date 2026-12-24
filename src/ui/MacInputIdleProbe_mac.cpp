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

#include "MacInputIdleProbe.h"
#include "Log.h"

#include <ApplicationServices/ApplicationServices.h>

#include <algorithm>
#include <chrono>

namespace
{
const CFStringRef c_lockedNotification = CFSTR( "com.apple.screenIsLocked" );
const CFStringRef c_unlockedNotification = CFSTR( "com.apple.screenIsUnlocked" );
const CFStringRef c_lockedKey = CFSTR( "CGSSessionScreenIsLocked" ); ///< In the session's dictionary only while it is locked.
constexpr double c_mostSeconds = 365.0 * 24 * 60 * 60; ///< The most believed of the system's answer: it converts to milliseconds without overflow.

void onLockNotification( CFNotificationCenterRef, void* observer, CFNotificationName name, const void*, CFDictionaryRef )
{
  static_cast<MacInputIdleProbe*>( observer )->setScreenLocked( CFEqual( name, c_lockedNotification ) );
}

bool isScreenLockedNow()
{
  const CFDictionaryRef session = CGSessionCopyCurrentDictionary();
  if( !session )
    return false;
  const void* value = CFDictionaryGetValue( session, c_lockedKey );
  const bool is_locked = value && CFGetTypeID( value ) == CFBooleanGetTypeID() && CFBooleanGetValue( static_cast<CFBooleanRef>( value ) );
  CFRelease( session );
  return is_locked;
}
} // anonymous namespace

MacInputIdleProbe::MacInputIdleProbe( QObject* parent )
 : MacInputIdleProbe( true, parent )
{
}

MacInputIdleProbe::MacInputIdleProbe( bool ask_the_session, QObject* parent )
 : InputIdleProbe( parent )
{
  setObjectName( QStringLiteral( "MacInputIdleProbe" ) );
  m_deadline.setSingleShot( true );
  connect( &m_deadline, &QTimer::timeout, this, &MacInputIdleProbe::arm );
  m_returnPoll.setInterval( c_returnPollMsecs );
  connect( &m_returnPoll, &QTimer::timeout, this, &MacInputIdleProbe::lookForTheReturn );

  // **Delivered at once**: by default a program that is not in front gets them when it is again, and the lock would come with the unlock.
  for( const CFStringRef name : { c_lockedNotification, c_unlockedNotification } )
    CFNotificationCenterAddObserver( CFNotificationCenterGetDistributedCenter(), this, &onLockNotification, name, nullptr, CFNotificationSuspensionBehaviorDeliverImmediately );
  if( ask_the_session && isScreenLockedNow() )
    setScreenLocked( true );
}

MacInputIdleProbe::~MacInputIdleProbe()
{
  CFNotificationCenterRemoveEveryObserver( CFNotificationCenterGetDistributedCenter(), this );
}

bool MacInputIdleProbe::isIdle() const
{
  return m_idle;
}

bool MacInputIdleProbe::isWaitingForTheReturn() const noexcept
{
  return m_returnPoll.isActive();
}

void MacInputIdleProbe::watch( qint64 idle_after_msecs )
{
  m_idleAfterMsecs = std::max<qint64>( idle_after_msecs, 0 );
  if( m_idleAfterMsecs == 0 )
  {
    m_deadline.stop();
    if( !m_locked )
      becomeInUse( "no wait" );
    return;
  }
  if( !m_idle )
    arm();
}

void MacInputIdleProbe::noteInput()
{
  m_notedInput.start();
  if( !m_locked )
    becomeInUse( "BeeBEEP made active" );
}

void MacInputIdleProbe::setScreenLocked( bool locked )
{
  if( locked == m_locked )
    return;
  m_locked = locked;
  if( locked )
  {
    becomeIdle( "the screen is locked" );
    return;
  }
  m_notedInput.start();
  becomeInUse( "the screen is unlocked" );
}

qint64 MacInputIdleProbe::systemMsecsSinceInput() const
{
  const double seconds = CGEventSourceSecondsSinceLastEventType( kCGEventSourceStateHIDSystemState, kCGAnyInputEventType );
  return seconds > 0 ? static_cast<qint64>( std::min( seconds, c_mostSeconds ) * 1000 ) : 0;
}

qint64 MacInputIdleProbe::msecsSinceInput() const
{
  const qint64 since = systemMsecsSinceInput();
  return m_notedInput.isValid() ? std::min( since, m_notedInput.elapsed() ) : since;
}

void MacInputIdleProbe::arm()
{
  if( m_idleAfterMsecs == 0 || m_idle )
    return;
  const qint64 left = m_idleAfterMsecs - msecsSinceInput();
  if( left <= 0 )
    becomeIdle( "no input" );
  else
    m_deadline.start( std::chrono::milliseconds( left ) );
}

void MacInputIdleProbe::becomeIdle( const char* why )
{
  m_deadline.stop();
  if( m_locked )
    m_returnPoll.stop(); // the unlock alone ends it
  else
  {
    m_lastMsecsSinceInput = systemMsecsSinceInput();
    m_returnPoll.start();
  }
  if( m_idle )
    return;
  m_idle = true;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "idle:" << why;
  emit idleChanged();
}

void MacInputIdleProbe::becomeInUse( const char* why )
{
  m_returnPoll.stop();
  if( m_idle )
  {
    m_idle = false;
    qCDebug( lcUi ) << qPrintable( objectName() ) << "in use:" << why;
    emit idleChanged();
  }
  arm();
}

void MacInputIdleProbe::lookForTheReturn()
{
  if( !m_idle || m_locked )
    return;
  const qint64 since = systemMsecsSinceInput();
  if( since < m_lastMsecsSinceInput )
    becomeInUse( "an input" );
  else
    m_lastMsecsSinceInput = since;
}
