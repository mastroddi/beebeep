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

#include "RcKeys.h"
#include "MessageChangeConfigStore.h"
#include "AnnounceConfigStore.h"
#include "ConnectionTestConfigStore.h"
#include "ConsoleConfigStore.h"
#include "DatabaseConfigStore.h"
#include "DefaultChatConfigStore.h"
#include "StrangerChatConfigStore.h"
#include "DiagnosticsConfigStore.h"
#include "DialConfigStore.h"
#include "NetworkLimitsConfigStore.h"
#include "GossipConfigStore.h"
#include "GroupsConfigStore.h"
#include "KeepaliveConfigStore.h"
#include "MeshConfigStore.h"
#include "NetworkClassifierConfigStore.h"
#include "PluginConfigStore.h"
#include "UpdateConfigStore.h"
#include "WakeConfigStore.h"

#include <algorithm>

namespace
{
constexpr RcKey c_keys[]{
  RcKeys::c_policyVersion,
  RcKeys::c_dataFolderPath,
  RcKeys::c_hostsIgnoreUserFile,
  RcKeys::c_hostsAcceptOnlyFromListed,
  RcKeys::c_hostsAnnounceOnlyToListed,
  RcKeys::c_networkSearchBeyondOwnNetwork,
  RcKeys::c_networkAnnounceOnlyOnPrivateNetworks,
  RcKeys::c_networkMinimumPasswordProtection,
  RcKeys::c_networkOtherPasswordNotice,
  RcKeys::c_circlesNames,
  RcKeys::c_circlesOnEveryNetwork,
  RcKeys::c_publicAnnouncementsHearPeopleNearby,
  RcKeys::c_publicAnnouncementsShowBusinesses,
  RcKeys::c_publicAnnouncementsHearSos,
  RcKeys::c_securityAlwaysDeleteSecurely,
  RcKeys::c_securityAutoAcceptKeyChanges,
  RcKeys::c_fileTransferAllowedExtensions,
  RcKeys::c_screenshotEnabled,
  RcKeys::c_pluginsEnabled,
  RcKeys::c_pluginsDisabledCategories,
  RcKeys::c_pluginsAllowScreenCapture,
  RcKeys::c_pluginsAllowUnsigned,
  RcKeys::c_pluginsAllowExternal,
  RcKeys::c_pluginsDataFolderFirst,
  RcKeys::c_updatesCheck,
  RcKeys::c_updatesSource,
  RcKeys::c_catalogueFetch,
  RcKeys::c_catalogueSource,
  RcKeys::c_crashReportNotice,
  RcKeys::c_windowStartAtLogin,
  RcKeys::c_presenceAwayAfterMinutes,
  RcKeys::c_notificationsBeepSound,
};

// The sections of named parameters, each store's names in its own: as
// each store reads beebeep6.ini. [Scaling] is shared by ten stores.
constexpr RcParameterSection c_parameterSections[]{
  { "Scaling", &GossipConfigStore::parameterNames },
  { "Scaling", &KeepaliveConfigStore::parameterNames },
  { "Scaling", &DialConfigStore::parameterNames },
  { "Scaling", &NetworkLimitsConfigStore::parameterNames },
  { "Scaling", &AnnounceConfigStore::parameterNames },
  { "Scaling", &DefaultChatConfigStore::parameterNames },
  { "Scaling", &StrangerChatConfigStore::parameterNames },
  { "Scaling", &MeshConfigStore::parameterNames },
  { "Scaling", &WakeConfigStore::parameterNames },
  { "Scaling", &UpdateConfigStore::parameterNames },
  { "Scaling", &DatabaseConfigStore::parameterNames },
  { "Groups", &GroupsConfigStore::parameterNames },
  { "Networks", &NetworkClassifierConfigStore::parameterNames },
  { "ConnectionTest", &ConnectionTestConfigStore::parameterNames },
  { "Console", &ConsoleConfigStore::parameterNames },
  { "Diagnostics", &DiagnosticsConfigStore::parameterNames },
  { "Plugins", &PluginConfigStore::parameterNames },
  { RcKeys::c_messagesSection, &MessageChangeConfigStore::parameterNames },
};

bool sameWord( QStringView text, const char* word )
{
  return text.compare( QLatin1StringView( word ), Qt::CaseInsensitive ) == 0;
}
} // anonymous namespace

namespace RcKeys
{

std::span<const RcParameterSection> parameterSections() noexcept
{
  return c_parameterSections;
}

QString parameterSectionOf( const QString& name )
{
  for( const RcParameterSection& section : c_parameterSections )
  {
    if( section.names().contains( name ) )
      return QString::fromLatin1( section.section );
  }
  return QString();
}

std::span<const RcKey> all() noexcept
{
  return c_keys;
}

bool isKnown( QStringView section, QStringView key )
{
  if( section.isEmpty() || key.isEmpty() )
    return false;
  for( const RcKey& listed : c_keys )
  {
    if( sameWord( section, listed.section ) && sameWord( key, listed.key ) )
      return true;
  }
  for( const RcParameterSection& parameters : c_parameterSections )
  {
    if( !sameWord( section, parameters.section ) )
      continue;
    const QStringList names = parameters.names();
    if( std::any_of( names.cbegin(), names.cend(), [key]( const QString& name ) { return key.compare( name, Qt::CaseInsensitive ) == 0; } ) )
      return true;
  }
  const QLatin1StringView plugin_prefix( c_pluginSectionPrefix );
  return section.size() > plugin_prefix.size() && section.startsWith( plugin_prefix, Qt::CaseInsensitive );
}

} // namespace RcKeys
