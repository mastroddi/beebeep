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

#include "LegacyRcNotice.h"

#include "Log.h"

#include <QCryptographicHash>
#include <QFile>
#include <QSettings>

namespace
{
constexpr auto c_closedForSettingsKey = "LegacyRc/NoticeClosedFor";
}

LegacyRcNotice::LegacyRcNotice( QSettings& settings, const QString& rc_file_path, bool holds_unused_option, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_holdsUnusedOption( holds_unused_option )
{
  setObjectName( QStringLiteral( "LegacyRcNotice" ) );
  if( !m_holdsUnusedOption )
  {
    if( m_settings.contains( QLatin1String( c_closedForSettingsKey ) ) )
      m_settings.remove( QLatin1String( c_closedForSettingsKey ) ); // up to date in between: a later one is news again
    return;
  }
  QFile file( rc_file_path );
  if( file.open( QIODevice::ReadOnly ) )
    m_fileHash = QString::fromLatin1( QCryptographicHash::hash( file.readAll(), QCryptographicHash::Sha256 ).toHex() );
  m_due = m_fileHash.isEmpty() || m_settings.value( QLatin1String( c_closedForSettingsKey ) ).toString() != m_fileHash;
}

void LegacyRcNotice::close()
{
  if( !m_due )
    return;
  if( !m_fileHash.isEmpty() )
    m_settings.setValue( QLatin1String( c_closedForSettingsKey ), m_fileHash );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "closed -- not said again on top while beebeep.rc stays as it is";
  m_due = false;
  emit dueChanged();
}
