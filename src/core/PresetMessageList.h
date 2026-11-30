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

#ifndef MM_PRESETMESSAGELIST_H
#define MM_PRESETMESSAGELIST_H

#include "CoreTypes.h"
#include "PresetMessage.h"
#include "PresetMessageRefusal.h"

#include <QList>
#include <QObject>
#include <QString>

/**
 * @class PresetMessageList
 * @brief Owns the resident list of preset messages in the user's own order: every add, change, move and removal goes through it and its rules.
 *
 * Held by Core (Core::presetMessages()), seeded once at startup from the
 * database by loadSavedPresetMessages(); the interface and the console
 * read it and change it here, and ServiceHost writes what it asks for --
 * the three *Requested() signals -- on the database thread.
 *
 * **One order, the user's own**: the list is shown as it is kept, moved
 * by hand (move()); sortByName() is a one-time action that rewrites that
 * order, never a mode, and nothing reorders it by use -- rows must not
 * move under the finger.
 *
 * **Ids minted here, synchronously**: from the highest id loaded or
 * minted in this run plus one, so the interface can name a preset the
 * moment it is added, before any write. Never ID_INVALID; an id freed by
 * a removal is not reused within the run.
 */
class PresetMessageList : public QObject
{
  Q_OBJECT
public:
  explicit PresetMessageList( QObject* parent = nullptr );

  /**
   * @brief Replaces the list with what the database held, in its stored order -- the startup pass.
   *
   * A row the rules no longer accept, or past TextRules::c_maxPresetMessages,
   * is kept out of the list and its removal requested. Emits
   * presetMessagesChanged() once.
   * @param presets loadPresetMessages()'s rows, ordered by position.
   */
  void loadSavedPresetMessages( const QList<PresetMessage>& presets );

  /** @brief Every preset message, in the user's order. */
  [[nodiscard]] inline const QList<PresetMessage>& presetMessages() const noexcept;

  /** @brief The preset message of id; an invalid one (ID_INVALID) when there is none. */
  [[nodiscard]] PresetMessage find( VNumber id ) const;

  /** @brief The position of id in the list; -1 when there is none. */
  [[nodiscard]] int indexOf( VNumber id ) const noexcept;

  /** @brief True when TextRules::c_maxPresetMessages are kept: add() refuses. */
  [[nodiscard]] bool isFull() const noexcept;

  /**
   * @brief Why presets would refuse name and text -- for a new preset message when id is ID_INVALID, else for a change of id -- or PresetMessageRefusal::None.
   *
   * add()'s and update()'s own rule, for a reader that holds a copy of
   * the list (the interface, deciding before it asks Core).
   */
  [[nodiscard]] static PresetMessageRefusal refusalOf( const QList<PresetMessage>& presets, VNumber id, const QString& name, const QString& text );

  /**
   * @brief Appends a new preset message at the end of the list.
   * @param name Optional; cleaned to one line (TextRules::cleanPresetMessageName()).
   * @param text What is sent, kept as written.
   * @param p_new_id Set to the minted id on success; may be null.
   * @return PresetMessageRefusal::None, or why nothing was added.
   */
  PresetMessageRefusal add( const QString& name, const QString& text, VNumber* p_new_id = nullptr );

  /**
   * @brief Changes the name and the text of id, in its place.
   * @return PresetMessageRefusal::None (also when nothing actually changed), or why nothing was changed.
   */
  PresetMessageRefusal update( VNumber id, const QString& name, const QString& text );

  /** @brief Removes id. @return PresetMessageRefusal::None, or UnknownId. */
  PresetMessageRefusal remove( VNumber id );

  /**
   * @brief Moves id to position, the others shifting to make room.
   * @param id The preset to move; an id not in the list is refused.
   * @param position The new index; clamped to the list's ends.
   * @return PresetMessageRefusal::None (also when it is already there), or UnknownId.
   */
  PresetMessageRefusal move( VNumber id, int position );

  /**
   * @brief Rewrites the user's order once, by label() in the system's language (NameCollator: case ignored, numbers by value); equal labels keep their order.
   * @return True if the order changed.
   */
  bool sortByName();

  /**
   * @brief Appends presets read from another installation (BeeBEEP 5.x) after the user's own, in their order: importing twice adds nothing.
   *
   * **Merge, never replace**: a preset whose text is already in the list,
   * compared as written, is skipped -- one imported a moment before
   * included. One the rules refuse (a text too long) or past
   * TextRules::c_maxPresetMessages is left out: the list stops at the cap.
   * Ids are minted here; one save request each, presetMessagesChanged()
   * once at the end when anything was added.
   * @param presets The presets, ids ignored.
   * @param p_already_known Set to how many were skipped as already here; may be null.
   * @param p_left_out Set to how many the rules or the cap left out; may be null.
   * @return How many were added.
   */
  int appendImported( const QList<PresetMessage>& presets, int* p_already_known = nullptr, int* p_left_out = nullptr );

signals:
  /** @brief The list changed: a preset added, changed, removed or moved, or the startup pass -- read presetMessages() again. */
  void presetMessagesChanged();

  /** @brief A preset message must be written (upserted by its id) at position. */
  void presetMessageSaveRequested( const PresetMessage& preset, int position );

  /** @brief The row of id must be deleted. */
  void presetMessageRemovalRequested( VNumber id );

  /** @brief Every row's position must be rewritten: ids in the list's order, position 0 first. */
  void presetMessageOrderSaveRequested( const QList<VNumber>& ids );

private:
  /** @brief The ids in the list's order -- what presetMessageOrderSaveRequested() carries. */
  [[nodiscard]] QList<VNumber> orderedIds() const;

  QList<PresetMessage> m_presetMessages;
  VNumber m_lastId = ID_INVALID; /**< The highest id loaded or minted in this run: the next one is one more. */
};

inline const QList<PresetMessage>& PresetMessageList::presetMessages() const noexcept { return m_presetMessages; }

#endif // MM_PRESETMESSAGELIST_H
