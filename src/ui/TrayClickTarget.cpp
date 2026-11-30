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

#include "TrayClickTarget.h"

TrayClickTarget::TrayClickTarget( Mode mode ) noexcept
 : m_mode( mode )
{
}

void TrayClickTarget::shown( VNumber chat_id, const QUuid& message_uuid )
{
  if( m_mode == Mode::Stack && m_anyShown && chat_id != m_chatId )
    m_moreThanOneChat = true;
  m_anyShown = true;
  m_chatId = chat_id;
  m_messageUuid = message_uuid;
}

TrayClickTarget::Mode TrayClickTarget::mode() const noexcept
{
  return m_mode;
}

VNumber TrayClickTarget::chatId() const noexcept
{
  return m_moreThanOneChat ? ID_INVALID : m_chatId;
}

QUuid TrayClickTarget::messageUuid() const
{
  return m_moreThanOneChat ? QUuid() : m_messageUuid;
}
