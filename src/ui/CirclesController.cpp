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

#include "CirclesController.h"
#include "CircleList.h"
#include "CircleName.h"
#include "CoreClient.h"
#include "Log.h"

#include <QVariantMap>

CirclesController::CirclesController( CoreClient& core_client, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client )
{
  setObjectName( QStringLiteral( "CirclesController" ) );
  connect( &m_coreClient, &CoreClient::circlesChanged, this, &CirclesController::circlesChanged );
}

QStringList CirclesController::circles() const
{
  return m_coreClient.state().users().circles().texts();
}

int CirclesController::announcedCount() const
{
  return static_cast<int>( m_coreClient.state().users().circles().announced().size() );
}

bool CirclesController::isLocked() const noexcept
{
  return m_coreClient.state().users().isCirclesLocked();
}

bool CirclesController::onEveryNetwork() const noexcept
{
  return m_coreClient.state().users().circlesOnEveryNetwork();
}

bool CirclesController::isOnEveryNetworkLocked() const noexcept
{
  return m_coreClient.state().users().isCirclesOnEveryNetworkLocked();
}

void CirclesController::setOnEveryNetwork( bool on_every_network )
{
  if( isOnEveryNetworkLocked() || on_every_network == onEveryNetwork() )
    return;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "asks circles" << ( on_every_network ? "on every network" : "on private networks only" );
  m_coreClient.setCirclesOnEveryNetwork( on_every_network );
}

void CirclesController::askHeardCircles()
{
  m_coreClient.askHeardCircles( this, [ this ]( const QList<CircleNameCount>& names )
  {
    const CircleList& mine = m_coreClient.state().users().circles();
    QVariantList heard;
    for( const CircleNameCount& name : names )
    {
      if( mine.contains( name.text ) )
        continue; // ours are on the card already
      heard.append( QVariantMap{
        { QStringLiteral( "name" ), name.text },
        { QStringLiteral( "count" ), name.count },
        { QStringLiteral( "refusal" ), sentenceFor( refusalReason( name.text ), name.text ) },
      } );
    }
    emit heardCirclesAnswered( heard );
  } );
}

QString CirclesController::refusalOf( const QString& text ) const
{
  const CircleRefusal refusal = refusalReason( text );
  // A blank field is not an error yet: nothing is said until something is typed.
  return refusal == CircleRefusal::Empty ? QString() : sentenceFor( refusal, text );
}

bool CirclesController::canAdd( const QString& text ) const
{
  return refusalReason( text ) == CircleRefusal::None;
}

bool CirclesController::add( const QString& text )
{
  CircleList circles = m_coreClient.state().users().circles();
  if( isLocked() || circles.addNew( text ) != CircleRefusal::None )
    return false;

  qCDebug( lcUi ) << qPrintable( objectName() ) << "adds a circle";
  m_coreClient.addCircle( text );
  return true;
}

bool CirclesController::remove( const QString& text )
{
  CircleList circles = m_coreClient.state().users().circles();
  if( isLocked() || !circles.remove( text ) )
    return false;

  qCDebug( lcUi ) << qPrintable( objectName() ) << "removes a circle";
  m_coreClient.removeCircle( text );
  return true;
}

CircleRefusal CirclesController::refusalReason( const QString& text ) const
{
  return isLocked() ? CircleRefusal::Locked : m_coreClient.state().users().circles().checkNew( text );
}

QString CirclesController::sentenceFor( CircleRefusal refusal, const QString& text )
{
  switch( refusal )
  {
  case CircleRefusal::None:
    return QString();
  case CircleRefusal::Empty:
    return tr( "Write a name for the circle." );
  case CircleRefusal::TooLong:
  case CircleRefusal::TooManyBytes:
    return tr( "Too long: a circle's name has at most %n character(s).", "", CircleName::c_maxLength );
  case CircleRefusal::CharacterNotAllowed:
    return tr( "\"%1\" cannot be part of a circle's name." ).arg( CircleName::refusedCharacter( text ) );
  case CircleRefusal::NoLetterOrDigit:
    return tr( "A circle's name needs at least one letter or digit." );
  case CircleRefusal::AlreadyListed:
    return tr( "You are already in this circle." );
  case CircleRefusal::ListFull:
    return tr( "No room for another circle: remove one first." );
  case CircleRefusal::Locked:
    //: The subject is the circles, set by the administrator: plural.
    return tr( "Set by your administrator." );
  case CircleRefusal::NumCircleRefusals:
    break;
  }
  return QString();
}
