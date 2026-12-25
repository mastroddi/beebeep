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

#include "LegacyImportController.h"
#include "ChatArchiveImportResult.h"
#include "CoreClient.h"
#include "LocalUserStore.h"
#include "Log.h"
#include "LogText.h"
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  #include "LegacyImport.h"
  #include "LegacyImportReport.h"
  #include "LegacyInstallation.h"
  #include "LegacyInstallationImporter.h"
  #include "LegacyInstallationLocations.h"
#endif

#include <QDir>
#include <QLocale>
#include <QUrl>

namespace
{

/** "5.8.6" for 5.x's "5.8.6-1555-p95": the version a person knows, without its build and protocol. */
QString shownVersion( const QString& program_version )
{
  return program_version.section( QLatin1Char( '-' ), 0, 0 );
}

} // anonymous namespace

LegacyImportController::LegacyImportController( CoreClient& core_client, const QString& first_start_search_folder, bool display_name_given,
                                                QObject* parent, const LegacyInstallationLocations* own_locations )
  : QObject( parent )
  , m_coreClient( core_client )
{
  setObjectName( "LegacyImportController" );

  if( isAvailable() && !m_coreClient.state().settings().isLocalProfileConfigured() )
    detectForFirstStart( first_start_search_folder, display_name_given, own_locations );
  if( isAvailable() )
    connect( &m_coreClient, &CoreClient::chatArchiveImportFinished, this, &LegacyImportController::onChatArchivesImported );
}

bool LegacyImportController::isAvailable() const noexcept
{
#if defined( BEEBEEP_USE_LEGACY_BRIDGE ) && !defined( Q_OS_ANDROID ) && !defined( Q_OS_IOS )
  return true;
#else
  return false;
#endif
}

void LegacyImportController::setImporting( bool importing )
{
  if( importing == m_importing )
    return;

  m_importing = importing;
  emit importingChanged();
  if( m_offerOpen )
    emit offerShownChanged();
}

void LegacyImportController::setImportAtFirstStart( bool enabled )
{
  if( enabled == m_importAtFirstStart )
    return;

  m_importAtFirstStart = enabled;
  emit importAtFirstStartChanged();
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE

std::shared_ptr<LegacyInstallation> LegacyImportController::detect( const QString& search_folder, const LegacyInstallationLocations* given_locations )
{
  const LegacyInstallationLocations own_locations = given_locations ? *given_locations : LegacyInstallationImporter::defaultLocations();
  const LegacyInstallationLocations locations = search_folder.isEmpty() ? own_locations
                                                                        : LegacyInstallationImporter::locationsForFolder( search_folder, own_locations );

  const LegacySettingsSource source = LegacyInstallationImporter::findSettings( locations );
  if( !source.isFound() )
    return nullptr;

  bool ok = false;
  const auto p_installation = std::make_shared<LegacyInstallation>( LegacyInstallationImporter::read( source, locations, &ok ) );
  if( !ok )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "found an old installation at" << qPrintable( LogText::ownPath( source.settingsFilePath ) ) << "but could not read it";
    return nullptr;
  }

  const LegacyInstallation& installation = *p_installation;
  m_installationFound = true;
  m_searchFolder = search_folder;
  m_programVersion = shownVersion( installation.programVersion );
  m_dataFolderPath = installation.dataFolderPath;
  // Counted by the import's own rule, not by what the file holds: a 6.x this 5.x met through the bridge is no contact to bring.
  // No local uuid yet: it only leaves this very user out, whom 5.x never lists.
  const LegacyImport import = LegacyInstallationImporter::toImport( installation, QUuid(), true );
  m_userCount = static_cast<int>( import.users.size() );
  m_groupCount = static_cast<int>( import.groups.size() );
  m_importOffered = holdsSomethingToImport( installation, import );
  qCDebug( lcApp ) << qPrintable( objectName() ) << "found BeeBEEP" << qPrintable( installation.programVersion ) << "in" << qPrintable( LogText::ownPath( m_dataFolderPath ) )
                   << "with" << m_userCount << "user(s) and" << m_groupCount << "group(s);"
                   << ( m_importOffered ? "it can be imported" : "nothing to import" );
  emit detectionChanged();
  return p_installation;
}

void LegacyImportController::detectForFirstStart( const QString& search_folder, bool display_name_given, const LegacyInstallationLocations* given_locations )
{
  const std::shared_ptr<LegacyInstallation> p_installation = detect( search_folder, given_locations );
  if( !p_installation )
    return;

  m_importAtFirstStart = m_importOffered;
  m_coreClient.prefillLocalProfileFromLegacy( *p_installation, display_name_given );
  connect( &m_coreClient, &CoreClient::serviceNetworkReady, this, &LegacyImportController::onNetworkReady, Qt::SingleShotConnection );

  emit importAtFirstStartChanged();
}

bool LegacyImportController::holdsSomethingToImport( const LegacyInstallation& installation, const LegacyImport& import )
{
  return !import.users.isEmpty() || !import.groups.isEmpty() || !installation.savedChatsFilePath.isEmpty()
      || !installation.presetMessages.isEmpty() || !installation.workgroups.isEmpty();
}

void LegacyImportController::onNetworkReady( bool started_successfully )
{
  if( !started_successfully || !m_importAtFirstStart || !m_installationFound )
    return;

  importDetected( [ this ]( const QVariantMap& report ) { emit firstStartImportFinished( report ); } );
}

void LegacyImportController::importDetected( std::function<void( const QVariantMap& report )> then )
{
  setImporting( true );
  // The search that found it, never the data folder it found: chosen by itself that folder is believed less, and its settings may not be in it.
  m_coreClient.askImportLegacyInstallation( m_searchFolder, this, [ this, then = std::move( then ) ]( const LegacyImportReport& report )
  {
    const QVariantMap map = finish( report );
    m_coreClient.raiseSystemNotification( TranslatableText::rendered( summaryOf( report, false ), map.value( QStringLiteral( "summary" ) ).toString() ) );
    then( map );
  } );
}

void LegacyImportController::offerLeftOpen( QSettings& settings, const QString& search_folder )
{
  mp_settings = &settings;
  if( !LocalUserStore::isLegacyImportToOffer( settings ) )
    return;

  m_offerOpen = true;
  if( !detect( search_folder, nullptr ) || !m_importOffered )
  {
    closeOffer();
    return;
  }
  emit offerShownChanged();
}

void LegacyImportController::acceptOffer()
{
  if( !isOfferShown() )
    return;
  importDetected( []( const QVariantMap& ) {} );
}

void LegacyImportController::declineOffer()
{
  if( isOfferShown() )
    closeOffer();
}

void LegacyImportController::closeOffer()
{
  m_offerOpen = false;
  LocalUserStore::setLegacyImportToOffer( *mp_settings, false );
  emit offerShownChanged();
}

void LegacyImportController::importFrom( const QString& folder )
{
  if( m_importing )
  {
    qCDebug( lcApp ) << qPrintable( objectName() ) << "is already importing: a second import waits for the first";
    return;
  }

  QString path = folder.trimmed();
  if( path.startsWith( QLatin1String( "file:" ) ) )
    path = QUrl( path ).toLocalFile();

  setImporting( true );
  m_coreClient.askImportLegacyInstallation( path, this, [ this ]( const LegacyImportReport& report ) { emit importFinished( finish( report ) ); } );
}

QVariantMap LegacyImportController::finish( const LegacyImportReport& report )
{
  if( m_offerOpen && report.found ) // whoever asked for it, the bar or the settings: answered
    closeOffer();
  setImporting( false );
  if( report.groupUsersByCircle )
    emit groupUsersByCircleImported();
  return reportToMap( report );
}

QVariantMap LegacyImportController::reportToMap( const LegacyImportReport& report ) const
{
  return {
    { QStringLiteral( "found" ), report.found },
    { QStringLiteral( "error" ), report.error },
    { QStringLiteral( "settingsFilePath" ), report.settingsFilePath },
    { QStringLiteral( "programVersion" ), report.programVersion },
    { QStringLiteral( "usersAdded" ), report.usersAdded },
    { QStringLiteral( "usersAlreadyKnown" ), report.usersAlreadyKnown },
    { QStringLiteral( "contactsMerged" ), report.contactsMerged },
    { QStringLiteral( "groupsAdded" ), report.groupsAdded },
    { QStringLiteral( "groupsAlreadyKnown" ), report.groupsAlreadyKnown },
    { QStringLiteral( "refusedGroups" ), report.refusedGroups },
    { QStringLiteral( "profileUpdated" ), report.profileUpdated },
    { QStringLiteral( "beehostsCopied" ), report.beehostsCopied },
    { QStringLiteral( "downloadFolderImported" ), report.downloadFolderImported },
    { QStringLiteral( "presetMessagesAdded" ), report.presetMessagesAdded },
    { QStringLiteral( "presetMessagesAlreadyKnown" ), report.presetMessagesAlreadyKnown },
    { QStringLiteral( "presetMessagesLeftOut" ), report.presetMessagesLeftOut },
    { QStringLiteral( "circlesImported" ), report.circlesImported },
    { QStringLiteral( "workgroupsLeftOut" ), report.workgroupsLeftOut },
    { QStringLiteral( "circlesShortened" ), report.circlesShortened },
    { QStringLiteral( "circlesRefused" ), report.circlesRefused },
    { QStringLiteral( "groupUsersByCircle" ), report.groupUsersByCircle },
    { QStringLiteral( "chatHistoryFilePath" ), report.chatHistoryFilePath },
    { QStringLiteral( "summary" ), summaryOf( report, true ) },
  };
}

QString LegacyImportController::words( const char* source, bool translate, int count ) const
{
  if( translate )
    return tr( source, nullptr, count );
  QString english = QString::fromUtf8( source );
  return count >= 0 ? english.replace( QLatin1String( "%n" ), QString::number( count ) ) : english;
}

QString LegacyImportController::summaryOf( const LegacyImportReport& report, bool translate ) const
{
  if( !report.found )
  {
    if( report.error == CoreClient::c_legacyImportNotStarted )
      return words( QT_TR_NOOP( "Not available until BeeBEEP has started." ), translate );
    if( report.settingsFilePath.isEmpty() && report.error.contains( QLatin1String( "read" ) ) )
      return words( QT_TR_NOOP( "A BeeBEEP 5.x installation was found, but its settings could not be read." ), translate );
    return words( QT_TR_NOOP( "No BeeBEEP 5.x installation was found there." ), translate );
  }

  QString summary;
  if( report.usersAdded == 0 && report.groupsAdded == 0 )
    summary = words( QT_TR_NOOP( "BeeBEEP %1 found: every contact and group was already here." ), translate ).arg( shownVersion( report.programVersion ) );
  else
    //: %2 is a phrase like '3 new contacts' and %3 a phrase like '2 new groups'; %1 is '5.x'.
    summary = words( QT_TR_NOOP( "Imported from BeeBEEP %1: %2 and %3." ), translate ).arg( shownVersion( report.programVersion ),
                                                                 words( QT_TR_N_NOOP( "%n new contact(s)" ), translate, report.usersAdded ),
                                                                 words( QT_TR_N_NOOP( "%n new group(s)" ), translate, report.groupsAdded ) );
  if( report.profileUpdated )
    summary += QLatin1Char( ' ' ) + words( QT_TR_NOOP( "Your profile was completed from it." ), translate );
  if( !report.downloadFolderImported.isEmpty() )
    summary += QLatin1Char( ' ' ) + words( QT_TR_NOOP( "Received files go to %1, as before." ), translate ).arg( QDir::toNativeSeparators( report.downloadFolderImported ) );
  if( !report.circlesImported.isEmpty() )
    summary += QLatin1Char( ' ' ) + words( QT_TR_NOOP( "Your workgroups are now your circles: %1." ), translate ).arg( ( translate ? QLocale() : QLocale( QLocale::English ) ).createSeparatedList( report.circlesImported ) );
  if( report.presetMessagesAdded > 0 )
    summary += QLatin1Char( ' ' ) + words( QT_TR_N_NOOP( "%n preset message(s) added." ), translate, report.presetMessagesAdded );
  return summary;
}

void LegacyImportController::onChatArchivesImported( const ChatArchiveImportResult& result )
{
  const QString summary = archiveSummaryOf( result, true );
  if( !summary.isEmpty() )
    m_coreClient.raiseSystemNotification( TranslatableText::rendered( archiveSummaryOf( result, false ), summary ) );
}

QString LegacyImportController::archiveSummaryOf( const ChatArchiveImportResult& result, bool translate ) const
{
  if( !result.error.isEmpty() )
    return words( QT_TR_NOOP( "The chats of BeeBEEP %1 could not be read." ), translate ).arg( shownVersion( result.programVersion ) );

  QString summary;
  if( result.added > 0 )
    summary = words( QT_TR_N_NOOP( "%n chat(s) of BeeBEEP %1 are now in the Archive." ), translate, result.added ).arg( shownVersion( result.programVersion ) );
  else if( result.alreadyHere > 0 )
    summary = words( QT_TR_NOOP( "Every chat of BeeBEEP %1 was already in the Archive." ), translate ).arg( shownVersion( result.programVersion ) );
  if( result.declined > 0 )
  {
    const QString declined = words( QT_TR_N_NOOP( "%n chat(s) could not be stored: the disk is almost full." ), translate, result.declined );
    summary = summary.isEmpty() ? declined : summary + QLatin1Char( ' ' ) + declined;
  }
  return summary;
}

#else

void LegacyImportController::onChatArchivesImported( const ChatArchiveImportResult& ) {}
QString LegacyImportController::archiveSummaryOf( const ChatArchiveImportResult&, bool ) const { return QString(); }
void LegacyImportController::detectForFirstStart( const QString&, bool, const LegacyInstallationLocations* ) {}
void LegacyImportController::onNetworkReady( bool ) {}
void LegacyImportController::offerLeftOpen( QSettings&, const QString& ) {}
void LegacyImportController::acceptOffer() {}
void LegacyImportController::declineOffer() {}

void LegacyImportController::importFrom( const QString& )
{
  emit importFinished( { { QStringLiteral( "found" ), false }, { QStringLiteral( "error" ), QStringLiteral( "not available" ) },
                         { QStringLiteral( "summary" ), tr( "Not available in this build." ) } } );
}

QVariantMap LegacyImportController::finish( const LegacyImportReport& ) { return {}; }

QVariantMap LegacyImportController::reportToMap( const LegacyImportReport& ) const { return {}; }
QString LegacyImportController::summaryOf( const LegacyImportReport&, bool ) const { return QString(); }

#endif
