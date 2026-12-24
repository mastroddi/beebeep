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

#ifndef MM_RCKEYS_H
#define MM_RCKEYS_H

#include "RcKey.h"
#include "RcParameterSection.h"

#include <QStringView>

#include <span>

/**
 * @namespace RcKeys
 * @brief Every key of beebeep.rc a reader of this version takes: the one list the readers, the template and the log use.
 *
 * Two families are not listed key by key, since their keys are another
 * list's: the named parameters, each store's parameterNames() in its own
 * section (parameterSections(): [Scaling], [Groups], [Networks],
 * [ConnectionTest], [Console], [Diagnostics], [Plugins], [Messages]), and
 * a plugin's own `[Plugins/<id>]`, whose keys the plugin chooses
 * (PluginHost::settingForSession()). isKnown() answers for them too.
 */
namespace RcKeys
{

inline constexpr RcKey c_policyVersion{ "Policy", "Version" };
inline constexpr RcKey c_dataFolderPath{ "DataFolder", "Path" };
inline constexpr RcKey c_pluginsEnabled{ "Plugins", "Enabled" };
inline constexpr RcKey c_pluginsDisabledCategories{ "Plugins", "DisabledCategories" };
inline constexpr RcKey c_pluginsAllowScreenCapture{ "Plugins", "AllowScreenCapture" };
inline constexpr RcKey c_pluginsAllowUnsigned{ "Plugins", "AllowUnsigned" };
inline constexpr RcKey c_pluginsAllowExternal{ "Plugins", "AllowExternal" };
inline constexpr RcKey c_pluginsDataFolderFirst{ "Plugins", "DataFolderFirst" };
inline constexpr RcKey c_hostsIgnoreUserFile{ "HostsFile", "IgnoreUserFile" };
inline constexpr RcKey c_hostsAcceptOnlyFromListed{ "HostsFile", "AcceptOnlyFromListed" };
inline constexpr RcKey c_hostsAnnounceOnlyToListed{ "HostsFile", "AnnounceOnlyToListed" };
inline constexpr RcKey c_networkSearchBeyondOwnNetwork{ "Network", "SearchBeyondOwnNetwork" };
inline constexpr RcKey c_networkMinimumPasswordProtection{ "Network", "MinimumPasswordProtection" };
inline constexpr RcKey c_networkPasswordHoldersAreContacts{ "Network", "PasswordHoldersAreContacts" };
inline constexpr RcKey c_officeLocked{ "Office", "Locked" };
inline constexpr RcKey c_circlesNames{ "Circles", "Names" };
inline constexpr RcKey c_publicAnnouncementsHearPeopleNearby{ "PublicAnnouncements", "HearPeopleNearby" };
inline constexpr RcKey c_publicAnnouncementsShowBusinesses{ "PublicAnnouncements", "ShowBusinesses" };
inline constexpr RcKey c_publicAnnouncementsHearSos{ "PublicAnnouncements", "HearSos" };
inline constexpr RcKey c_bluetoothEnabled{ "Bluetooth", "Enabled" };
inline constexpr RcKey c_securityAlwaysDeleteSecurely{ "Security", "AlwaysDeleteSecurely" };
inline constexpr RcKey c_securityAutoAcceptKeyChanges{ "Security", "AutoAcceptKeyChanges" };
inline constexpr RcKey c_updatesCheck{ "Updates", "Check" };
inline constexpr RcKey c_updatesSource{ "Updates", "Source" };
inline constexpr RcKey c_catalogueFetch{ "Catalogue", "Fetch" };
inline constexpr RcKey c_catalogueSource{ "Catalogue", "Source" };
inline constexpr RcKey c_crashReportNotice{ "CrashReport", "Notice" };
inline constexpr RcKey c_windowStartAtLogin{ "Window", "StartAtLogin" };
inline constexpr RcKey c_windowStart{ "Window", "Start" };
inline constexpr RcKey c_windowShowWelcome{ "Window", "ShowWelcome" };
inline constexpr RcKey c_chatWindowsEnabled{ "ChatWindows", "Enabled" };
inline constexpr RcKey c_chatWindowsEveryChat{ "ChatWindows", "EveryChat" };
inline constexpr RcKey c_presenceAwayAfterMinutes{ "Presence", "AwayAfterMinutes" };
inline constexpr RcKey c_notificationsBeepSound{ "Notifications", "BeepSound" };
inline constexpr RcKey c_notificationsFlashWindow{ "Notifications", "FlashWindow" };
inline constexpr RcKey c_notificationsShowWindow{ "Notifications", "ShowWindow" };
inline constexpr RcKey c_notificationsNewMessagesBar{ "Notifications", "NewMessagesBar" };
inline constexpr RcKey c_fileTransferAllowedExtensions{ "FileTransfer", "AllowedExtensions" };
inline constexpr RcKey c_screenshotEnabled{ "Screenshot", "Enabled" };
inline constexpr RcKey c_chatVoiceMessages{ "Chat", "VoiceMessages" };
inline constexpr RcKey c_chatKeepMessages{ "Chat", "KeepMessages" };
inline constexpr RcKey c_beepSend{ "BEEP", "Send" };
inline constexpr RcKey c_identityDisplayNameSource{ "Identity", "DisplayNameSource" };
inline constexpr RcKey c_identityAllowDisplayNameChange{ "Identity", "AllowDisplayNameChange" };
inline constexpr RcKey c_identityFullNameOrder{ "Identity", "FullNameOrder" };
inline constexpr RcKey c_appearanceTextSize{ "Appearance", "TextSize" };
inline constexpr RcKey c_appearanceAlwaysShowSearch{ "Appearance", "AlwaysShowSearch" };
inline constexpr RcKey c_appearanceArchiveInSideBar{ "Appearance", "ArchiveInSideBar" };
inline constexpr RcKey c_appearanceBeepInSideBar{ "Appearance", "BeepInSideBar" };
inline constexpr RcKey c_usersFilter{ "Users", "Filter" };
inline constexpr RcKey c_usersSort{ "Users", "Sort" };
inline constexpr RcKey c_usersShowPhotos{ "Users", "ShowPhotos" };
inline constexpr RcKey c_usersCompactList{ "Users", "CompactList" };
inline constexpr RcKey c_usersShowDeviceNames{ "Users", "ShowDeviceNames" };
inline constexpr RcKey c_usersJustFoundMinutes{ "Users", "JustFoundMinutes" };

/** @brief The section whose keys are MessageChangeConfigStore::parameterNames(). */
inline constexpr char c_messagesSection[] = "Messages";

/** @brief A plugin's own section is this followed by its id; it takes any key. */
inline constexpr char c_pluginSectionPrefix[] = "Plugins/";

/** @brief The sections of named parameters, each with its store's names: [Scaling], [Groups], [Networks], [ConnectionTest], [Console], [Diagnostics], [Plugins], [Messages]. */
[[nodiscard]] std::span<const RcParameterSection> parameterSections() noexcept;

/** @brief The section a named parameter belongs in; empty for a name no store takes. */
[[nodiscard]] QString parameterSectionOf( const QString& name );

/** @brief Every key listed one by one, in the order the template shows them. */
[[nodiscard]] std::span<const RcKey> all() noexcept;

/**
 * @brief Whether a reader of this version takes section's key: a listed one, a `[Messages]` number or any key of a `[Plugins/<id>]`.
 *
 * Without regard to case, as QSettings reads an ini file on Windows.
 */
[[nodiscard]] bool isKnown( QStringView section, QStringView key );

} // namespace RcKeys

#endif // MM_RCKEYS_H
