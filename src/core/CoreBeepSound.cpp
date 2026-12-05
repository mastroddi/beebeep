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

// The sound of a new message: `Notifications/BeepSound` and the own beep's copy.

#include "Core.h"

#include "BeepFileCheck.h"
#include "BeepSoundNames.h"
#include "Log.h"
#include "LogText.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>

namespace
{
/** Local-only preference -- see Core::beepSound(). */
constexpr auto c_beepSoundSettingsKey = "Notifications/BeepSound";
/** The own beep's copy, under the data folder. */
constexpr auto c_ownBeepRelativePath = "sounds/own-beep.wav";
} // anonymous namespace

QString Core::beepSound() const
{
  return m_beepSound.isEmpty() ? ( m_beepSoundDefault.isEmpty() ? QString( BeepSoundNames::c_beeBeep ) : m_beepSoundDefault ) : m_beepSound;
}

void Core::setBeepSoundDefault( const std::optional<QString>& value )
{
  m_beepSoundDefault = value.has_value() && BeepSoundNames::isKnown( *value ) && *value != BeepSoundNames::c_own ? *value : QString();
}

QString Core::ownBeepFilePath() const
{
  return QDir( dataFolderPath() ).filePath( QLatin1String( c_ownBeepRelativePath ) );
}

void Core::loadBeepSound( QSettings& settings )
{
  m_beepSound.clear();
  const QString value = settings.value( QLatin1String( c_beepSoundSettingsKey ) ).toString().trimmed();
  if( value.isEmpty() )
    return;
  if( !BeepSoundNames::isKnown( value ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "reads the sound of a new message" << value << "as the default: a value it does not know";
    return;
  }
  if( value == BeepSoundNames::c_own && !QFileInfo::exists( ownBeepFilePath() ) )
  {
    // Gone for good (a restored backup carries the setting, never the file): the setting says so now.
    qCInfo( lcCore ) << qPrintable( objectName() ) << "finds no copy of the own sound of a new message -- back to" << beepSound();
    if( !m_dataFolderReadOnly )
      settings.remove( QLatin1String( c_beepSoundSettingsKey ) );
    return;
  }
  m_beepSound = value;
}

bool Core::setBeepSound( const QString& value )
{
  if( !BeepSoundNames::isKnown( value ) )
    return false;
  if( value == BeepSoundNames::c_own && !QFileInfo::exists( ownBeepFilePath() ) )
    return false;
  if( value != BeepSoundNames::c_own && QFileInfo::exists( ownBeepFilePath() ) )
  {
    // Another choice is how the own sound is removed: nothing of it stays behind.
    if( !QFile::remove( ownBeepFilePath() ) )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "cannot delete the own sound of a new message" << LogText::ownPath( ownBeepFilePath() );
  }
  const bool changed = value != beepSound();
  m_beepSound = value;
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_beepSoundSettingsKey ), value );
  if( changed )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "the sound of a new message is" << value;
    emit beepSoundChanged( value );
  }
  return true;
}

bool Core::setOwnBeepFile( const QString& source_path, QString* reason )
{
  QFile source( source_path );
  if( !source.open( QIODevice::ReadOnly ) )
  {
    if( reason )
      *reason = QStringLiteral( "cannot be read" );
    return false;
  }
  const QByteArray bytes = source.read( BeepFileCheck::c_largestBytes + 1 );
  if( !BeepFileCheck::isPlayableWav( bytes, reason ) )
    return false;

  const QString target_path = ownBeepFilePath();
  if( !QDir().mkpath( QFileInfo( target_path ).absolutePath() ) )
  {
    if( reason )
      *reason = QStringLiteral( "cannot make the sounds folder" );
    return false;
  }
  QSaveFile target( target_path ); // the last copy stays whole until the new one is
  if( !target.open( QIODevice::WriteOnly ) || target.write( bytes ) != bytes.size() || !target.commit() )
  {
    if( reason )
      *reason = QStringLiteral( "cannot be copied: %1" ).arg( target.errorString() );
    return false;
  }
  qCDebug( lcCore ) << qPrintable( objectName() ) << "copied an own sound of a new message," << bytes.size() << "bytes";
  m_beepSound = QString( BeepSoundNames::c_own );
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_beepSoundSettingsKey ), m_beepSound );
  emit beepSoundChanged( m_beepSound ); // a new file plays even when "own" was already the choice
  return true;
}
