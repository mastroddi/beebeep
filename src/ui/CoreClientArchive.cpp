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

#include "CoreClient.h"

#include "ChatArchiveService.h"
#include "Core.h"
#include "ServiceHost.h"
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  #include "LegacyImport.h"
  #include "LegacyImportReport.h"
  #include "LegacyInstallation.h"
  #include "LegacyInstallationImporter.h"
  #include "TextRules.h"
#endif

#include <QColor>

void CoreClient::relayArchive()
{
  // The list is in App, rebuilt at every publication; the content and the reports ride their signals.
  // The pointers only to connect, which is safe from any thread: never kept here (see CorePublisher::setServiceHost()).
  constexpr CorePublisher::Domain c_domain = CorePublisher::Domain::App;
  if( ServiceHost* p_service_host = m_publisher.serviceHost() )
  {
    m_relays << m_publisher.relay( c_domain, p_service_host, &ServiceHost::networkReady, [ this ]( bool started_successfully )
    {
      emit serviceNetworkReady( started_successfully );
    } );
  }
  ChatArchiveService* p_archives = m_publisher.chatArchiveService();
  if( p_archives == nullptr )
    return;
  m_relays << m_publisher.relay( c_domain, p_archives, &ChatArchiveService::archivesChanged, [ this ]() { emit chatArchivesChanged(); } );
  m_relays << m_publisher.relay( c_domain, p_archives, &ChatArchiveService::contentLoaded,
                                 [ this ]( const QUuid& archive_id, const ChatArchiveContent& content, const QHash<QByteArray, QByteArray>& thumbnails, bool ok )
  {
    emit chatArchiveContentLoaded( archive_id, content, thumbnails, ok );
  } );
  m_relays << m_publisher.relay( c_domain, p_archives, &ChatArchiveService::removed, [ this ]( const QUuid& archive_id, bool ok ) { emit chatArchiveRemoved( archive_id, ok ); } );
  m_relays << m_publisher.relay( c_domain, p_archives, &ChatArchiveService::importFinished, [ this ]( const ChatArchiveImportResult& result )
  {
    emit chatArchiveImportFinished( result );
  } );
}

void CoreClient::loadChatArchiveContent( const QUuid& archive_id )
{
  CorePublisher* publisher = &m_publisher;
  post( [ publisher, archive_id ]( Core& )
  {
    if( ChatArchiveService* p_archives = publisher->chatArchiveService() )
      p_archives->loadContent( archive_id );
  } );
}

void CoreClient::removeChatArchive( const QUuid& archive_id )
{
  CorePublisher* publisher = &m_publisher;
  post( [ publisher, archive_id ]( Core& )
  {
    if( ChatArchiveService* p_archives = publisher->chatArchiveService() )
      p_archives->remove( archive_id );
  } );
}

void CoreClient::raiseSystemNotification( const TranslatableText& text )
{
  post( [ text ]( Core& core ) { core.raiseSystemNotification( text ); } );
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE

void CoreClient::askImportLegacyInstallation( const QString& folder, QObject* context, std::function<void( LegacyImportReport )> then )
{
  CorePublisher* publisher = &m_publisher;
  ask<LegacyImportReport>( [ publisher, folder ]( Core& )
  {
    ServiceHost* p_service_host = publisher->serviceHost();
    if( p_service_host == nullptr || !p_service_host->isSavedDataLoaded() )
    {
      LegacyImportReport report;
      report.error = c_legacyImportNotStarted;
      return report;
    }
    return p_service_host->importLegacyInstallation( folder );
  }, context, std::move( then ) );
}

void CoreClient::prefillLocalProfileFromLegacy( const LegacyInstallation& installation, bool display_name_given )
{
  post( [ installation, display_name_given ]( Core& core )
  {
    // The name and color the old side used win over the first-start defaults
    // (the OS account name, a random color): the user confirms them on the
    // screen. The rest, and the photo, only fill what is still empty. A
    // --display-name is no default but an explicit choice: it keeps its name.
    // A nickname that is only the account's name was the old side's own
    // default: no choice, and what is proposed here stays. One longer than a
    // name may be here is proposed up to its last whole word.
    UserProfile profile = core.userManager().localUser().profile();
    const QString nickname = TextRules::cleanNameToWholeWords( installation.nickname );
    if( !display_name_given && !nickname.isEmpty() && !LocalIdentity::isAccountsOwnName( nickname, core.displayNameRule().accountName() ) && TextRules::validateName( nickname ) == TextRules::NameProblem::None )
      profile.setDisplayName( nickname );
    if( installation.color.startsWith( QLatin1Char( '#' ) ) && QColor::isValidColorName( installation.color ) )
      profile.setColor( installation.color.toLower() );
    if( !( profile == core.userManager().localUser().profile() ) )
      (void)core.updateLocalProfile( profile );

    // The first start's detection reads this machine's own places only.
    const LegacyImport import = LegacyInstallationImporter::toImport( installation, core.userManager().localUser().privateUuid(), true );
    (void)core.importLegacyLocalProfile( import.localProfile, import.localAvatarPng );
  } );
}

#endif
