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

#include "PresetMessageList.h"
#include "Log.h"
#include "NameCollator.h"
#include "TextRules.h"

#include <algorithm>

PresetMessageList::PresetMessageList( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "PresetMessageList" ) );
}

void PresetMessageList::loadSavedPresetMessages( const QList<PresetMessage>& presets )
{
  m_presetMessages.clear();
  m_lastId = ID_INVALID;
  bool positions_changed = false;
  for( const PresetMessage& preset : presets )
  {
    m_lastId = std::max( m_lastId, preset.id );
    if( preset.id == ID_INVALID || indexOf( preset.id ) >= 0 || isFull()
        || TextRules::validatePresetMessage( preset.name, preset.text ) != PresetMessageRefusal::None )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "drops the stored preset message" << preset.id << "that the rules no longer accept";
      if( preset.id != ID_INVALID )
        emit presetMessageRemovalRequested( preset.id );
      positions_changed = true;
      continue;
    }
    m_presetMessages.append( preset );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "loaded" << m_presetMessages.size() << "preset message(s) from the database";
  if( positions_changed )
    emit presetMessageOrderSaveRequested( orderedIds() );
  emit presetMessagesChanged();
}

PresetMessage PresetMessageList::find( VNumber id ) const
{
  const int index = indexOf( id );
  return index >= 0 ? m_presetMessages.at( index ) : PresetMessage();
}

int PresetMessageList::indexOf( VNumber id ) const noexcept
{
  for( int index = 0; index < m_presetMessages.size(); ++index )
  {
    if( m_presetMessages.at( index ).id == id )
      return index;
  }
  return -1;
}

bool PresetMessageList::isFull() const noexcept
{
  return m_presetMessages.size() >= TextRules::c_maxPresetMessages;
}

PresetMessageRefusal PresetMessageList::refusalOf( const QList<PresetMessage>& presets, VNumber id, const QString& name, const QString& text )
{
  if( id == ID_INVALID && presets.size() >= TextRules::c_maxPresetMessages )
    return PresetMessageRefusal::ListFull;
  if( id != ID_INVALID && std::none_of( presets.cbegin(), presets.cend(), [ id ]( const PresetMessage& preset ) { return preset.id == id; } ) )
    return PresetMessageRefusal::UnknownId;
  return TextRules::validatePresetMessage( name, text );
}

PresetMessageRefusal PresetMessageList::add( const QString& name, const QString& text, VNumber* p_new_id )
{
  const PresetMessageRefusal refusal = refusalOf( m_presetMessages, ID_INVALID, name, text );
  if( refusal != PresetMessageRefusal::None )
    return refusal;

  PresetMessage preset;
  preset.id = ++m_lastId;
  preset.name = TextRules::cleanPresetMessageName( name );
  preset.text = text;
  m_presetMessages.append( preset );
  if( p_new_id )
    *p_new_id = preset.id;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "added the preset message" << preset.id;
  emit presetMessageSaveRequested( preset, static_cast<int>( m_presetMessages.size() ) - 1 );
  emit presetMessagesChanged();
  return PresetMessageRefusal::None;
}

PresetMessageRefusal PresetMessageList::update( VNumber id, const QString& name, const QString& text )
{
  const PresetMessageRefusal refusal = refusalOf( m_presetMessages, id, name, text );
  if( refusal != PresetMessageRefusal::None )
    return refusal;
  const int index = indexOf( id );

  PresetMessage changed = m_presetMessages.at( index );
  changed.name = TextRules::cleanPresetMessageName( name );
  changed.text = text;
  if( changed == m_presetMessages.at( index ) )
    return PresetMessageRefusal::None;

  m_presetMessages[ index ] = changed;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "changed the preset message" << id;
  emit presetMessageSaveRequested( changed, index );
  emit presetMessagesChanged();
  return PresetMessageRefusal::None;
}

PresetMessageRefusal PresetMessageList::remove( VNumber id )
{
  const int index = indexOf( id );
  if( index < 0 )
    return PresetMessageRefusal::UnknownId;

  m_presetMessages.removeAt( index );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "removed the preset message" << id;
  emit presetMessageRemovalRequested( id );
  if( index < m_presetMessages.size() )
    emit presetMessageOrderSaveRequested( orderedIds() ); // the ones after it moved up a place
  emit presetMessagesChanged();
  return PresetMessageRefusal::None;
}

PresetMessageRefusal PresetMessageList::move( VNumber id, int position )
{
  const int index = indexOf( id );
  if( index < 0 )
    return PresetMessageRefusal::UnknownId;

  const int target = std::clamp( position, 0, static_cast<int>( m_presetMessages.size() ) - 1 );
  if( target == index )
    return PresetMessageRefusal::None;

  m_presetMessages.move( index, target );
  emit presetMessageOrderSaveRequested( orderedIds() );
  emit presetMessagesChanged();
  return PresetMessageRefusal::None;
}

bool PresetMessageList::sortByName()
{
  const QCollator collator = NameCollator::create();
  QList<PresetMessage> sorted = m_presetMessages;
  std::stable_sort( sorted.begin(), sorted.end(), [ &collator ]( const PresetMessage& a, const PresetMessage& b )
  {
    return collator.compare( a.label(), b.label() ) < 0;
  } );
  if( sorted == m_presetMessages )
    return false;

  m_presetMessages = sorted;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "sorted" << m_presetMessages.size() << "preset message(s) by name";
  emit presetMessageOrderSaveRequested( orderedIds() );
  emit presetMessagesChanged();
  return true;
}

int PresetMessageList::appendImported( const QList<PresetMessage>& presets, int* p_already_known, int* p_left_out )
{
  int added = 0;
  int already_known = 0;
  int left_out = 0;
  for( const PresetMessage& imported : presets )
  {
    const bool known = std::any_of( m_presetMessages.cbegin(), m_presetMessages.cend(),
                                    [ &imported ]( const PresetMessage& preset ) { return preset.text == imported.text; } );
    if( known )
    {
      ++already_known;
      continue;
    }
    if( isFull() || TextRules::validatePresetMessage( imported.name, imported.text ) != PresetMessageRefusal::None )
    {
      ++left_out;
      continue;
    }

    PresetMessage preset;
    preset.id = ++m_lastId;
    preset.name = TextRules::cleanPresetMessageName( imported.name );
    preset.text = imported.text;
    m_presetMessages.append( preset );
    ++added;
    emit presetMessageSaveRequested( preset, static_cast<int>( m_presetMessages.size() ) - 1 );
  }

  if( p_already_known )
    *p_already_known = already_known;
  if( p_left_out )
    *p_left_out = left_out;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "imported" << added << "preset message(s);" << already_known << "already here," << left_out << "left out";
  if( added > 0 )
    emit presetMessagesChanged();
  return added;
}

QList<VNumber> PresetMessageList::orderedIds() const
{
  QList<VNumber> ids;
  ids.reserve( m_presetMessages.size() );
  for( const PresetMessage& preset : m_presetMessages )
    ids.append( preset.id );
  return ids;
}
