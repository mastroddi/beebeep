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

#include "OfficeController.h"
#include "CoreClient.h"
#include "Log.h"
#include "OfficeOffer.h"
#include "TextRules.h"

#include <QCollator>
#include <QVariantMap>

#include <algorithm>

OfficeController::OfficeController( CoreClient& core_client, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client )
{
  setObjectName( QStringLiteral( "OfficeController" ) );
  m_toldEnabled = isEnabled();
  m_toldLocked = isLocked();
  m_toldCirclesPaused = areCirclesPaused();
  m_toldCirclesPauseLocked = isCirclesPauseLocked();
  m_toldPasswordApplies = passwordApplies();
  m_toldOffer = offer();
  m_toldPeopleToAddCount = peopleToAddCount();
  connect( &m_coreClient, &CoreClient::stateReplaced, this, &OfficeController::compareWithLastTold );
}

bool OfficeController::isEnabled() const noexcept
{
  return m_coreClient.state().settings().isOfficeEnabled();
}

bool OfficeController::isLocked() const noexcept
{
  return m_coreClient.state().settings().isOfficeLocked();
}

bool OfficeController::areCirclesPaused() const noexcept
{
  return m_coreClient.state().settings().areCirclesPaused();
}

bool OfficeController::isCirclesPauseLocked() const noexcept
{
  return isLocked() || m_coreClient.state().users().isCirclesLocked();
}

bool OfficeController::passwordApplies() const noexcept
{
  return m_coreClient.state().settings().isNetworkPasswordApplied();
}

QString OfficeController::offer() const
{
  switch( m_coreClient.state().app().officeOffer() )
  {
  case OfficeOffer::TurnOfficeOff:
    return QStringLiteral( "off" );
  case OfficeOffer::TurnOfficeOn:
    return QStringLiteral( "on" );
  case OfficeOffer::UseCirclesAgain:
    return QStringLiteral( "circles" );
  case OfficeOffer::None:
  case OfficeOffer::NumOffers:
    break;
  }
  return QString();
}

int OfficeController::peopleToAddCount() const
{
  return static_cast<int>( peopleToAdd().size() );
}

bool OfficeController::setEnabled( bool enabled )
{
  if( isLocked() || enabled == isEnabled() )
    return false;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "turns Office" << ( enabled ? "on" : "off" );
  m_coreClient.setOfficeEnabled( enabled );
  return true;
}

bool OfficeController::setCirclesPaused( bool paused )
{
  if( isCirclesPauseLocked() || paused == areCirclesPaused() )
    return false;
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( paused ? "pauses the circles" : "uses the circles again" );
  m_coreClient.setCirclesPaused( paused );
  return true;
}

bool OfficeController::acceptOffer()
{
  const QString offered = offer();
  if( offered == QLatin1String( "off" ) )
    return setEnabled( false );
  if( offered == QLatin1String( "on" ) )
    return setEnabled( true );
  if( offered == QLatin1String( "circles" ) )
    return setCirclesPaused( false );
  return false;
}

QVariantList OfficeController::peopleToAdd() const
{
  if( !passwordApplies() )
    return {};

  const CoreStateUsers& users = m_coreClient.state().users();
  QList<QVariantMap> people;
  for( const User& user : users.remoteUsers() )
  {
    const UserFacts& facts = users.facts( user.id() );
    if( user.status() != User::Online || facts.effectiveContact || facts.blocked )
      continue;
    people.append( QVariantMap{ { QStringLiteral( "userId" ), QVariant::fromValue( user.id() ) },
                                { QStringLiteral( "name" ), user.profile().displayName() },
                                { QStringLiteral( "ownName" ), TextRules::isOwnName( user.profile().displayName(), user.privateUuid() ) } } );
  }
  QCollator collator;
  collator.setCaseSensitivity( Qt::CaseInsensitive );
  std::ranges::sort( people, [ &collator ]( const QVariantMap& a, const QVariantMap& b )
  {
    const bool a_named = a.value( QStringLiteral( "ownName" ) ).toBool();
    if( a_named != b.value( QStringLiteral( "ownName" ) ).toBool() )
      return a_named; // "Bee-123456" after every named person
    return collator.compare( a.value( QStringLiteral( "name" ) ).toString(), b.value( QStringLiteral( "name" ) ).toString() ) < 0;
  } );

  QVariantList list;
  list.reserve( people.size() );
  for( const QVariantMap& person : std::as_const( people ) )
    list.append( person );
  return list;
}

int OfficeController::addAsContacts( const QVariantList& user_ids )
{
  int asked = 0;
  for( const QVariant& value : user_ids )
  {
    const VNumber user_id = value.value<VNumber>();
    if( user_id == ID_INVALID || user_id == ID_LOCAL_USER )
      continue;
    m_coreClient.setUserRelationship( user_id, User::Contact );
    ++asked;
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "adds" << asked << "people connected under the network password as contacts";
  return asked;
}

void OfficeController::compareWithLastTold()
{
  const bool office_changed = m_toldEnabled != isEnabled() || m_toldLocked != isLocked() || m_toldCirclesPaused != areCirclesPaused()
                           || m_toldCirclesPauseLocked != isCirclesPauseLocked() || m_toldPasswordApplies != passwordApplies();
  m_toldEnabled = isEnabled();
  m_toldLocked = isLocked();
  m_toldCirclesPaused = areCirclesPaused();
  m_toldCirclesPauseLocked = isCirclesPauseLocked();
  m_toldPasswordApplies = passwordApplies();
  const QString now_offered = offer();
  const bool offer_changed = m_toldOffer != now_offered;
  m_toldOffer = now_offered;
  const int now_to_add = peopleToAddCount();
  const bool to_add_changed = m_toldPeopleToAddCount != now_to_add;
  m_toldPeopleToAddCount = now_to_add;
  if( office_changed )
    emit officeChanged();
  if( offer_changed )
    emit offerChanged();
  if( to_add_changed )
    emit peopleToAddChanged();
}
