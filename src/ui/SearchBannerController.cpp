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

#include "SearchBannerController.h"
#include "CoreClient.h"
#include "JoinedNetwork.h"
#include "SearchProgress.h"
#include "SmartUnicastAnnounce.h"

#include <algorithm>

SearchBannerController::SearchBannerController( CoreClient& core_client, int end_shown_msecs, SmartJustFound just_found, int tags_judged_msecs, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client ),
   m_justFound( std::move( just_found ) ),
   m_tagsJudgedMsecs( tags_judged_msecs )
{
  setObjectName( QStringLiteral( "SearchBannerController" ) );
  m_endTimer.setSingleShot( true );
  m_endTimer.setInterval( end_shown_msecs );
  connect( &m_endTimer, &QTimer::timeout, this, &SearchBannerController::close );
  m_justFoundTimer.setSingleShot( true );
  connect( &m_justFoundTimer, &QTimer::timeout, this, [ this ]()
  {
    const QSet<VNumber> tagged_before = m_tagged;
    waitForNextTag();
    if( m_tagged != tagged_before )
      emit changed();
  } );
  connect( &m_coreClient, &CoreClient::searchProgressChanged, this, &SearchBannerController::refresh );
  connect( &m_coreClient, &CoreClient::joinedNetworksChanged, this, &SearchBannerController::changed ); // how far there is to go
}

QString SearchBannerController::phase() const
{
  const SearchProgress& search = m_coreClient.state().app().searchProgress();
  if( search.state == SearchProgress::State::Searching )
    return QStringLiteral( "searching" );
  if( search.state == SearchProgress::State::Finished && search.serial != m_closedSerial )
    return QStringLiteral( "finished" );
  return {};
}

int SearchBannerController::permille() const
{
  return m_coreClient.state().app().searchProgress().permille;
}

int SearchBannerController::secondsLeft() const
{
  constexpr int c_step = 5;
  const int seconds = m_coreClient.state().app().searchProgress().secondsLeft;
  return seconds == SearchProgress::c_unknown ? seconds : ( seconds + c_step - 1 ) / c_step * c_step;
}

int SearchBannerController::addressesAsked() const
{
  return m_coreClient.state().app().searchProgress().addressesAsked;
}

QVariantList SearchBannerController::foundUsers() const
{
  const SearchProgress& search = m_coreClient.state().app().searchProgress();
  QVariantList user_ids;
  for( VNumber user_id : search.foundUsers )
    user_ids.append( QVariant::fromValue( user_id ) );
  return user_ids;
}

QVariantList SearchBannerController::justFoundUsers() const
{
  QVariantList user_ids;
  for( VNumber user_id : m_justFound.users() )
    user_ids.append( QVariant::fromValue( user_id ) );
  return user_ids;
}

bool SearchBannerController::canSearchFarther() const
{
  return fartherDistance().has_value();
}

void SearchBannerController::stop()
{
  m_coreClient.stopSearch();
}

void SearchBannerController::close()
{
  m_endTimer.stop();
  m_closedSerial = m_coreClient.state().app().searchProgress().serial;
  emit changed();
}

void SearchBannerController::searchFarther()
{
  if( const std::optional<SearchDistance> distance = fartherDistance() )
    m_coreClient.searchUsersAt( *distance );
}

void SearchBannerController::leaveUsersList()
{
  const SearchProgress& search = m_coreClient.state().app().searchProgress();
  if( search.state == SearchProgress::State::Finished && !search.foundUsers.isEmpty() && m_closedSerial != search.serial )
    close();
}

void SearchBannerController::refresh()
{
  const SearchProgress& search = m_coreClient.state().app().searchProgress();
  if( search.state != SearchProgress::State::Finished )
    m_endTimer.stop();
  else if( !search.foundUsers.isEmpty() && search.serial != m_closedSerial && !m_endTimer.isActive() )
    m_endTimer.start();
  m_justFound.note( search.serial, search.foundUsers );
  waitForNextTag();
  emit changed();
}

void SearchBannerController::waitForNextTag()
{
  m_tagged = m_justFound.users();
  if( const std::optional<int> msecs = m_justFound.msecsToNextChange() )
    m_justFoundTimer.start( std::min( *msecs, m_tagsJudgedMsecs ) );
  else
    m_justFoundTimer.stop();
}

std::optional<SearchDistance> SearchBannerController::fartherDistance() const
{
  const SearchProgress& search = m_coreClient.state().app().searchProgress();
  if( !search.byNetwork || search.oneNetwork )
    return std::nullopt; // a farther search widens our own network, never the added one
  const CoreStateNetwork& network_state = m_coreClient.state().network();
  QList<QNetworkAddressEntry> own_entries;
  for( const JoinedNetwork& network : network_state.joinedNetworks() )
    own_entries.append( network.addressEntries );
  const auto addresses_at = [ & ]( SearchDistance distance )
  {
    return SmartUnicastAnnounce::searchReach( own_entries, network_state.announceConfig(), distance, network_state.searchesBeyondOwnNetwork() ).addresses;
  };
  const int addresses = addresses_at( search.distance );
  for( int next = static_cast<int>( search.distance ) + 1; next < static_cast<int>( SearchDistance::NumSearchDistances ); ++next )
  {
    if( addresses_at( static_cast<SearchDistance>( next ) ) > addresses )
      return static_cast<SearchDistance>( next );
  }
  return std::nullopt;
}
