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

#include "CoreStateSettings.h"
#include "Core.h"

CoreStateSettings CoreStateSettings::fromCore( const Core& core )
{
  CoreStateSettings settings;
  settings.m_localProfileConfigured = core.isLocalProfileConfigured();
  settings.m_searchMechanisms = core.searchMechanisms();
  settings.m_useNetworkPassword = core.useNetworkPassword();
  settings.m_networkPasswordOverridden = core.isNetworkPasswordOverridden();
  settings.m_networkPasswordApplied = core.isNetworkPasswordApplied();
  settings.m_officeEnabled = core.isOfficeEnabled();
  settings.m_officeLocked = core.isOfficeLocked();
  settings.m_circlesPaused = core.areCirclesPaused();
  settings.m_minimumPasswordProtection = core.minimumPasswordProtection() ? static_cast<int>( *core.minimumPasswordProtection() ) : -1;
  settings.m_panicModeEnabled = core.panicModeEnabled();
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  settings.m_legacyBridgeEnabled = core.legacyBridgeEnabled();
#endif
  settings.m_downloadFolder = core.downloadFolder();
  settings.m_downloadFolderDefault = core.isDownloadFolderDefault();
  settings.m_useBonjour = core.useBonjour();
  settings.m_bluetoothAlwaysOn = core.isBluetoothAlwaysOnEnabled();
  settings.m_bluetoothRecognisedBy = core.bluetoothRecognisedBy();
  settings.m_hearsPeopleNearby = core.hearsPeopleNearbyOverBluetooth();
  settings.m_deletesSecurely = core.deletesSecurely();
  settings.m_secureDeleteLocked = core.isSecureDeleteLocked();
  settings.m_voiceMessagesLocked = core.isVoiceMessagesLocked();
  settings.m_mayRecordVoiceMessages = core.mayRecordVoiceMessages();
  settings.m_mayBeepSend = core.mayBeepSend();
  settings.m_displayNameLocked = core.isDisplayNameLocked();
  if( core.displayNameRule().source() != DisplayNameRule::Source::Smart )
  {
    settings.m_displayNameSource = DisplayNameRule::sourceWord( core.displayNameRule().source() );
    settings.m_fullNameOrder = DisplayNameRule::orderWord( core.displayNameRule().order() );
  }
  settings.m_hearPeopleNearbyLocked = core.isHearPeopleNearbyLocked();
  settings.m_showsBusinesses = core.showsBusinessesAnnouncements();
  settings.m_showBusinessesLocked = core.isShowBusinessesLocked();
  settings.m_beepDistance = core.beepDistanceOverBluetooth();
  settings.m_beepDistanceLocked = core.isBeepDistanceLocked();
  settings.m_earlierBeeps = core.earlierBeepsOverBluetooth();
  settings.m_earlierBeepsLocked = core.isEarlierBeepsLocked();
  for( const QByteArray& key : core.blockedVenues() )
    settings.m_blockedVenues.append( { key, core.blockedVenueName( key ) } );
  settings.m_preferIPv6 = core.preferIPv6();
  settings.m_profileShareContactsOnly = core.isProfileShareContactsOnly();
  settings.m_statusSharedWithContacts = core.isStatusSharedWithContacts();
  settings.m_ownPresenceStatus = core.ownPresenceStatus();
  settings.m_ownBusyEndsAtUtc = core.ownBusyEndsAtUtc();
  settings.m_awayAfterMinutes = core.awayAfterMinutes();
  settings.m_notificationsEnabled = core.notificationsEnabled();
  settings.m_notificationSoundEnabled = core.notificationSoundEnabled();
  settings.m_beepSound = core.beepSound();
  settings.m_ownBeepFilePath = core.ownBeepFilePath();
  settings.m_windowAlertEnabled = core.windowAlertEnabled();
  settings.m_windowShownOnMessage = core.windowShownOnMessage();
  settings.m_newMessagesBarEnabled = core.newMessagesBarEnabled();
  settings.m_fileTransferPolicy = core.fileTransferPolicy();
  return settings;
}
