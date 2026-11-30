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

#include "EmptyTextFormatFilter.h"

#include <QCoreApplication>
#include <QEvent>
#include <QInputMethodEvent>
#include <QList>

EmptyTextFormatFilter::EmptyTextFormatFilter( QObject* parent )
  : QObject( parent )
{
  setObjectName( QStringLiteral( "EmptyTextFormatFilter" ) );
}

int EmptyTextFormatFilter::cleanedCount() const noexcept
{
  return m_cleanedCount;
}

bool EmptyTextFormatFilter::eventFilter( QObject* watched, QEvent* event )
{
  if( m_isResending || event->type() != QEvent::InputMethod )
    return false;
  auto* input_method_event = static_cast<QInputMethodEvent*>( event );
  if( !input_method_event->preeditString().isEmpty() )
    return false;

  QList<QInputMethodEvent::Attribute> kept_attributes;
  bool has_empty_format = false;
  for( const QInputMethodEvent::Attribute& attribute : input_method_event->attributes() )
  {
    if( attribute.type != QInputMethodEvent::TextFormat )
      kept_attributes.append( attribute );
    else if( attribute.length == 0 )
      has_empty_format = true;
    else
      return false; // a real format: not the shape this filter rewrites
  }
  if( !has_empty_format )
    return false;

  QInputMethodEvent cleaned_event( QString(), kept_attributes );
  cleaned_event.setCommitString( input_method_event->commitString(), input_method_event->replacementStart(), input_method_event->replacementLength() );
  ++m_cleanedCount;
  m_isResending = true;
  QCoreApplication::sendEvent( watched, &cleaned_event );
  m_isResending = false;
  event->setAccepted( cleaned_event.isAccepted() );
  return true;
}
