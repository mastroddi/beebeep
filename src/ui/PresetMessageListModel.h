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

#ifndef MM_PRESETMESSAGELISTMODEL_H
#define MM_PRESETMESSAGELISTMODEL_H

#include "CoreTypes.h"
#include "PresetMessage.h"

#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class CoreClient;

/**
 * @class PresetMessageListModel
 * @brief The user's preset messages, in the user's order, for the interface (context property `presetMessageListModel`): the composer's picker and the management screen.
 *
 * A view of the published PresetMessageList, Core's, which stays the one
 * owner and judge: every change asked here goes to it, and the rows
 * follow its presetMessagesChanged(). The picker asks matching() for the rows a filter
 * leaves; the management screen shows the model itself.
 *
 * **A snapshot, told row by row**: the model keeps its own copy of the
 * rows (at most TextRules::c_maxPresetMessages) and, when the list says it
 * changed, tells the views what happened -- a row changed, added, removed
 * or moved -- and resets only for anything else (the startup pass, a sort,
 * an import). A reset after a drag or a Move down would put the list back
 * at its top and lose the move's animation; and between a begin and an end
 * the views read the model's own rows, never Core's newer ones.
 */
class PresetMessageListModel : public QAbstractListModel
{
  Q_OBJECT
  Q_PROPERTY( int count READ rowCount NOTIFY presetMessagesChanged )
  Q_PROPERTY( bool full READ isFull NOTIFY presetMessagesChanged )
  Q_PROPERTY( int maxCount READ maxCount CONSTANT )
  Q_PROPERTY( int maxNameLength READ maxNameLength CONSTANT )
public:
  enum Role
  {
    PresetIdRole = Qt::UserRole + 1,
    NameRole,    /**< The optional name; empty for none. */
    TextRole,    /**< What is sent, as written. */
    LabelRole,   /**< The name, else the text's first line: what every list shows first. */
    PreviewRole, /**< The text's first line, shown under a name. */
  };

  explicit PresetMessageListModel( CoreClient& core_client, QObject* parent = nullptr );

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

  /** @brief True when TextRules::c_maxPresetMessages are kept: add() refuses. */
  [[nodiscard]] bool isFull() const noexcept;
  /** @brief How many preset messages may be kept. */
  [[nodiscard]] static int maxCount() noexcept;
  /** @brief How long a name may be, in visible characters. */
  [[nodiscard]] static int maxNameLength() noexcept;

  /**
   * @brief The preset messages whose name or text holds query, in the user's order -- the picker's rows.
   *
   * **Ignoring case and accents**: a word typed without its accent finds
   * the accented one ("perche" finds the Italian "why"), as a person
   * typing on a phone without the accented key expects.
   * @param query What the filter holds; blank offers every preset.
   * @return One map per row: `presetId`, `name`, `text`, `label`, `preview`.
   */
  [[nodiscard]] Q_INVOKABLE QVariantList matching( const QString& query ) const;

  /** @brief The text of preset_id, as written; empty when there is none. */
  [[nodiscard]] Q_INVOKABLE QString presetText( VNumber preset_id ) const;

  /** @brief The preset at row, in matching()'s shape; empty past the ends. */
  [[nodiscard]] Q_INVOKABLE QVariantMap presetAt( int row ) const;

  /** @brief preset_id as the edit screen reads it: `presetId`, `name`, `text`, `label`; empty when there is none. */
  [[nodiscard]] Q_INVOKABLE QVariantMap preset( VNumber preset_id ) const;

  /** @brief Why name could not be kept, in the interface's words; empty when it can (an empty name too: it is optional). */
  [[nodiscard]] Q_INVOKABLE QString nameProblem( const QString& name ) const;

  /** @brief Whether name and text would be kept: the text not blank and not too long, the name not too long. */
  [[nodiscard]] Q_INVOKABLE bool canSave( const QString& name, const QString& text ) const;

  /**
   * @brief Appends a new preset message (PresetMessageList::add()). @return False when refused.
   *
   * **Deliberately judged here, on the published list, then asked**: the
   * screen closes on a true at once, as it did when Core answered in the
   * same call. PresetMessageList::refusalOf() is the list's own rule, and
   * Core judges again: a list changed meanwhile from elsewhere (the
   * console) refuses there, the rows stay as they are and the log says
   * why. The new id reaches the rows with the list's change.
   */
  Q_INVOKABLE bool add( const QString& name, const QString& text );

  /** @brief Changes the name and the text of preset_id, in its place. @return False when refused -- judged as add() is. */
  Q_INVOKABLE bool update( VNumber preset_id, const QString& name, const QString& text );

  /** @brief Deletes preset_id. @return False when there is none. */
  Q_INVOKABLE bool remove( VNumber preset_id );

  /** @brief Moves preset_id to position, the others making room (clamped to the list's ends). @return False when there is none. */
  Q_INVOKABLE bool move( VNumber preset_id, int position );

  /** @brief Rewrites the user's order once, by label (PresetMessageList::sortByName()); the rows follow when the order changed. */
  Q_INVOKABLE void sortByName();

signals:
  /** @brief The list changed: rows added, changed, removed or moved. */
  void presetMessagesChanged();

private:
  /** @brief Brings m_rows to the published list, telling the views the one change it finds, or resetting. */
  void syncRows();
  /** @brief The rows as maps, matching()'s and preset()'s shape. */
  [[nodiscard]] static QVariantMap mapOf( const PresetMessage& preset );

  CoreClient& m_coreClient;
  QList<PresetMessage> m_rows; /**< The model's own copy of the published list; bounded by TextRules::c_maxPresetMessages. */
};

#endif // MM_PRESETMESSAGELISTMODEL_H
