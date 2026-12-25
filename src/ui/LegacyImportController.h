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

#ifndef MM_LEGACYIMPORTCONTROLLER_H
#define MM_LEGACYIMPORTCONTROLLER_H

#include <QObject>
#include <QString>
#include <QVariantMap>

#include <functional>
#include <memory>

class CoreClient;
class QSettings;
struct ChatArchiveImportResult;
struct LegacyImport;
struct LegacyImportReport;
struct LegacyInstallation;
struct LegacyInstallationLocations;

/**
 * @class LegacyImportController
 * @brief QML-facing import of an old BeeBEEP 5.x installation: the offer at first start and the "Import from BeeBEEP 5.x" settings action.
 *
 * Desktop only, and only in a build with the legacy bridge: elsewhere
 * `available` is false, nothing is detected and importFrom() reports an
 * error, so the QML needs no conditional of its own.
 *
 * **At first start** (the published isLocalProfileConfigured() false when this is
 * constructed) the old installation is looked for in this machine's usual
 * places (LegacyInstallationImporter::findSettings()), and when found
 * its nickname, color and photo are written into the local profile right
 * away, so FirstRunScreen.qml shows them for the user to confirm, while
 * the contacts and groups wait: they need the database, which opens only
 * after that confirmation. The import itself runs on the first
 * ServiceHost::networkReady() (CoreClient::serviceNetworkReady()) -- after the saved data is loaded and with
 * the bridge's own directory open, the same path the settings action
 * takes -- unless the user turned importAtFirstStart off on that screen,
 * and its result is raised as a system notification.
 * **Nothing offered when it holds nothing** (importOffered()): an old
 * installation with no contact, no group, no saved chats, no preset
 * message and no workgroup still gives its name, color and photo, but no
 * import row and no import at first start -- a switch that imports
 * nothing, and a notice that "every contact and group was already here",
 * told a newcomer what was not true. Its download folder alone is a
 * preference, not data: not counted.
 * **After a first start that asked nothing** (the administrator's
 * `[Window] ShowWelcome=false`) nothing is taken in silence, not even the
 * old name: offerLeftOpen() looks for the installation and offerShown
 * raises a bar on top, at every start until it is answered.
 * **Deliberately `--display-name` beats the old nickname**: a name asked
 * for on the command line is explicit, the old one only a better default.
 *
 * **The settings action** is importFrom(): a folder the user picked, or
 * empty to search this machine, asked of ServiceHost::importLegacyInstallation(),
 * which merges, on Core's side (CoreClient::askImportLegacyInstallation()).
 * **Nothing here waits for it**: `importing` is true until the report
 * comes back with importFinished(), so the screen shows the import under way.
 */
class LegacyImportController : public QObject
{
  Q_OBJECT

  Q_PROPERTY( bool available READ isAvailable CONSTANT )
  Q_PROPERTY( bool installationFound READ installationFound NOTIFY detectionChanged )
  Q_PROPERTY( bool importOffered READ importOffered NOTIFY detectionChanged )
  Q_PROPERTY( QString programVersion READ programVersion NOTIFY detectionChanged )
  Q_PROPERTY( QString dataFolderPath READ dataFolderPath NOTIFY detectionChanged )
  Q_PROPERTY( int userCount READ userCount NOTIFY detectionChanged )
  Q_PROPERTY( int groupCount READ groupCount NOTIFY detectionChanged )
  Q_PROPERTY( bool importAtFirstStart READ importAtFirstStart WRITE setImportAtFirstStart NOTIFY importAtFirstStartChanged )
  Q_PROPERTY( bool offerShown READ isOfferShown NOTIFY offerShownChanged )
  Q_PROPERTY( bool importing READ isImporting NOTIFY importingChanged )

public:
  /**
   * @param core_client Reaches Core, whose local profile is prefilled, and ServiceHost, which runs the import; must outlive this controller.
   * @param first_start_search_folder Where the first-start detection looks instead of this machine's usual places; tests pass a fixture folder, production leaves it empty.
   * @param display_name_given True when `--display-name` was given: the first-start prefill keeps that name; the old color and the empty fields still come.
   * @param parent Optional QObject parent.
   * @param own_locations This machine's usual places for the first-start detection; tests give their own, production leaves them null (LegacyInstallationImporter::defaultLocations()).
   */
  explicit LegacyImportController( CoreClient& core_client, const QString& first_start_search_folder = QString(), bool display_name_given = false,
                                   QObject* parent = nullptr, const LegacyInstallationLocations* own_locations = nullptr );

  /** @return True in a desktop build with the legacy bridge. */
  [[nodiscard]] bool isAvailable() const noexcept;

  /** @return True when the first-start detection found an old installation. */
  [[nodiscard]] inline bool installationFound() const noexcept { return m_installationFound; }
  /** @return True when the installation found at first start holds something to import: the first-run screen's row, the import after it. */
  [[nodiscard]] inline bool importOffered() const noexcept { return m_importOffered; }
  /**
   * @param installation What the old installation holds.
   * @param import What LegacyInstallationImporter::toImport() takes of its contacts and groups.
   * @return True when there is a contact or a group the import takes, saved chats, a preset message or a workgroup.
   */
  [[nodiscard]] static bool holdsSomethingToImport( const LegacyInstallation& installation, const LegacyImport& import );
  /** @return The version of the installation found at first start as a person knows it, "5.8.6": the old `[Version] Program` ("5.8.6-1555-p95") without its build and protocol. */
  [[nodiscard]] inline const QString& programVersion() const noexcept { return m_programVersion; }
  /** @return The old data folder the installation found at first start lives in. */
  [[nodiscard]] inline const QString& dataFolderPath() const noexcept { return m_dataFolderPath; }
  /** @return How many contacts the installation found at first start lists. */
  [[nodiscard]] inline int userCount() const noexcept { return m_userCount; }
  /** @return How many groups the installation found at first start lists. */
  [[nodiscard]] inline int groupCount() const noexcept { return m_groupCount; }

  /** @return Whether the contacts and groups are imported once the database opens; on by default when an installation was found. */
  [[nodiscard]] inline bool importAtFirstStart() const noexcept { return m_importAtFirstStart; }
  void setImportAtFirstStart( bool enabled );

  /**
   * @brief Looks for an old installation when a first start that asked nothing left the question open (LocalUserStore::isLegacyImportToOffer()).
   *
   * Nothing there, or nothing to import: the question is closed. Call once, after construction.
   * @param settings The GUI's own instance; must outlive this controller.
   * @param search_folder Where to look instead of this machine's usual places; tests pass one, production leaves it empty.
   */
  void offerLeftOpen( QSettings& settings, const QString& search_folder = QString() );
  /** @return True while the bar asks whether the old contacts and groups come here: until an answer, and not while they come. */
  [[nodiscard]] inline bool isOfferShown() const noexcept { return m_offerOpen && !m_importing; }
  /** @brief The bar's yes: the import runs and its report is a system notification; one that found nothing to read leaves the question open. */
  Q_INVOKABLE void acceptOffer();
  /** @brief The bar's no, for good: the settings' action stays. */
  Q_INVOKABLE void declineOffer();

  /** @return True from an import's start until its report comes back. */
  [[nodiscard]] inline bool isImporting() const noexcept { return m_importing; }

  /**
   * @brief Imports an old installation now -- the settings action.
   * @param folder A local path or a `file:` URL (a FolderDialog's selectedFolder) of the old executable's or data folder; empty searches this machine.
   *
   * Ignored while an import is under way. Its report comes back with importFinished().
   * @note The report is the LegacyImportReport as a map (found, error, settingsFilePath, programVersion, usersAdded, usersAlreadyKnown, groupsAdded, groupsAlreadyKnown, refusedGroups, profileUpdated, beehostsCopied, downloadFolderImported, circlesImported, workgroupsLeftOut, circlesShortened, circlesRefused, groupUsersByCircle) plus "summary", one translated sentence for the screen.
   */
  Q_INVOKABLE void importFrom( const QString& folder );

signals:
  void detectionChanged();
  void importAtFirstStartChanged();
  void importingChanged();
  void offerShownChanged();
  /** @brief The report of importFrom(), as a map (see importFrom()). */
  void importFinished( const QVariantMap& report );
  /** @brief The first-start import ran (report as importFrom() returns it); also raised as a system notification. */
  void firstStartImportFinished( const QVariantMap& report );
  /** @brief An import found the old user list grouped by workgroup: the Users list is grouped by circle (UserCircleSectionModel), never ungrouped by one. */
  void groupUsersByCircleImported();

private:
  void detectForFirstStart( const QString& search_folder, bool display_name_given, const LegacyInstallationLocations* given_locations );
  void setImporting( bool importing );
  void closeOffer();
  /** @brief The installation findSettings() finds, its facts kept for the screens; nullptr when there is none or it cannot be read. */
  [[nodiscard]] std::shared_ptr<LegacyInstallation> detect( const QString& search_folder, const LegacyInstallationLocations* given_locations );
  /** @brief The import of what the detection found, its report raised as a system notification. */
  void importDetected( std::function<void( const QVariantMap& report )> then );
  /** @brief An import's report is back: no longer importing, the circles' grouping announced; the report as a map. */
  [[nodiscard]] QVariantMap finish( const LegacyImportReport& report );
  void onNetworkReady( bool started_successfully );

  /** @brief The saved chats of an import, stored after its report: says in the snackbar what reached the Archive. */
  void onChatArchivesImported( const ChatArchiveImportResult& result );
  [[nodiscard]] QString archiveSummaryOf( const ChatArchiveImportResult& result, bool translate ) const;
  [[nodiscard]] QVariantMap reportToMap( const LegacyImportReport& report ) const;
  /**
   * @brief The report in one paragraph: translated for the screen, or in English for the notification's log and console line.
   *
   * **Made twice by the same code** (words()): its sentences nest translated plurals in their
   * arguments, which no single source can carry; the interface layer is the translation's edge.
   */
  [[nodiscard]] QString summaryOf( const LegacyImportReport& report, bool translate ) const;
  /** @brief source translated (with count for a plural), or the English source with %n the count. */
  [[nodiscard]] QString words( const char* source, bool translate, int count = -1 ) const;

  CoreClient& m_coreClient;
  bool m_installationFound{ false };
  bool m_importOffered{ false };
  QString m_programVersion;
  QString m_dataFolderPath;
  QString m_searchFolder; /**< Where the first-start detection looked: what its import searches again; empty for this machine's places. */
  int m_userCount{ 0 };
  int m_groupCount{ 0 };
  bool m_importAtFirstStart{ false };
  bool m_importing{ false };
  bool m_offerOpen{ false };
  QSettings* mp_settings{ nullptr }; /**< offerLeftOpen()'s. */
};

#endif // MM_LEGACYIMPORTCONTROLLER_H
