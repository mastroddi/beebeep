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

#include "LinkHelloPayload.h"
#include "ProcessRunId.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

constexpr quint8 c_wantEncryption = 0x01;
constexpr quint8 c_requireEncryption = 0x02;
constexpr quint8 c_wantCompression = 0x04;
constexpr quint8 c_requireCompression = 0x08;

void setOk( bool* ok, bool value ) noexcept
{
  if( ok != nullptr )
    *ok = value;
}

} // anonymous namespace

LinkHelloPayload::LinkHelloPayload( const HelloIntent& intent )
{
  m_intent.wantEncryption = intent.wantEncryption;
  m_intent.requireEncryption = intent.requireEncryption;
  m_intent.wantCompression = intent.wantCompression;
  m_intent.requireCompression = intent.requireCompression;
  m_intent.linkId = intent.linkId;
  m_intent.listenPort = intent.listenPort;
  m_intent.runId = intent.runId;
}

QByteArray LinkHelloPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  quint8 flags = 0;
  if( m_intent.wantEncryption )
    flags |= c_wantEncryption;
  if( m_intent.requireEncryption )
    flags |= c_requireEncryption;
  if( m_intent.wantCompression )
    flags |= c_wantCompression;
  if( m_intent.requireCompression )
    flags |= c_requireCompression;
  stream << c_version << flags << m_intent.linkId << m_intent.listenPort << m_intent.runId;
  return bytes;
}

LinkHelloPayload LinkHelloPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  setOk( ok, false );
  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  quint8 version = 0;
  quint8 flags = 0;
  quint64 link_id = 0;
  quint16 listen_port = 0;
  QByteArray run_id;
  stream >> version >> flags >> link_id >> listen_port >> run_id;
  if( stream.status() != QDataStream::Ok || version == 0 )
    return LinkHelloPayload();

  LinkHelloPayload payload;
  payload.m_intent.wantEncryption = ( flags & c_wantEncryption ) != 0;
  payload.m_intent.requireEncryption = ( flags & c_requireEncryption ) != 0;
  payload.m_intent.wantCompression = ( flags & c_wantCompression ) != 0;
  payload.m_intent.requireCompression = ( flags & c_requireCompression ) != 0;
  payload.m_intent.linkId = link_id;
  payload.m_intent.listenPort = listen_port;
  payload.m_intent.runId = run_id.size() == ProcessRunId::c_size ? run_id : QByteArray();
  setOk( ok, true );
  return payload;
}
