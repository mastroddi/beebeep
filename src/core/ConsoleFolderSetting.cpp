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

#include "ConsoleFolderSetting.h"
#include "ConsoleFileRootRules.h"
#include "Log.h"
#include "LogText.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

namespace
{

constexpr auto c_folderKey = "Console/FileRootFolder";

} // anonymous namespace

ConsoleFolderSetting::ConsoleFolderSetting( QSettings& settings )
  : m_settings( settings )
{
}

void ConsoleFolderSetting::setStart( const ConsoleFileRoot& command_line_root, const QList<std::pair<QString, QString>>& secret_files )
{
  m_commandLineRoot = command_line_root;
  m_secretFiles = secret_files;
}

ConsoleFolderState ConsoleFolderSetting::state() const
{
  ConsoleFolderState folder_state;
  if( !m_commandLineRoot.isEmpty() )
  {
    folder_state.folder = m_commandLineRoot.folder();
    folder_state.locked = true;
    return folder_state;
  }

  const QString saved_folder = savedFolder();
  folder_state.stored = !saved_folder.isEmpty();
  if( !folder_state.stored )
    return folder_state;

  ConsoleFileRootRefusal refusal = ConsoleFileRootRefusal::None;
  if( checked( saved_folder, &refusal ).isEmpty() )
  {
    folder_state.refusal = refusal;
    folder_state.refusedFolder = saved_folder;
  }
  else
  {
    folder_state.folder = saved_folder;
  }
  return folder_state;
}

ConsoleFolderState ConsoleFolderSetting::choose( const QString& folder )
{
  if( !m_commandLineRoot.isEmpty() )
    return state();

  ConsoleFileRootRefusal refusal = ConsoleFileRootRefusal::None;
  if( checked( folder, &refusal ).isEmpty() )
  {
    ConsoleFolderState folder_state = state();
    folder_state.refusal = refusal;
    folder_state.refusedFolder = folder;
    return folder_state;
  }

  m_settings.setValue( QLatin1String( c_folderKey ), QDir::cleanPath( QDir::fromNativeSeparators( folder ) ) );
  qCDebug( lcApp ) << "ConsoleFolderSetting: the console's folder for files is now" << qPrintable( LogText::path( folder ) );
  return state();
}

ConsoleFolderState ConsoleFolderSetting::forget()
{
  if( m_commandLineRoot.isEmpty() )
  {
    m_settings.remove( QLatin1String( c_folderKey ) );
    qCDebug( lcApp ) << "ConsoleFolderSetting: the console's folder for files is forgotten";
  }
  return state();
}

ConsoleFileRoot ConsoleFolderSetting::rootForSettingsConsole() const
{
  if( !m_commandLineRoot.isEmpty() )
    return m_commandLineRoot;

  const QString saved_folder = savedFolder();
  if( saved_folder.isEmpty() )
    return ConsoleFileRoot();
  ConsoleFileRootRefusal refusal = ConsoleFileRootRefusal::None;
  return checked( saved_folder, &refusal );
}

ConsoleFileRoot ConsoleFolderSetting::checked( const QString& folder, ConsoleFileRootRefusal* refusal ) const
{
  QString error;
  ConsoleFileRoot file_root = ConsoleFileRoot::fromFolder( folder, &error, refusal );
  if( file_root.isEmpty() )
  {
    qCDebug( lcApp ) << "ConsoleFolderSetting: cannot use the" << qPrintable( error );
    return ConsoleFileRoot();
  }

  const ConsoleFileRootRules rules( QFileInfo( m_settings.fileName() ).absolutePath(), m_secretFiles );
  *refusal = rules.refusalOf( file_root, &error );
  if( *refusal != ConsoleFileRootRefusal::None )
  {
    qCDebug( lcApp ) << "ConsoleFolderSetting: cannot use the" << qPrintable( error );
    return ConsoleFileRoot();
  }
  return file_root;
}

QString ConsoleFolderSetting::savedFolder() const
{
  return m_settings.value( QLatin1String( c_folderKey ) ).toString();
}
