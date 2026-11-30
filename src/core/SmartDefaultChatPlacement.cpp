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


#include "SmartDefaultChatPlacement.h"
#include "CoreTypes.h"
#include "TextRules.h"

namespace
{
/** The namespace of previewUuidFor(): fixed for ever, so a message sent again finds its preview. */
const QUuid c_previewNamespace( "3b8e6c1d-5f2a-4c9e-8a71-2d4f6b0e9c35" );
}

std::optional<DefaultChatPreview::Kind> SmartDefaultChatPlacement::kindNotTaken( const ChatMessage& message )
{
  if( message.hasAttachment() )
    return message.attachment().isVoiceMessage ? DefaultChatPreview::Kind::VoiceMessage : DefaultChatPreview::Kind::File;
  if( message.isCode() )
    return DefaultChatPreview::Kind::Code;
  if( !TextRules::isDefaultChatTextWithinLimit( message.text() ) )
    return DefaultChatPreview::Kind::Text;
  return std::nullopt;
}

QUuid SmartDefaultChatPlacement::previewUuidFor( const QUuid& message_uuid )
{
  return QUuid::createUuidV5( c_previewNamespace, message_uuid.toRfc4122() );
}

ChatMessage SmartDefaultChatPlacement::previewOf( const ChatMessage& whole, DefaultChatPreview::Kind kind )
{
  DefaultChatPreview preview;
  preview.messageUuid = whole.messageUuid();
  preview.kind = kind;
  if( whole.hasAttachment() )
  {
    preview.fileName = whole.attachment().fileName;
    preview.fileSize = whole.attachment().fileSize;
    preview.durationMs = whole.attachment().isVoiceMessage ? whole.attachment().durationMs : 0;
  }

  ChatMessage row;
  row.setMessageUuid( previewUuidFor( whole.messageUuid() ) );
  row.setGroupId( ID_DEFAULT_CHAT );
  row.setSenderId( whole.senderId() );
  row.setTimestamp( whole.timestamp() );
  if( kind == DefaultChatPreview::Kind::Text || kind == DefaultChatPreview::Kind::Code )
    row.setText( previewText( whole.text() ) );
  row.setDefaultChatPreview( preview );
  return row;
}

QString SmartDefaultChatPlacement::previewText( const QString& text )
{
  const QString cut = TextRules::truncateAt( text, c_previewCharacters );
  return cut.size() < text.size() ? cut + QChar( 0x2026 ) : cut;
}
