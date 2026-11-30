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


#ifndef MM_PLUGINACTIONSMODEL_H
#define MM_PLUGINACTIONSMODEL_H

#include "CoreTypes.h"
#include "PluginInviteVerdicts.h"

#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QUrl>
#include <QVariantList>

class AppAction;
class CoreClient;

/**
 * @class PluginActionsModel
 * @brief One AppAction per plugin mode the open conversation's contact(s) may be invited to -- the conversation's Play / Tools entries (context property `pluginActionsModel`).
 *
 * The screen states the chat (chatId); the rows follow
 * SmartPluginInvitePolicy's verdicts, asked of Core
 * (CoreClient::askInviteVerdicts()): a private chat lists the modes that
 * contact may be invited to (invitable or capability unknown), a
 * CustomGroup the modes with room for its members and at least one member
 * invitable, the chat with everyone none, an empty registry none anywhere.
 * Rebuilt on every fact that moves a verdict (the registry, a user's
 * presence or relationship, the group's members, the host's sessions),
 * when the newest question's answer comes: an older answer is dropped.
 * **An action states an intent, it never invites**: its trigger emits
 * inviteRequested(), and ConversationScreen.qml invites the one contact at
 * once or opens the participant picker. **A mode with its own
 * header button** (PluginMode::headerAction: a call) is not listed here: it
 * is offered by the conversation's header, never twice -- headerActions();
 * nor is a communication mode without one (the screen share): it is a
 * top-level "Chat options" entry -- communicationActions().
 *
 * One instance for the one conversation on screen (as
 * NotificationController's current chat): a stack keeps a conversation alive
 * under another screen, but only the top one has the menu.
 */
class PluginActionsModel : public QAbstractListModel
{
  Q_OBJECT
  Q_PROPERTY( VNumber chatId READ chatId WRITE setChatId NOTIFY chatIdChanged )
  Q_PROPERTY( int count READ rowCount NOTIFY countChanged )
  Q_PROPERTY( QVariantList gameActions READ gameActions NOTIFY countChanged )
  Q_PROPERTY( QVariantList toolActions READ toolActions NOTIFY countChanged )
  Q_PROPERTY( QVariantList headerActions READ headerActions NOTIFY headerActionsChanged )
  Q_PROPERTY( QVariantList communicationActions READ communicationActions NOTIFY communicationActionsChanged )
public:
  enum Role
  {
    PluginIdRole = Qt::UserRole + 1,
    ModeIdRole,
    CategoryRole,    /**< "game" or "utility". */
    ActionRole,      /**< The AppAction* (text "<plugin> -- <mode>"). */
    NeedsPickerRole, /**< True when the invitation goes through the participant picker (a mode of more than two, or a group chat); false invites the one contact at once. */
  };

  explicit PluginActionsModel( CoreClient& client, QObject* parent = nullptr );
  ~PluginActionsModel() override;

  [[nodiscard]] VNumber chatId() const noexcept;
  void setChatId( VNumber chat_id );

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

  /** @brief The actions of the game plugins, in row order -- the Play sub-menu's model. */
  [[nodiscard]] QVariantList gameActions() const;
  /** @brief The actions of the utility plugins -- the Tools sub-menu's model. */
  [[nodiscard]] QVariantList toolActions() const;

  /**
   * @brief The conversation header's buttons: one map per mode with PluginMode::headerAction the chat's contact may be rung in -- {pluginId, modeId, iconName, text, enabled, userId}.
   *
   * **A private chat only**, the plugin registered here (a category the
   * administrator turned off, a plugin not loaded: nothing), and the
   * contact's verdict invitable, of unknown capability, or the pager's
   * missed attempt (an offline contact is still rung: they will see that
   * someone called). While a live session runs here the button stays,
   * `enabled` false, and `text` says why; so does a mode that rings for
   * someone who is not a Contact ("You can call only your contacts": the
   * person sees the call exists and how to reach it). Never for a contact
   * blocked, on BeeBEEP 5.x or without the plugin. `text` is the button's
   * name and tooltip ("Voice call with Laura").
   */
  [[nodiscard]] QVariantList headerActions() const { return m_headerActions; }

  /**
   * @brief The other half of headerActions(): the communication modes without a header button, each a top-level "Chat options" entry -- the same maps and rules, plus `name`, the mode's own name, the entry's label.
   *
   * **Deliberately the same loop as the header's**: a way to talk stays
   * offered greyed with its reason (a live session here, a ring of ours
   * out), never hidden as a Play or Tools row is when nobody can be
   * invited. The screen share is one: its place is the menu, the call's the
   * header (PluginMode::headerAction), and the menu says the same as the
   * button would.
   */
  [[nodiscard]] QVariantList communicationActions() const { return m_communicationActions; }

  /** @brief The row of an action, or -1. */
  [[nodiscard]] int rowOfAction( const AppAction* action ) const;

signals:
  void chatIdChanged();
  void countChanged();
  void headerActionsChanged();
  void communicationActionsChanged();
  /** @brief An action was triggered: invite plugin_id's mode_id in chat_id -- through the picker when needs_picker, else the one contact at once. */
  void inviteRequested( VNumber chat_id, const QString& plugin_id, const QString& mode_id, bool needs_picker );

private:
  struct Row
  {
    QString pluginId;
    QString modeId;
    QString category;
    QString text;              /**< The action's label: "<plugin> -- <mode>", the plugin's name alone for a single mode. */
    bool needsPicker{ false };
    QUrl iconSource;           /**< The Mini App's own icon (MiniAppIconProvider); empty for a plugin with none. */
    AppAction* action{ nullptr }; /**< Owned by the model, deleted on rebuild (deleteLater(): a menu may still hold it). */
  };

  /** @brief Asks the verdicts of the chat's people, and rebuilds every row with the answer: at once when the chat invites nobody. */
  void rebuild();
  /** @brief Every row and header action from contacts (whom the chat is with, is_group for a CustomGroup's members) and their verdicts. */
  void apply( const QList<QUuid>& contacts, bool is_group, const PluginInviteVerdicts& verdicts );
  /** @brief The actions of one category as a list of QObject*. */
  [[nodiscard]] QVariantList actionsOf( const QString& category ) const;

  CoreClient& m_client;
  VNumber m_chatId{ ID_INVALID };
  quint64 m_generation{ 0 }; /**< Of the newest rebuild(): an answer to an older one is dropped. */
  QList<Row> m_rows; /**< Bounded by the registry: one row per plugin mode at most. */
  QVariantList m_headerActions; /**< headerActions(); bounded by the registry. */
  QVariantList m_communicationActions; /**< communicationActions(); bounded by the registry. */
};

#endif // MM_PLUGINACTIONSMODEL_H
