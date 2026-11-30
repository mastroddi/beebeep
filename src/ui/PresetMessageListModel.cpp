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

#include "PresetMessageListModel.h"
#include "CoreClient.h"
#include "PresetMessageList.h"
#include "TextRules.h"

#include <algorithm>

namespace
{

/** @brief text in lower case without its accents (an "e" with an acute accent becomes a plain "e"): what the filter compares. */
QString foldedForSearch( const QString& text )
{
  const QString decomposed = text.normalized( QString::NormalizationForm_KD );
  QString folded;
  folded.reserve( decomposed.size() );
  for( const QChar c : decomposed )
  {
    if( c.category() != QChar::Mark_NonSpacing )
      folded.append( c );
  }
  return folded.toCaseFolded();
}

/** @brief The text's first line that holds something, trimmed. */
QString firstLine( const QString& text )
{
  return text.trimmed().section( QLatin1Char( '\n' ), 0, 0 ).trimmed();
}

/** @brief The preset message presets holds under preset_id; one with ID_INVALID for none. */
PresetMessage findIn( const QList<PresetMessage>& presets, VNumber preset_id )
{
  const auto it = std::find_if( presets.cbegin(), presets.cend(), [ preset_id ]( const PresetMessage& preset ) { return preset.id == preset_id; } );
  return it == presets.cend() ? PresetMessage() : *it;
}

/** @brief The ids of presets, in their order. */
QList<VNumber> idsOf( const QList<PresetMessage>& presets )
{
  QList<VNumber> ids;
  ids.reserve( presets.size() );
  for( const PresetMessage& preset : presets )
    ids.append( preset.id );
  return ids;
}

} // anonymous namespace

PresetMessageListModel::PresetMessageListModel( CoreClient& core_client, QObject* parent )
 : QAbstractListModel( parent ),
   m_coreClient( core_client ),
   m_rows( core_client.state().app().presetMessages() )
{
  setObjectName( QStringLiteral( "PresetMessageListModel" ) );
  connect( &m_coreClient, &CoreClient::presetMessagesChanged, this, &PresetMessageListModel::syncRows );
}

int PresetMessageListModel::rowCount( const QModelIndex& parent ) const
{
  return parent.isValid() ? 0 : static_cast<int>( m_rows.size() );
}

QVariant PresetMessageListModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= m_rows.size() )
    return QVariant();

  const PresetMessage& preset = m_rows.at( index.row() );
  switch( role )
  {
  case PresetIdRole: return QVariant::fromValue( preset.id );
  case NameRole:     return preset.name;
  case TextRole:     return preset.text;
  case Qt::DisplayRole:
  case LabelRole:    return preset.label();
  case PreviewRole:  return firstLine( preset.text );
  default:           return QVariant();
  }
}

QHash<int, QByteArray> PresetMessageListModel::roleNames() const
{
  return {
    { PresetIdRole, "presetId" },
    { NameRole, "name" },
    { TextRole, "text" },
    { LabelRole, "label" },
    { PreviewRole, "preview" },
  };
}

bool PresetMessageListModel::isFull() const noexcept
{
  return m_rows.size() >= TextRules::c_maxPresetMessages;
}

int PresetMessageListModel::maxCount() noexcept
{
  return TextRules::c_maxPresetMessages;
}

int PresetMessageListModel::maxNameLength() noexcept
{
  return TextRules::c_maxPresetMessageNameLength;
}

QVariantList PresetMessageListModel::matching( const QString& query ) const
{
  const QString folded_query = foldedForSearch( query.trimmed() );
  QVariantList rows;
  for( const PresetMessage& preset : m_rows )
  {
    if( !folded_query.isEmpty() && !foldedForSearch( preset.name ).contains( folded_query ) && !foldedForSearch( preset.text ).contains( folded_query ) )
      continue;
    rows.append( mapOf( preset ) );
  }
  return rows;
}

QString PresetMessageListModel::presetText( VNumber preset_id ) const
{
  return findIn( m_coreClient.state().app().presetMessages(), preset_id ).text;
}

QVariantMap PresetMessageListModel::presetAt( int row ) const
{
  return row >= 0 && row < m_rows.size() ? mapOf( m_rows.at( row ) ) : QVariantMap();
}

QVariantMap PresetMessageListModel::preset( VNumber preset_id ) const
{
  const PresetMessage found = findIn( m_coreClient.state().app().presetMessages(), preset_id );
  return found.id == ID_INVALID ? QVariantMap() : mapOf( found );
}

QString PresetMessageListModel::nameProblem( const QString& name ) const
{
  if( TextRules::validatePresetMessage( name, QStringLiteral( "x" ) ) == PresetMessageRefusal::NameTooLong )
    return tr( "The name is too long: at most %1 characters." ).arg( TextRules::c_maxPresetMessageNameLength );
  return QString();
}

bool PresetMessageListModel::canSave( const QString& name, const QString& text ) const
{
  return TextRules::validatePresetMessage( name, text ) == PresetMessageRefusal::None;
}

bool PresetMessageListModel::add( const QString& name, const QString& text )
{
  if( PresetMessageList::refusalOf( m_coreClient.state().app().presetMessages(), ID_INVALID, name, text ) != PresetMessageRefusal::None )
    return false;
  m_coreClient.addPresetMessage( name, text );
  return true;
}

bool PresetMessageListModel::update( VNumber preset_id, const QString& name, const QString& text )
{
  if( PresetMessageList::refusalOf( m_coreClient.state().app().presetMessages(), preset_id, name, text ) != PresetMessageRefusal::None )
    return false;
  m_coreClient.updatePresetMessage( preset_id, name, text );
  return true;
}

bool PresetMessageListModel::remove( VNumber preset_id )
{
  if( findIn( m_coreClient.state().app().presetMessages(), preset_id ).id == ID_INVALID )
    return false;
  m_coreClient.removePresetMessage( preset_id );
  return true;
}

bool PresetMessageListModel::move( VNumber preset_id, int position )
{
  if( findIn( m_coreClient.state().app().presetMessages(), preset_id ).id == ID_INVALID )
    return false;
  m_coreClient.movePresetMessage( preset_id, position );
  return true;
}

void PresetMessageListModel::sortByName()
{
  m_coreClient.sortPresetMessagesByName();
}

void PresetMessageListModel::syncRows()
{
  const QList<PresetMessage> now = m_coreClient.state().app().presetMessages();
  if( now == m_rows )
    return;

  const QList<VNumber> old_ids = idsOf( m_rows );
  const QList<VNumber> new_ids = idsOf( now );
  const qsizetype old_size = m_rows.size();
  const qsizetype new_size = now.size();

  // The first and the last place where the two orders differ.
  qsizetype first = 0;
  while( first < old_size && first < new_size && old_ids.at( first ) == new_ids.at( first ) )
    ++first;
  qsizetype old_last = old_size - 1;
  qsizetype new_last = new_size - 1;
  while( old_last >= first && new_last >= first && old_ids.at( old_last ) == new_ids.at( new_last ) )
  {
    --old_last;
    --new_last;
  }

  if( old_ids == new_ids )
  {
    // The same rows in the same order: the ones whose name or text changed.
    for( qsizetype row = 0; row < new_size; ++row )
    {
      if( m_rows.at( row ) == now.at( row ) )
        continue;
      m_rows[ row ] = now.at( row );
      emit dataChanged( index( static_cast<int>( row ) ), index( static_cast<int>( row ) ) );
    }
  }
  else if( new_size == old_size + 1 && old_last < first && new_last == first )
  {
    beginInsertRows( QModelIndex(), static_cast<int>( first ), static_cast<int>( first ) );
    m_rows.insert( first, now.at( first ) );
    endInsertRows();
  }
  else if( new_size == old_size - 1 && new_last < first && old_last == first )
  {
    beginRemoveRows( QModelIndex(), static_cast<int>( first ), static_cast<int>( first ) );
    m_rows.removeAt( first );
    endRemoveRows();
  }
  else if( new_size == old_size && old_ids.at( first ) == new_ids.at( new_last )
           && old_ids.mid( first + 1, old_last - first ) == new_ids.mid( first, new_last - first ) )
  {
    // One row moved down, from first to new_last.
    beginMoveRows( QModelIndex(), static_cast<int>( first ), static_cast<int>( first ), QModelIndex(), static_cast<int>( new_last + 1 ) );
    m_rows.move( first, new_last );
    endMoveRows();
  }
  else if( new_size == old_size && old_ids.at( old_last ) == new_ids.at( first )
           && old_ids.mid( first, old_last - first ) == new_ids.mid( first + 1, new_last - first ) )
  {
    // One row moved up, from old_last to first.
    beginMoveRows( QModelIndex(), static_cast<int>( old_last ), static_cast<int>( old_last ), QModelIndex(), static_cast<int>( first ) );
    m_rows.move( old_last, first );
    endMoveRows();
  }
  else
  {
    beginResetModel();
    m_rows = now;
    endResetModel();
  }

  // A changed row inside an insertion or a move (none of ours does both): the snapshot is Core's either way.
  if( m_rows != now )
  {
    beginResetModel();
    m_rows = now;
    endResetModel();
  }
  emit presetMessagesChanged();
}

QVariantMap PresetMessageListModel::mapOf( const PresetMessage& preset )
{
  return {
    { QStringLiteral( "presetId" ), QVariant::fromValue( preset.id ) },
    { QStringLiteral( "name" ), preset.name },
    { QStringLiteral( "text" ), preset.text },
    { QStringLiteral( "label" ), preset.label() },
    { QStringLiteral( "preview" ), firstLine( preset.text ) },
  };
}
