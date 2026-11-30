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

#ifndef MM_KEYRINGABSENTNOTICE_H
#define MM_KEYRINGABSENTNOTICE_H

#include <QObject>
#include <QString>

class CoreClient;
class QSettings;

/**
 * @class KeyringAbsentNotice
 * @brief The notice that this computer has no keyring, so the key to the data is kept in the settings file: once per start, until the person hides it.
 *
 * `withoutKeyring`: this run's master secret came from the settings file of
 * an installed BeeBEEP (CoreStateApp::isMasterWithoutKeyring()) -- the data
 * stays encrypted and the key readable only by its owner, but a copy of the
 * data folder opens everything. `due`: the notice, **at most once per
 * start**, unless the person closed it once with "Don't show this again"
 * ticked (`Security/KeyringAbsentNoticeHidden`, written at that close).
 * Settings > Security keeps a row with the same words while
 * `withoutKeyring`, and its switch (`shownAtStart`) undoes the choice.
 *
 * **The choice is forgotten when a keyring appears**: a later start whose
 * master is in a keyring removes the key, so the notice is news again if
 * the keyring ever goes.
 *
 * **Deliberately no password asked instead**: the only password a person
 * types is the network's; a forgotten one would lose the data.
 */
class KeyringAbsentNotice : public QObject
{
  Q_OBJECT
  /** @brief This run's key to the data is in the settings file, for want of a keyring. */
  Q_PROPERTY( bool withoutKeyring READ isWithoutKeyring NOTIFY withoutKeyringChanged )
  /** @brief The notice is to be shown: until close(). */
  Q_PROPERTY( bool due READ isDue NOTIFY dueChanged )
  /** @brief The notice is shown at a start: false once hidden with "Don't show this again", Settings > Security's switch. */
  Q_PROPERTY( bool shownAtStart READ isShownAtStart WRITE setShownAtStart NOTIFY shownAtStartChanged )
  /** @brief The notice's words, the same on top and in Settings > Security. */
  Q_PROPERTY( QString text READ text CONSTANT )

public:
  /**
   * @param client The door to Core's state; must outlive this object.
   * @param settings Where "Don't show this again" is kept; must outlive this object.
   * @param parent Optional QObject parent.
   */
  KeyringAbsentNotice( CoreClient& client, QSettings& settings, QObject* parent = nullptr );

  [[nodiscard]] bool isWithoutKeyring() const noexcept { return m_withoutKeyring; }
  [[nodiscard]] bool isDue() const noexcept { return m_due; }
  [[nodiscard]] bool isShownAtStart() const;
  void setShownAtStart( bool shown );
  [[nodiscard]] QString text() const;

  /**
   * @brief The person closed the notice: not again this run, and not at a start either when dont_show_again.
   * @param dont_show_again The checkbox "Don't show this again" was ticked.
   */
  Q_INVOKABLE void close( bool dont_show_again );

signals:
  void withoutKeyringChanged();
  void dueChanged();
  void shownAtStartChanged();

private:
  /** @brief Reads the fact; its first appearance in a run makes the notice due, a keyring forgets the choice. */
  void refresh();

  CoreClient& m_client;
  QSettings& m_settings;
  bool m_withoutKeyring{ false };
  bool m_due{ false };
  bool m_shownThisRun{ false }; /**< Due once already: never again this run. */
};

#endif // MM_KEYRINGABSENTNOTICE_H
