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


#include "PermissionGate.h"
#include "Log.h"

#include <QCoreApplication>

PermissionGate::PermissionGate( const QPermission& permission, const QString& what, QObject* parent )
 : QObject( parent ),
   m_what( what ),
   m_status( [ permission ]()
   {
     switch( qApp->checkPermission( permission ) )
     {
     case Qt::PermissionStatus::Granted: return Status::Granted;
     case Qt::PermissionStatus::Denied: return Status::Denied;
     case Qt::PermissionStatus::Undetermined: break;
     }
     return Status::Undetermined;
   } ),
   m_request( [ permission ]( QObject* context, std::function<void( bool granted )> answered )
   {
     qApp->requestPermission( permission, context, [ answered = std::move( answered ) ]( const QPermission& result )
     {
       answered( result.status() == Qt::PermissionStatus::Granted );
     } );
   } )
{
  setObjectName( QStringLiteral( "PermissionGate" ) );
}

void PermissionGate::setSystem( StatusFunction status, RequestFunction request )
{
  m_status = std::move( status );
  m_request = std::move( request );
}

void PermissionGate::whenAllowed( const std::function<void()>& action )
{
  switch( m_status() )
  {
  case Status::Granted:
    action();
    return;
  case Status::Denied:
    qCDebug( lcUi ) << qPrintable( objectName() ) << "the" << qPrintable( m_what ) << "permission is refused -- the action does not run";
    emit denied();
    return;
  case Status::Undetermined:
    break;
  }
  m_request( this, [ this, action ]( bool granted )
  {
    if( granted )
    {
      action();
      return;
    }
    qCDebug( lcUi ) << qPrintable( objectName() ) << "the" << qPrintable( m_what ) << "permission was refused when asked -- the action does not run";
    emit denied();
  } );
}

PermissionGate::Status PermissionGate::status() const
{
  return m_status();
}
