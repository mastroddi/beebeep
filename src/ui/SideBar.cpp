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
#include "SideBar.h"
#include "SideBarRoom.h"

#include <QSettings>

namespace
{
constexpr auto c_archiveKey = "Appearance/ArchiveInSideBar";
constexpr auto c_beepKey = "Appearance/BeepInSideBar";
} // anonymous namespace

SideBar::SideBar( QSettings& settings, const std::optional<bool>& rc_archive, const std::optional<bool>& rc_beep, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_archiveWanted( rc_archive.value_or( settings.value( QLatin1String( c_archiveKey ), true ).toBool() ) ),
   m_beepWanted( rc_beep.value_or( settings.value( QLatin1String( c_beepKey ), false ).toBool() ) )
{
  setObjectName( QStringLiteral( "SideBar" ) );
}

bool SideBar::isArchiveWanted() const noexcept
{
  return m_archiveWanted;
}

void SideBar::setArchiveWanted( bool wanted )
{
  if( m_archiveWanted == wanted )
    return;

  m_archiveWanted = wanted;
  m_settings.setValue( QLatin1String( c_archiveKey ), wanted );
  emit archiveWantedChanged();
}

bool SideBar::isBeepWanted() const noexcept
{
  return m_beepWanted;
}

void SideBar::setBeepWanted( bool wanted )
{
  if( m_beepWanted == wanted )
    return;

  m_beepWanted = wanted;
  m_settings.setValue( QLatin1String( c_beepKey ), wanted );
  emit beepWantedChanged();
}

bool SideBar::isArchiveShown() const noexcept
{
  return m_archiveShown;
}

void SideBar::setArchiveShown( bool shown )
{
  if( m_archiveShown == shown )
    return;

  m_archiveShown = shown;
  emit archiveShownChanged();
}

bool SideBar::isBeepShown() const noexcept
{
  return m_beepShown;
}

void SideBar::setBeepShown( bool shown )
{
  if( m_beepShown == shown )
    return;

  m_beepShown = shown;
  emit beepShownChanged();
}

bool SideBar::hasRoomForBee( int height, int tab_height, int tab_count, int icon_count ) noexcept
{
  return SideBarRoom::of( height, tab_height, tab_count, icon_count ).showsBee;
}

bool SideBar::hasRoomForIcons( int height, int tab_height, int tab_count, int icon_count ) noexcept
{
  return SideBarRoom::of( height, tab_height, tab_count, icon_count ).showsIcons;
}
