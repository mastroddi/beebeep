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

#include "ShortcutSettings.h"

#include <QSettings>

namespace
{
constexpr auto c_enabledKey = "Shortcuts/Enabled";
constexpr auto c_groupPrefix = "Shortcuts/";
}

ShortcutSettings::ShortcutSettings( QSettings& settings, QObject* parent )
 : QObject( parent ),
   m_settings( settings )
{
  setObjectName( QStringLiteral( "ShortcutSettings" ) );
  m_enabled = m_settings.value( QLatin1String( c_enabledKey ), false ).toBool();
}

bool ShortcutSettings::isEnabled() const noexcept
{
  return m_enabled;
}

void ShortcutSettings::setEnabled( bool enabled )
{
  if( m_enabled == enabled )
    return;

  m_enabled = enabled;
  m_settings.setValue( QLatin1String( c_enabledKey ), enabled );
  emit enabledChanged();
}

QStringList ShortcutSettings::actionIds() const
{
  return { QLatin1String( c_hideToTray ), QLatin1String( c_presetMessages ) };
}

QKeySequence ShortcutSettings::defaultKey( const QString& action_id )
{
  if( action_id == QLatin1String( c_hideToTray ) )
  {
#if defined( Q_OS_MACOS )
    return QKeySequence( Qt::CTRL | Qt::SHIFT | Qt::Key_H ); // Cmd+Shift+H: Cmd+M is every Mac app's Minimize
#else
    return QKeySequence( Qt::CTRL | Qt::Key_M );
#endif
  }
  if( action_id == QLatin1String( c_presetMessages ) )
    return QKeySequence( Qt::CTRL | Qt::SHIFT | Qt::Key_P );
  return QKeySequence();
}

QKeySequence ShortcutSettings::key( const QString& action_id ) const
{
  const QKeySequence default_key = defaultKey( action_id );
  if( default_key.isEmpty() )
    return QKeySequence();

  const QString stored = m_settings.value( QLatin1String( c_groupPrefix ) + action_id ).toString();
  const QKeySequence chosen = QKeySequence::fromString( stored, QKeySequence::PortableText );
  return chosen.isEmpty() ? default_key : chosen;
}

QString ShortcutSettings::keyText( const QString& action_id ) const
{
  return key( action_id ).toString( QKeySequence::NativeText );
}

bool ShortcutSettings::isCustomized( const QString& action_id ) const
{
  return key( action_id ) != defaultKey( action_id );
}

bool ShortcutSettings::isPlatformKey( const QKeySequence& key )
{
#if defined( Q_OS_MACOS )
  // Qt reads Ctrl as Cmd here: the application menu's Hide and Hide Others, and every app's Minimize.
  return key == QKeySequence( Qt::CTRL | Qt::Key_H ) || key == QKeySequence( Qt::CTRL | Qt::ALT | Qt::Key_H ) || key == QKeySequence( Qt::CTRL | Qt::Key_M );
#else
  Q_UNUSED( key );
  return false;
#endif
}

bool ShortcutSettings::setKey( const QString& action_id, int key, int modifiers )
{
  if( defaultKey( action_id ).isEmpty() )
    return false;

  // A lone modifier, or no modifier that makes it a command: refused.
  switch( key )
  {
  case Qt::Key_Control: case Qt::Key_Shift: case Qt::Key_Alt: case Qt::Key_Meta: case Qt::Key_AltGr: case Qt::Key_unknown:
    return false;
  default:
    break;
  }
  const Qt::KeyboardModifiers held = Qt::KeyboardModifiers( modifiers ) & ( Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier | Qt::ShiftModifier );
  if( !( held & ( Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier ) ) )
    return false;

  const QKeySequence chosen( QKeyCombination( held, Qt::Key( key ) ) );
  if( isPlatformKey( chosen ) )
    return false;
  for( const QString& other_id : actionIds() )
  {
    if( other_id != action_id && this->key( other_id ) == chosen )
      return false;
  }

  if( chosen == this->key( action_id ) )
    return true;

  if( chosen == defaultKey( action_id ) )
    m_settings.remove( QLatin1String( c_groupPrefix ) + action_id );
  else
    m_settings.setValue( QLatin1String( c_groupPrefix ) + action_id, chosen.toString( QKeySequence::PortableText ) );
  emit keysChanged();
  return true;
}

void ShortcutSettings::resetKey( const QString& action_id )
{
  if( !isCustomized( action_id ) )
    return;

  m_settings.remove( QLatin1String( c_groupPrefix ) + action_id );
  emit keysChanged();
}
