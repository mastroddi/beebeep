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

#include "LegacyRcKeys.h"
#include "RcKeys.h"

namespace
{
// Generated from the 5.x Settings.cpp, then kept by hand: each verdict is
// a decision. A check outside the build holds this list to the 5.x source
// and to the settings reference's table, so neither drifts.
constexpr LegacyRcKey c_keys[]{
  // The rc's own keys (loadRcFile())
  { "Groups", "TrustSystemAccount", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "EnableSaveData", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "BeeBEEP", "UseConfigurationFileIni", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "BeeBEEP", "BroadcastOnlyToHostsIni", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::HostsAnnounceOnlyToListed, "false" },
  { "BeeBEEP", "AllowOnlyHostAddressesFromHostsIni", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::HostsAcceptOnlyFromListed, "false" },
  { "BeeBEEP", "UseOnlyMulticast", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "BroadcastPort", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "36475" },
  { "BeeBEEP", "DefaultListenerPort", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "6475" },
  { "BeeBEEP", "DefaultFileTransferPort", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "6476" },
  { "BeeBEEP", "SaveDataInDocumentsFolder", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "SaveDataInUserApplicationFolder", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "BeeBEEP", "AllowMultipleInstances", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "DataFolderPath", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::DataFolderPath, "" },
  { "BeeBEEP", "BackupFolderPath", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "" },
  { "BeeBEEP", "AddAccountNameToDataFolder", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::DataFolderAppendAccount, "false" },
  { "BeeBEEP", "AddNicknameToDataFolder", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "UseMulticastDns", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, nullptr },
  { "BeeBEEP", "PreventMultipleConnectionsFromSingleHostAddress", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "BeeBEEP", "PreferredSubnets", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "" },
  { "BeeBEEP", "UseIPv6", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "UseKeepAliveOptionInSocket", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "MulticastGroupAddress", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "" },
  { "BeeBEEP", "EnableChatWithAllUsers", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::BeepSend, "true" },
  { "BeeBEEP", "UseHive", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "UseHostnameForDefaultUsername", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "DisableFileTransfer", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "DisableFileSharing", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "DisableSendFolder", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "DisableDesktopSharing", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "DisableSendMessage", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "DisableVoiceMessages", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::ChatVoiceMessages, "false" },
  { "BeeBEEP", "UseEasyConnection", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::WindowShowWelcome, "false" },
  { "BeeBEEP", "UseClassroomConfiguration", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "UseCompactDataSaving", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "BeeBEEP", "StartMinimized", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "Signature", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "", true },
  { "BeeBEEP", "UseOnlyTextEmoticons", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "DisablePrivateChats", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "DisableMulticast", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "UserRecognitionMethod", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "-1" },
  { "BeeBEEP", "AllowAddMembersToGroup", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "true" },
  { "BeeBEEP", "AllowRemoveMembersFromGroup", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "true" },
  { "BeeBEEP", "AllowEditNickname", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::IdentityAllowNameChange, "true" },
  { "BeeBEEP", "DisableCreateMessage", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "DisableMenuSettings", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "ClearCacheAfterDays", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "96" },
  { "BeeBEEP", "RemovePartiallyDownloadedFilesAfterDays", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "5" },
  { "BeeBEEP", "CheckUserConnectedFromDatagramIp", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "EnableReceivingHelpMessages", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "SkipLocalHardwareAddresses", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "" },
  { "BeeBEEP", "DisableEncryptedConnections", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "AllowNotEncryptedConnectionsAlso", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "AllowEncryptedConnectionsAlso", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "BeeBEEP", "UseUserFullName", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::IdentityFullName, "false" },
  { "BeeBEEP", "AppendHostNameToUserName", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::UsersShowDeviceNames, "false" },
  { "BeeBEEP", "DisableConnectionSocketDataCompression", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "BeeBEEP", "AllowedFileExtensionsInFileTransfer", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::FileTransferAllowedExtensions, "" },
  { "BeeBEEP", "ConnectionKeyExchangeMethod", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "0" },
  // The user's keys an rc overruled (loadCommonSettings())
  { "Chat", "Font", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "" },
  { "Chat", "FontColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Chat", "DefaultChatBackgroundColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Chat", "CompactMessage", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Chat", "ShowMessageDatestamp", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Chat", "ShowMessageTimestamp", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Chat", "BeepOnNewMessageArrived", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "true" },
  { "Chat", "DisableBeepInUserStatusBusy", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "Chat", "EnableBeepInActiveWindow", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "Chat", "UseHtmlTags", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Chat", "UseClickableLinks", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Chat", "MessageHistorySize", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "10" },
  { "Chat", "ShowEmoticons", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "true" },
  { "Chat", "ShowMessagesGroupByUsers", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Chat", "MessageFilter", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Chat", "ShowOnlyMessagesInDefaultChat", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Chat", "MaxMessagesToShow", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Chat", "ImagePreviewHeight", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "160" },
  { "Chat", "UseKeyReturnToSendMessage", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "true" },
  { "Chat", "UseYourNameInsteadOfYou", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Chat", "ClearAllReadMessages", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Chat", "UseColoredUserNames", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Chat", "DefaultUserNameColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "" },
  { "Chat", "ActiveWindowOpacityLevel", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "100" },
  { "Chat", "InactiveWindowOpacityLevel", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Chat", "BackgroundColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Chat", "DefaultTextColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Chat", "SystemTextColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Chat", "EnableDefaultChatNotifications", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Chat", "EnableVisualNotificationsInChatWindow", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Chat", "UseMessageTimestampWithAP", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Chat", "QuoteBackgroundColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Chat", "QuoteTextColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Chat", "CloseOnSendingMessage", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "0" },
  { "Chat", "DisableTabInEditBox", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "User", "RecognitionMethod", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "0" },
  { "User", "AutoAwayStatus", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::PresenceAwayOn, "false" },
  { "User", "UserAwayTimeout", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::PresenceAwayTimeout, "10" },
  { "User", "SaveUsers", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "User", "MaxStatusDescriptionInList", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "10" },
  { "User", "PresetMessages", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, nullptr },
  { "User", "MaxDaysOfUserInactivity", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "31" },
  { "User", "RemoveInactiveUsers", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "true" },
  { "Gui", "MainBarIconSize", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "AvatarIconSize", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "ResetWindowGeometryAtStartup", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "SaveGeometryOnExit", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "Language", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "KeyEscapeMinimizeInTray", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "MinimizeInTray", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "true" },
  { "Gui", "CloseMinimizeInTray", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "true" },
  { "Gui", "StayOnTop", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "RaiseOnNewMessageArrived", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "RaiseMainWindowOnNewMessageArrived", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::NotificationsShowWindow, "false" },
  { "Gui", "AlwaysShowFileTransferProgress", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "AlwaysOpenChatOnNewMessageArrived", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "LoadOnTrayAtStartup", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::WindowStartTray, "false" },
  { "Gui", "ShowNotificationOnTray", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "true" },
  { "Gui", "ShowOnlyMessageNotificationOnTray", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "ShowNotificationOnTrayTimeout", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "10000" },
  { "Gui", "ShowChatMessageOnTray", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "Gui", "TextSizeInChatMessagePreviewOnTray", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "40" },
  { "Gui", "ShowFileTransferCompletedOnTray", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "ChatAutoSave", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "TickIntervalChatAutoSave", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "61" },
  { "Gui", "ChatSaveUnsentMessages", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "ChatMaxLineSaved", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "9000" },
  { "Gui", "ChatSaveFileTransfers", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "ChatSaveSystemMessages", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "ShowChatToolbar", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "ShowOnlyOnlineUsers", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::UsersFilter, "false" },
  { "Gui", "ShowUserPhoto", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::UsersShowPhotos, "true" },
  { "Gui", "ShowVCardOnRightClick", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "ShowEmoticonMenu", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "ShowPresetMessages", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "Gui", "EmoticonSizeInEdit", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "16" },
  { "Gui", "EmoticonSizeInChat", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "EmoticonSizeInMenu", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "24" },
  { "Gui", "EmoticonsInRecentMenu", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "48" },
  { "Gui", "UseFontEmoticons", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "UseHighResolutionEmoticons", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "ShowMinimizedAtStartup", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::WindowStartMinimized, "false" },
  { "Gui", "PromptOnCloseEvent", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "ShowUserStatusBackgroundColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "ShowUserStatusDescription", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "Shortcuts", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "" },
  { "Gui", "UseShortcuts", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "Gui", "UseNativeFileDialogs", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "ShowActivitiesTimestamp", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "HomeBackgroundColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "UserListBackgroundColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "ChatListBackgroundColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "GroupListBackgroundColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "SavedChatListBackgroundColor", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "UsePreviewFileDialog", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "PreviewFileDialogImageSize", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "200" },
  { "Gui", "UserSortingMode", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::UsersSort, "0" },
  { "Gui", "SortUsersAscending", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "ShowChatTextInModeRTL", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "PlayBuzzSound", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "AlwaysOpenNewFloatingChat", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::ChatWindowsEveryChat, nullptr },
  // Its false is 5.x's own default, written for everybody: in an rc it cannot tell an administrator's choice from a copied file.
  { "Gui", "ShowChatsInOneWindow", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "IconSourcePath", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "" },
  { "Gui", "EmoticonSourcePath", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "" },
  { "Gui", "MaxChatsToOpenAfterSendingMessage", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "6" },
  { "Gui", "ShowUsersOnConnection", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "ShowChatsOnConnection", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "HideEmptyChatsInList", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "EnableMaximizeButton", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "ShowUsersInWorkgroups", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "ShowUserFirstNameFirstInFullName", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Gui", "ResetMinimumWidthForStyle", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "CreateTextCodeAsFile", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Gui", "CreateTextCodeAsTemporaryFile", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Gui", "CreateTextCodeFileSuffix", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, nullptr },
  { "Tools", "LogToFile", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Tools", "MaxLogLines", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "5000" },
  { "Tools", "UseSpellChecker", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "true" },
  { "Tools", "UseWordCompleter", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Tools", "SearchForNewVersionAtStartup", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::UpdatesCheck, "true" },
  { "Tools", "SendAnonymousUsageStatistics", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Misc", "TickIntervalCheckIdle", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "13" },
  { "Misc", "TickIntervalCheckNetwork", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "5" },
  { "Misc", "TickIntervalBroadcasting", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "0" },
  { "Misc", "ListenerPort", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "6475" },
  { "Misc", "ConnectionActivityTimeout_ms", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "21000" },
  { "Misc", "MessageNotReceivedTimeout_ms", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "7000" },
  { "Misc", "WritingTimeout_ms", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "3000" },
  { "Misc", "TickIntervalConnectionTimeout", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "16" },
  { "Misc", "UseLowDelayOptionOnSocket", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Misc", "DelayConnectionAtStartup_ms", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "5000" },
  { "Misc", "DelayContactUsers_ms", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "9000" },
  { "Misc", "SendOfflineMessagesToDefaultChat", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Misc", "ClearCacheAfterDays", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "96" },
  { "Misc", "RemovePartiallyDownloadedFilesAfterDays", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "5" },
  { "Network", "UserPathList", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "" },
  { "Network", "LocalSubnetForced", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "" },
  { "Network", "Workgroups", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::CirclesNames, "" },
  { "Network", "AcceptConnectionsOnlyFromWorkgroups", LegacyRcKey::Verdict::Used, LegacyRcKey::Translation::CirclesFilter, "false" },
  { "Network", "UseMulticastDns", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, nullptr },
  { "Network", "MaxUsersToConnectInATick", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "25" },
  { "Network", "PreventMultipleConnectionsFromSingleHostAddress", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Network", "UseHiveProtocol", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Network", "DisableSystemProxyForConnections", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "true" },
  { "Network", "UseDefaultMulticastGroupAddress", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Network", "BroadcastToOfflineUsers", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "Network", "BroadcastToLocalSubnet", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Network", "IpMulticastTtl", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "4" },
  { "FileShare", "MaxSharedFiles", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "8192" },
  { "FileShare", "MaxSimultaneousDownloads", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "3" },
  { "FileShare", "MaxQueuedDownloads", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "400" },
  { "FileShare", "FileTransferConfirmTimeout", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "30000" },
  { "FileShare", "FileTransferBufferSize", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "65456" },
  { "FileShare", "SetAutomaticFileNameOnSave", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "FileShare", "OverwriteExistingFiles", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "FileShare", "OnExistingFileAction", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, nullptr },
  { "FileShare", "ResumeFileTransfer", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "FileShare", "ConfirmOnDownloadFile", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, nullptr },
  { "FileShare", "DownloadInUserFolder", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "false" },
  { "FileShare", "KeepModificationDateOnFileTransferred", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "Group", "SaveGroups", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "ShareDesktop", "Enable", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, nullptr },
  { "ShareDesktop", "CaptureScreenInterval", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "2100" },
  { "ShareDesktop", "FitToScreen", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "ShareDesktop", "ImageType", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "png" },
  { "ShareDesktop", "ImageQuality", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "20" },
  { "VoiceMessage", "MaxDuration", LegacyRcKey::Verdict::NotUsed, LegacyRcKey::Translation::None, "120" },
  { "VoiceMessage", "UseVoicePlayer", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "true" },
  { "VoiceMessage", "VoiceFileMessageContainer", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "" },
  { "VoiceMessage", "VoiceCodec", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "" },
  { "VoiceMessage", "VoiceSampleRate", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "0" },
  { "VoiceMessage", "VoiceBitRate", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "0" },
  { "VoiceMessage", "VoiceChannels", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "-1" },
  { "VoiceMessage", "VoiceEncodingMode", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "-1" },
  { "VoiceMessage", "VoiceEncodingQuality", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "-1" },
  { "VoiceMessage", "UseCustomVoiceEncoderSettings", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  { "VoiceMessage", "UseSystemVoiceEncoderSettings", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "false" },
  // Written by createDefaultRcFile(), never read back by loadRcFile()
  { "BeeBEEP", "TickIntervalChatAutoSave", LegacyRcKey::Verdict::NoMeaning, LegacyRcKey::Translation::None, "61" },
};
} // anonymous namespace

namespace LegacyRcKeys
{

std::span<const LegacyRcKey> all() noexcept
{
  return c_keys;
}

const LegacyRcKey* find( QStringView section, QStringView key )
{
  for( const LegacyRcKey& entry : c_keys )
  {
    if( section.compare( QLatin1StringView( entry.section ), Qt::CaseInsensitive ) == 0
        && key.compare( QLatin1StringView( entry.key ), Qt::CaseInsensitive ) == 0 )
      return &entry;
  }
  return nullptr;
}

const RcKey* newKey( LegacyRcKey::Translation translation ) noexcept
{
  switch( translation )
  {
  case LegacyRcKey::Translation::None:
    return nullptr;
  case LegacyRcKey::Translation::HostsAnnounceOnlyToListed:
    return &RcKeys::c_hostsAnnounceOnlyToListed;
  case LegacyRcKey::Translation::HostsAcceptOnlyFromListed:
    return &RcKeys::c_hostsAcceptOnlyFromListed;
  case LegacyRcKey::Translation::DataFolderPath:
  case LegacyRcKey::Translation::DataFolderAppendAccount:
    return &RcKeys::c_dataFolderPath;
  case LegacyRcKey::Translation::CirclesNames:
  case LegacyRcKey::Translation::CirclesFilter:
    return &RcKeys::c_circlesNames;
  case LegacyRcKey::Translation::UpdatesCheck:
    return &RcKeys::c_updatesCheck;
  case LegacyRcKey::Translation::FileTransferAllowedExtensions:
    return &RcKeys::c_fileTransferAllowedExtensions;
  case LegacyRcKey::Translation::PresenceAwayOn:
  case LegacyRcKey::Translation::PresenceAwayTimeout:
    return &RcKeys::c_presenceAwayAfterMinutes;
  case LegacyRcKey::Translation::ChatVoiceMessages:
    return &RcKeys::c_chatVoiceMessages;
  case LegacyRcKey::Translation::UsersFilter:
    return &RcKeys::c_usersFilter;
  case LegacyRcKey::Translation::UsersSort:
    return &RcKeys::c_usersSort;
  case LegacyRcKey::Translation::UsersShowPhotos:
    return &RcKeys::c_usersShowPhotos;
  case LegacyRcKey::Translation::UsersShowDeviceNames:
    return &RcKeys::c_usersShowDeviceNames;
  case LegacyRcKey::Translation::WindowShowWelcome:
    return &RcKeys::c_windowShowWelcome;
  case LegacyRcKey::Translation::WindowStartTray:
  case LegacyRcKey::Translation::WindowStartMinimized:
    return &RcKeys::c_windowStart;
  case LegacyRcKey::Translation::BeepSend:
    return &RcKeys::c_beepSend;
  case LegacyRcKey::Translation::IdentityFullName:
    return &RcKeys::c_identityDisplayNameSource;
  case LegacyRcKey::Translation::IdentityAllowNameChange:
    return &RcKeys::c_identityAllowDisplayNameChange;
  case LegacyRcKey::Translation::NotificationsShowWindow:
    return &RcKeys::c_notificationsShowWindow;
  case LegacyRcKey::Translation::ChatWindowsEveryChat:
    return &RcKeys::c_chatWindowsEveryChat;
  }
  return nullptr;
}

} // namespace LegacyRcKeys
