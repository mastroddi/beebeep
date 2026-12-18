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
#include "ListPhotosSetting.h"
#include "Log.h"

#include <QSettings>

namespace
{
constexpr auto c_showPhotosKey = "Users/ShowPhotos";
} // anonymous namespace

ListPhotosSetting::ListPhotosSetting( QSettings& settings, std::optional<bool> rc_policy, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_rcPolicy( rc_policy ),
   m_shown( settings.value( QLatin1String( c_showPhotosKey ), true ).toBool() )
{
  setObjectName( QStringLiteral( "ListPhotosSetting" ) );
}

bool ListPhotosSetting::isShown() const noexcept
{
  return m_rcPolicy.value_or( m_shown );
}

bool ListPhotosSetting::isLocked() const noexcept
{
  return m_rcPolicy.has_value();
}

void ListPhotosSetting::setShown( bool shown )
{
  if( isLocked() )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "refuses to change whether the lists show photos: the administrator sets it";
    return;
  }
  if( m_shown == shown )
    return;

  m_shown = shown;
  m_settings.setValue( QLatin1String( c_showPhotosKey ), shown );
  emit shownChanged();
}
