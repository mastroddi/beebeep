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


#include "PluginActionsModel.h"
#include "AppAction.h"
#include "CoreClient.h"
#include "MiniAppIconProvider.h"
#include "PluginController.h"
#include "PluginManifestFile.h"

#include <QKeySequence>

#include <algorithm>

PluginActionsModel::PluginActionsModel( CoreClient& client, QObject* parent )
 : QAbstractListModel( parent ),
   m_client( client )
{
  setObjectName( QStringLiteral( "PluginActionsModel" ) );

  connect( &m_client, &CoreClient::registryChanged, this, &PluginActionsModel::rebuild );
  connect( &m_client, &CoreClient::sessionStarted, this, &PluginActionsModel::rebuild );
  connect( &m_client, &CoreClient::sessionEnded, this, &PluginActionsModel::rebuild );
  connect( &m_client, &CoreClient::sessionSuspended, this, &PluginActionsModel::rebuild );
  connect( &m_client, &CoreClient::inviteAnswered, this, &PluginActionsModel::rebuild );
  connect( &m_client, &CoreClient::userUpdated, this, &PluginActionsModel::rebuild );
  connect( &m_client, &CoreClient::userConnected, this, &PluginActionsModel::rebuild );
  connect( &m_client, &CoreClient::userDisconnected, this, &PluginActionsModel::rebuild );
  connect( &m_client, &CoreClient::userBlockedChanged, this, &PluginActionsModel::rebuild );
  connect( &m_client, &CoreClient::groupUpdated, this, &PluginActionsModel::rebuild );
  connect( &m_client, &CoreClient::pictureApplied, this, &PluginActionsModel::rebuild ); // who is online, after a hold
}

PluginActionsModel::~PluginActionsModel()
{
  for( const Row& row : std::as_const( m_rows ) )
    delete row.action;
}

VNumber PluginActionsModel::chatId() const noexcept
{
  return m_chatId;
}

void PluginActionsModel::setChatId( VNumber chat_id )
{
  if( m_chatId == chat_id )
    return;
  m_chatId = chat_id;
  emit chatIdChanged();
  rebuild();
}

int PluginActionsModel::rowCount( const QModelIndex& parent ) const
{
  return parent.isValid() ? 0 : static_cast<int>( m_rows.size() );
}

QVariant PluginActionsModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= m_rows.size() )
    return QVariant();
  const Row& row = m_rows.at( index.row() );
  switch( role )
  {
  case PluginIdRole: return row.pluginId;
  case ModeIdRole: return row.modeId;
  case CategoryRole: return row.category;
  case ActionRole: return QVariant::fromValue<QObject*>( row.action );
  case NeedsPickerRole: return row.needsPicker;
  default: return QVariant();
  }
}

QHash<int, QByteArray> PluginActionsModel::roleNames() const
{
  return {
    { PluginIdRole, "pluginId" },
    { ModeIdRole, "modeId" },
    { CategoryRole, "category" },
    { ActionRole, "action" },
    { NeedsPickerRole, "needsPicker" },
  };
}

QVariantList PluginActionsModel::gameActions() const
{
  return actionsOf( QStringLiteral( "game" ) );
}

QVariantList PluginActionsModel::toolActions() const
{
  return actionsOf( QStringLiteral( "utility" ) );
}

int PluginActionsModel::rowOfAction( const AppAction* action ) const
{
  for( int row = 0; row < m_rows.size(); ++row )
  {
    if( m_rows.at( row ).action == action )
      return row;
  }
  return -1;
}

void PluginActionsModel::rebuild()
{
  // Whom the chat is with: the one contact of a private chat, or a CustomGroup's members.
  const CoreState& state = m_client.state();
  QList<QUuid> contacts;
  bool is_group = false;
  if( m_chatId != ID_INVALID && !state.plugins().manifests().isEmpty() )
  {
    const Group group = state.users().findGroup( m_chatId );
    if( group.isValid() && group.groupType() != Group::DefaultGroup )
    {
      // A CustomGroup's members, or the one other member of a PrivateGroup the manager holds. The chat with
      // everyone (DefaultGroup) invites nobody from there.
      is_group = group.groupType() == Group::CustomGroup;
      for( VNumber member_id : group.usersId() )
      {
        if( member_id == ID_LOCAL_USER )
          continue;
        const User member = state.users().findUser( member_id );
        if( member.isValid() )
          contacts.append( member.privateUuid() );
      }
    }
    else if( !group.isValid() )
    {
      // A private chat never materialized as a Group: its id is the other user's own.
      const User user = state.users().findUser( m_chatId );
      if( user.isValid() )
        contacts.append( user.privateUuid() );
    }
  }
  const quint64 generation = ++m_generation;
  if( contacts.isEmpty() )
  {
    apply( contacts, is_group, PluginInviteVerdicts() );
    return;
  }
  // The verdicts read what Core knows of each contact: asked, and the newest question alone is answered into the rows.
  m_client.askInviteVerdicts( contacts, this, [ this, generation, contacts, is_group ]( const PluginInviteVerdicts& verdicts )
  {
    if( generation == m_generation )
      apply( contacts, is_group, verdicts );
  } );
}

void PluginActionsModel::apply( const QList<QUuid>& contacts, bool is_group, const PluginInviteVerdicts& verdicts )
{
  const CoreState& state = m_client.state();
  const auto verdict_of = [ &verdicts ]( const QString& plugin_id, const QString& mode_id, const QUuid& user_uuid )
  {
    return verdicts.value( { plugin_id, mode_id } ).value( user_uuid, SmartPluginInvitePolicy::Verdict::NoCapability );
  };

  // The header's buttons and their other half, the ways to talk in "Chat options": a private chat's one contact,
  // the modes with a button of their own, and the communication modes without one.
  QVariantList header_actions;
  QVariantList communication_actions;
  if( !is_group && contacts.size() == 1 )
  {
    const User contact = state.users().findUserByUuid( contacts.first() );
    for( const PluginManifest& manifest : state.plugins().manifests() )
    {
      for( const PluginMode& mode : manifest.modes )
      {
        const bool in_menu = !mode.headerAction && manifest.category == PluginManifest::Category::Communication;
        if( !mode.headerAction && !in_menu )
          continue;
        const SmartPluginInvitePolicy::Verdict verdict = verdict_of( manifest.id, mode.id, contact.privateUuid() );
        const bool busy_here = verdict == SmartPluginInvitePolicy::Verdict::InLiveSession;
        // Someone a connection has not proved yet: the button stays, greyed, and says why -- never hidden.
        const bool to_verify = verdict == SmartPluginInvitePolicy::Verdict::ContactToVerify;
        if( !busy_here && !to_verify && !SmartPluginInvitePolicy::isInvitable( verdict ) && !SmartPluginInvitePolicy::isSentAsMissed( verdict ) )
          continue;
        // Not a contact yet: pressing adds them first ("add and go on"), and the button says so.
        const bool adds_contact = !to_verify && !state.users().facts( contact.id() ).effectiveContact;
        const QString mode_name = mode.name.isEmpty() ? manifest.name : mode.name;
        QString text;
        if( busy_here )
          text = PluginController::liveSessionBusyText( state.plugins(), manifest.id );
        else if( to_verify && mode.capturesScreen )
          //: The screen share entry, greyed, for someone whose identity no connection has proved yet: its name, tooltip and what a press says.
          text = tr( "You can share your screen with %1 once a connection proves it's really them." ).arg( contact.profile().displayName() );
        else if( to_verify )
          //: The conversation header's call button, greyed, for someone whose identity no connection has proved yet: its name, tooltip and what a press says.
          text = tr( "You can call %1 once a connection proves it's really them." ).arg( contact.profile().displayName() );
        else if( adds_contact && mode.capturesScreen )
          //: The screen share entry for someone not a contact yet: its name and tooltip; pressing adds them, then shares.
          text = tr( "Share your screen with %1: adds them to your contacts" ).arg( contact.profile().displayName() );
        else if( adds_contact )
          //: The conversation header's call button for someone not a contact yet: its name and tooltip; pressing adds them, then calls.
          text = tr( "Call %1: adds them to your contacts" ).arg( contact.profile().displayName() );
        else
          //: The conversation header's button and its tooltip: %1 the mode ("Voice call"), %2 the contact.
          text = tr( "%1 with %2" ).arg( mode_name, contact.profile().displayName() );
        ( in_menu ? communication_actions : header_actions ).append( QVariantMap{
          { QStringLiteral( "pluginId" ), manifest.id },
          { QStringLiteral( "modeId" ), mode.id },
          { QStringLiteral( "iconName" ), mode.iconName },
          { QStringLiteral( "userId" ), QVariant::fromValue( contact.id() ) },
          { QStringLiteral( "enabled" ), !busy_here && !to_verify },
          { QStringLiteral( "capturesScreen" ), mode.capturesScreen }, // BeeBEEP's confirmation first
          { QStringLiteral( "needsMicrophone" ), mode.needsMicrophone }, // with none listed, greyed and saying why (ringController.noMicrophoneText)
          { QStringLiteral( "text" ), text },
          { QStringLiteral( "name" ), adds_contact || to_verify ? text : mode_name }, // a menu entry's label: the menu is already this chat's
        } );
      }
    }
  }
  if( header_actions != m_headerActions )
  {
    m_headerActions = header_actions;
    emit headerActionsChanged();
  }
  if( communication_actions != m_communicationActions )
  {
    m_communicationActions = communication_actions;
    emit communicationActionsChanged();
  }

  // The rows as they should be now; the model resets only when they differ from what it holds -- every user's
  // presence or profile change lands here, and a menu open over the actions must not see them vanish for nothing.
  QList<Row> rows;
  if( !contacts.isEmpty() )
  {
    for( const PluginManifest& manifest : state.plugins().manifests() )
    {
      for( const PluginMode& mode : manifest.modes )
      {
        // A mode with its own button in the conversation's header is offered there, never twice;
        // a communication mode without one is "Chat options"' own entry (communicationActions()).
        if( mode.headerAction || manifest.category == PluginManifest::Category::Communication )
          continue;
        // A mode for one is played from Apps, never with this chat's people.
        if( SmartPluginInvitePolicy::isSoloMode( mode ) )
          continue;
        if( is_group && mode.maxPlayers < contacts.size() + 1 )
          continue; // no room for the table
        int invitable = 0;
        for( const QUuid& contact : std::as_const( contacts ) )
        {
          if( SmartPluginInvitePolicy::isInvitable( verdict_of( manifest.id, mode.id, contact ) ) )
            ++invitable;
        }
        if( invitable == 0 )
          continue;
        Row row;
        row.pluginId = manifest.id;
        row.modeId = mode.id;
        row.category = PluginManifestFile::categoryName( manifest.category );
        row.needsPicker = is_group || mode.maxPlayers > 2;
        row.text = manifest.modes.size() > 1 ? tr( "%1 · %2", "plugin name · mode name" ).arg( manifest.name, mode.name ) : manifest.name;
        if( !state.plugins().miniAppInfo( manifest.id ).iconPng.isEmpty() )
          row.iconSource = MiniAppIconProvider::url( manifest.id, manifest.version );
        rows.append( row );
      }
    }
  }
  const auto same = []( const Row& a, const Row& b )
  {
    return a.pluginId == b.pluginId && a.modeId == b.modeId && a.category == b.category && a.needsPicker == b.needsPicker && a.text == b.text && a.iconSource == b.iconSource;
  };
  if( rows.size() == m_rows.size() && std::equal( rows.cbegin(), rows.cend(), m_rows.cbegin(), same ) )
    return;

  beginResetModel();
  for( const Row& row : std::as_const( m_rows ) )
    row.action->deleteLater(); // a menu built over it may still be open
  m_rows.clear();
  for( Row& row : rows )
  {
    row.action = new AppAction( row.text, QKeySequence(), this );
    row.action->setIconSource( row.iconSource );
    connect( row.action, &AppAction::triggered, this, [ this, action = row.action ]()
    {
      const int row_index = rowOfAction( action );
      if( row_index >= 0 )
        emit inviteRequested( m_chatId, m_rows.at( row_index ).pluginId, m_rows.at( row_index ).modeId, m_rows.at( row_index ).needsPicker );
    } );
    m_rows.append( row );
  }
  endResetModel();
  emit countChanged();
}

QVariantList PluginActionsModel::actionsOf( const QString& category ) const
{
  QVariantList actions;
  for( const Row& row : std::as_const( m_rows ) )
  {
    if( row.category == category )
      actions.append( QVariant::fromValue<QObject*>( row.action ) );
  }
  return actions;
}
