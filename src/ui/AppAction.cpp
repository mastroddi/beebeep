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


#include "AppAction.h"

AppAction::AppAction( const QString& text, QKeySequence::StandardKey shortcut, QObject* parent )
 : QObject( parent ), m_text( text ), m_standardKey( shortcut )
{
}

AppAction::AppAction( const QString& text, const QKeySequence& key_sequence, QObject* parent )
 : QObject( parent ), m_text( text ), m_standardKey( QKeySequence::UnknownKey ), m_keySequence( key_sequence )
{
}

QVariant AppAction::shortcut() const
{
  if( m_standardKey != QKeySequence::UnknownKey )
    return static_cast<int>( m_standardKey );
  if( !m_keySequence.isEmpty() )
    return m_keySequence.toString( QKeySequence::PortableText );
  return QVariant();
}

QString AppAction::shortcutText() const
{
  if( m_standardKey != QKeySequence::UnknownKey )
    return QKeySequence( m_standardKey ).toString( QKeySequence::NativeText );
  return m_keySequence.toString( QKeySequence::NativeText );
}

void AppAction::setIconName( const QString& icon_name )
{
  m_iconName = icon_name;
}

void AppAction::setIconSource( const QUrl& icon_source )
{
  m_iconSource = icon_source;
}

void AppAction::setKeySequence( const QKeySequence& key_sequence )
{
  if( m_standardKey != QKeySequence::UnknownKey || m_keySequence == key_sequence )
    return;

  m_keySequence = key_sequence;
  emit shortcutChanged();
}

void AppAction::setEnabled( bool enabled )
{
  if( m_enabled == enabled )
    return;

  m_enabled = enabled;
  emit enabledChanged();
}

bool AppAction::trigger()
{
  if( !m_enabled )
    return false;

  emit triggered();
  return true;
}
