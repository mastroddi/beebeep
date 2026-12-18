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

#ifndef MM_CORESTATESETTINGS_H
#define MM_CORESTATESETTINGS_H

#include "BluetoothDefaults.h"
#include "BluetoothRecognisedBy.h"
#include "FileTransferPolicy.h"
#include "PresenceStatus.h"
#include "SearchMechanisms.h"

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QPair>
#include <QString>

class Core;

/**
 * @class CoreStateSettings
 * @brief The choices Core keeps in its settings and its secret store, as the settings screens show them: how to search, the network password, where downloads go, what is shared with whom.
 *
 * One domain of CoreState. The getters keep Core's own names.
 *
 * **Deliberately rebuilt only when told**, not at every publication: each
 * getter of Core behind it reads the settings file. The domain is rebuilt
 * when one of its signals fires, and whenever the interface changes one of
 * these choices (CoreClient marks it). A choice changed from elsewhere with
 * no signal (a console command) shows at the next of these.
 *
 * **Deliberately no secret**: whether a network password is used is here,
 * the password itself never is. A rebuild must not read the secret store
 * (a keychain may wait on its service or ask the person), and a published
 * state is copied and kept freely; the screen that shows the password asks
 * for it (CoreClient::askNetworkPassword()).
 */
class CoreStateSettings
{
public:
  CoreStateSettings() = default;

  /** @brief Reads Core as it is now. */
  [[nodiscard]] static CoreStateSettings fromCore( const Core& core );

  /** @brief Core::isLocalProfileConfigured(). */
  [[nodiscard]] inline bool isLocalProfileConfigured() const noexcept;

  /** @brief Core::searchMechanisms(). */
  [[nodiscard]] inline const SearchMechanisms& searchMechanisms() const noexcept;

  /** @brief Core::useNetworkPassword(). */
  [[nodiscard]] inline bool useNetworkPassword() const noexcept;

  /** @brief Core::isNetworkPasswordOverridden(). */
  [[nodiscard]] inline bool isNetworkPasswordOverridden() const noexcept;

  /** @brief Core::isNetworkPasswordApplied(): its own switch and Office's master, or the override. */
  [[nodiscard]] inline bool isNetworkPasswordApplied() const noexcept;

  /** @brief Core::isOfficeEnabled(). */
  [[nodiscard]] inline bool isOfficeEnabled() const noexcept;

  /** @brief Core::isOfficeLocked(). */
  [[nodiscard]] inline bool isOfficeLocked() const noexcept;

  /** @brief Core::areCirclesPaused(). */
  [[nodiscard]] inline bool areCirclesPaused() const noexcept;

  /** @brief Core::minimumPasswordProtection(), as an int: -1 for none, else SmartPasswordProtection::Level. */
  [[nodiscard]] inline int minimumPasswordProtection() const noexcept;

  /** @brief Core::panicModeEnabled(). */
  [[nodiscard]] inline bool panicModeEnabled() const noexcept;

  /** @brief Core::legacyBridgeEnabled(); false in a build without the 5.x bridge. */
  [[nodiscard]] inline bool legacyBridgeEnabled() const noexcept;

  /** @brief Core::downloadFolder(). */
  [[nodiscard]] inline const QString& downloadFolder() const noexcept;

  /** @brief Core::isDownloadFolderDefault(). */
  [[nodiscard]] inline bool isDownloadFolderDefault() const noexcept;

  /** @brief Core::useBonjour(). */
  [[nodiscard]] inline bool useBonjour() const noexcept;

  /** @brief Core::isBluetoothAlwaysOnEnabled(). */
  [[nodiscard]] inline bool isBluetoothAlwaysOnEnabled() const noexcept;

  /** @brief Core::bluetoothRecognisedBy(). */
  [[nodiscard]] inline BluetoothRecognisedBy bluetoothRecognisedBy() const noexcept;

  /** @brief Core::hearsPeopleNearbyOverBluetooth(). */
  [[nodiscard]] inline bool hearsPeopleNearbyOverBluetooth() const noexcept;

  /** @brief Core::deletesSecurely(). */
  [[nodiscard]] inline bool deletesSecurely() const noexcept;

  /** @brief Core::isSecureDeleteLocked(). */
  [[nodiscard]] inline bool isSecureDeleteLocked() const noexcept;

  /** @brief Core::isVoiceMessagesLocked(). */
  [[nodiscard]] inline bool isVoiceMessagesLocked() const noexcept;

  /** @brief Core::mayRecordVoiceMessages(). */
  [[nodiscard]] inline bool mayRecordVoiceMessages() const noexcept;

  /** @brief Core::mayBeepSend(). */
  [[nodiscard]] inline bool mayBeepSend() const noexcept;

  /** @brief Core::isDisplayNameLocked(). */
  [[nodiscard]] inline bool isDisplayNameLocked() const noexcept;

  /** @brief The rule's source word (DisplayNameRule::sourceWord()), empty while the name is the person's. */
  [[nodiscard]] inline const QString& displayNameSource() const noexcept;

  /** @brief The rule's order word (DisplayNameRule::orderWord()), empty while the name is the person's. */
  [[nodiscard]] inline const QString& fullNameOrder() const noexcept;

  /** @brief Core::isHearPeopleNearbyLocked(). */
  [[nodiscard]] inline bool isHearPeopleNearbyLocked() const noexcept;

  /** @brief Core::showsBusinessesAnnouncements(). */
  [[nodiscard]] inline bool showsBusinessesAnnouncements() const noexcept;

  /** @brief Core::isShowBusinessesLocked(). */
  [[nodiscard]] inline bool isShowBusinessesLocked() const noexcept;

  /** @brief Core::beepDistanceOverBluetooth(): "Near", "Normal", "Far", or empty for another number. */
  [[nodiscard]] inline const QString& beepDistanceOverBluetooth() const noexcept;

  /** @brief Core::isBeepDistanceLocked(). */
  [[nodiscard]] inline bool isBeepDistanceLocked() const noexcept;

  /** @brief Core::earlierBeepsOverBluetooth(). */
  [[nodiscard]] inline int earlierBeepsOverBluetooth() const noexcept;

  /** @brief Core::isEarlierBeepsLocked(). */
  [[nodiscard]] inline bool isEarlierBeepsLocked() const noexcept;

  /** @brief Core::blockedVenues(), each with its Core::blockedVenueName(), in the order blocked. */
  [[nodiscard]] inline const QList<QPair<QByteArray, QString>>& blockedVenues() const noexcept;

  /** @brief Core::preferIPv6(). */
  [[nodiscard]] inline bool preferIPv6() const noexcept;

  /** @brief Core::isProfileShareContactsOnly(). */
  [[nodiscard]] inline bool isProfileShareContactsOnly() const noexcept;

  /** @brief Core::isStatusSharedWithContacts(). */
  [[nodiscard]] inline bool isStatusSharedWithContacts() const noexcept;

  /** @brief Core::ownPresenceStatus(). */
  [[nodiscard]] inline PresenceStatus ownPresenceStatus() const noexcept;

  /** @brief Core::ownBusyEndsAtUtc(): invalid unless Busy with an end. */
  [[nodiscard]] inline const QDateTime& ownBusyEndsAtUtc() const noexcept;

  /** @brief Core::awayAfterMinutes(): 0 never Away. */
  [[nodiscard]] inline int awayAfterMinutes() const noexcept;


  /** @brief Core::notificationsEnabled(). */
  [[nodiscard]] inline bool notificationsEnabled() const noexcept;

  /** @brief Core::notificationSoundEnabled(). */
  [[nodiscard]] inline bool notificationSoundEnabled() const noexcept;

  /** @brief Core::beepSound(): one of BeepSoundNames. */
  [[nodiscard]] inline const QString& beepSound() const noexcept;

  /** @brief Core::ownBeepFilePath(): where the own beep's copy is, there or not. */
  [[nodiscard]] inline const QString& ownBeepFilePath() const noexcept;

  /** @brief Core::windowAlertEnabled(). */
  [[nodiscard]] inline bool windowAlertEnabled() const noexcept;
  /** @brief Core::windowShownOnMessage(). */
  [[nodiscard]] inline bool windowShownOnMessage() const noexcept;
  /** @brief Core::newMessagesBarEnabled(). */
  [[nodiscard]] inline bool newMessagesBarEnabled() const noexcept;

  /** @brief Core::fileTransferPolicy(): set once before the interface attaches, so it travels with the first state. */
  [[nodiscard]] inline const FileTransferPolicy& fileTransferPolicy() const noexcept;

private:
  bool m_localProfileConfigured{ false };
  SearchMechanisms m_searchMechanisms;
  bool m_useNetworkPassword{ false };
  bool m_networkPasswordOverridden{ false };
  bool m_networkPasswordApplied{ false };
  bool m_officeEnabled{ true };
  bool m_officeLocked{ false };
  bool m_circlesPaused{ false };
  int m_minimumPasswordProtection{ -1 };
  bool m_panicModeEnabled{ false };
  bool m_legacyBridgeEnabled{ false };
  QString m_downloadFolder;
  bool m_downloadFolderDefault{ true };
  bool m_useBonjour{ false };
  bool m_bluetoothAlwaysOn{ false };
  BluetoothRecognisedBy m_bluetoothRecognisedBy{ BluetoothDefaults::c_recognisedByDefault };
  bool m_hearsPeopleNearby{ true };
  bool m_deletesSecurely{ true };
  bool m_secureDeleteLocked{ false };
  bool m_voiceMessagesLocked{ false };
  bool m_mayRecordVoiceMessages{ true };
  bool m_mayBeepSend{ true };
  bool m_displayNameLocked{ false };
  QString m_displayNameSource;
  QString m_fullNameOrder;
  bool m_hearPeopleNearbyLocked{ false };
  bool m_showsBusinesses{ false };
  bool m_showBusinessesLocked{ false };
  QString m_beepDistance;
  bool m_beepDistanceLocked{ false };
  int m_earlierBeeps{ 10 };
  bool m_earlierBeepsLocked{ false };
  QList<QPair<QByteArray, QString>> m_blockedVenues;
  bool m_preferIPv6{ false };
  bool m_profileShareContactsOnly{ true };
  bool m_statusSharedWithContacts{ true };
  PresenceStatus m_ownPresenceStatus{ PresenceStatus::Available };
  QDateTime m_ownBusyEndsAtUtc;
  int m_awayAfterMinutes{ 10 };
  bool m_notificationsEnabled{ true };
  bool m_notificationSoundEnabled{ true };
  QString m_beepSound;
  QString m_ownBeepFilePath;
  bool m_windowAlertEnabled{ true };
  bool m_windowShownOnMessage{ false };
  bool m_newMessagesBarEnabled{ false };
  FileTransferPolicy m_fileTransferPolicy;
};

inline bool CoreStateSettings::isLocalProfileConfigured() const noexcept { return m_localProfileConfigured; }
inline const SearchMechanisms& CoreStateSettings::searchMechanisms() const noexcept { return m_searchMechanisms; }
inline bool CoreStateSettings::useNetworkPassword() const noexcept { return m_useNetworkPassword; }
inline bool CoreStateSettings::isNetworkPasswordOverridden() const noexcept { return m_networkPasswordOverridden; }
inline bool CoreStateSettings::isNetworkPasswordApplied() const noexcept { return m_networkPasswordApplied; }
inline bool CoreStateSettings::isOfficeEnabled() const noexcept { return m_officeEnabled; }
inline bool CoreStateSettings::isOfficeLocked() const noexcept { return m_officeLocked; }
inline bool CoreStateSettings::areCirclesPaused() const noexcept { return m_circlesPaused; }
inline int CoreStateSettings::minimumPasswordProtection() const noexcept { return m_minimumPasswordProtection; }
inline bool CoreStateSettings::panicModeEnabled() const noexcept { return m_panicModeEnabled; }
inline bool CoreStateSettings::legacyBridgeEnabled() const noexcept { return m_legacyBridgeEnabled; }
inline const QString& CoreStateSettings::downloadFolder() const noexcept { return m_downloadFolder; }
inline bool CoreStateSettings::isDownloadFolderDefault() const noexcept { return m_downloadFolderDefault; }
inline bool CoreStateSettings::useBonjour() const noexcept { return m_useBonjour; }
inline bool CoreStateSettings::isBluetoothAlwaysOnEnabled() const noexcept { return m_bluetoothAlwaysOn; }
inline BluetoothRecognisedBy CoreStateSettings::bluetoothRecognisedBy() const noexcept { return m_bluetoothRecognisedBy; }
inline bool CoreStateSettings::hearsPeopleNearbyOverBluetooth() const noexcept { return m_hearsPeopleNearby; }
inline bool CoreStateSettings::deletesSecurely() const noexcept { return m_deletesSecurely; }
inline bool CoreStateSettings::isSecureDeleteLocked() const noexcept { return m_secureDeleteLocked; }
inline bool CoreStateSettings::isVoiceMessagesLocked() const noexcept { return m_voiceMessagesLocked; }
inline bool CoreStateSettings::mayRecordVoiceMessages() const noexcept { return m_mayRecordVoiceMessages; }
inline bool CoreStateSettings::mayBeepSend() const noexcept { return m_mayBeepSend; }
inline bool CoreStateSettings::isDisplayNameLocked() const noexcept { return m_displayNameLocked; }
inline const QString& CoreStateSettings::displayNameSource() const noexcept { return m_displayNameSource; }
inline const QString& CoreStateSettings::fullNameOrder() const noexcept { return m_fullNameOrder; }
inline bool CoreStateSettings::isHearPeopleNearbyLocked() const noexcept { return m_hearPeopleNearbyLocked; }
inline bool CoreStateSettings::showsBusinessesAnnouncements() const noexcept { return m_showsBusinesses; }
inline bool CoreStateSettings::isShowBusinessesLocked() const noexcept { return m_showBusinessesLocked; }
inline const QString& CoreStateSettings::beepDistanceOverBluetooth() const noexcept { return m_beepDistance; }
inline bool CoreStateSettings::isBeepDistanceLocked() const noexcept { return m_beepDistanceLocked; }
inline int CoreStateSettings::earlierBeepsOverBluetooth() const noexcept { return m_earlierBeeps; }
inline bool CoreStateSettings::isEarlierBeepsLocked() const noexcept { return m_earlierBeepsLocked; }
inline const QList<QPair<QByteArray, QString>>& CoreStateSettings::blockedVenues() const noexcept { return m_blockedVenues; }
inline bool CoreStateSettings::preferIPv6() const noexcept { return m_preferIPv6; }
inline bool CoreStateSettings::isProfileShareContactsOnly() const noexcept { return m_profileShareContactsOnly; }
inline bool CoreStateSettings::isStatusSharedWithContacts() const noexcept { return m_statusSharedWithContacts; }
inline PresenceStatus CoreStateSettings::ownPresenceStatus() const noexcept { return m_ownPresenceStatus; }
inline const QDateTime& CoreStateSettings::ownBusyEndsAtUtc() const noexcept { return m_ownBusyEndsAtUtc; }
inline int CoreStateSettings::awayAfterMinutes() const noexcept { return m_awayAfterMinutes; }
inline bool CoreStateSettings::notificationsEnabled() const noexcept { return m_notificationsEnabled; }
inline bool CoreStateSettings::notificationSoundEnabled() const noexcept { return m_notificationSoundEnabled; }
inline const QString& CoreStateSettings::beepSound() const noexcept { return m_beepSound; }
inline const QString& CoreStateSettings::ownBeepFilePath() const noexcept { return m_ownBeepFilePath; }
inline bool CoreStateSettings::windowAlertEnabled() const noexcept { return m_windowAlertEnabled; }
inline bool CoreStateSettings::windowShownOnMessage() const noexcept { return m_windowShownOnMessage; }
inline bool CoreStateSettings::newMessagesBarEnabled() const noexcept { return m_newMessagesBarEnabled; }
inline const FileTransferPolicy& CoreStateSettings::fileTransferPolicy() const noexcept { return m_fileTransferPolicy; }

#endif // MM_CORESTATESETTINGS_H
