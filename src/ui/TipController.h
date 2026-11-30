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

#ifndef MM_TIPCONTROLLER_H
#define MM_TIPCONTROLLER_H

#include "TipText.h"

#include <QDate>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include <functional>

class QSettings;

/**
 * @class TipController
 * @brief The tip card on top of the Chats list: which tip it shows, "Got it", "No more tips", and the desktop menu's "Tip of the day".
 *
 * Keeps in the user's settings whether tips are on (`Tips/Enabled`, on by
 * default), the ids marked seen (`Tips/Seen`) and the day a tip was last
 * shown at the start (`Tips/LastShownDay`, ISO); TipSchedule decides. A
 * tip shown is not seen until "Got it": a card closed with the window comes
 * back another day. **Deliberately ids, never texts**: a tip reworded keeps
 * its id and stays seen; a seen id no longer among the tips is kept (a tip
 * back in a later version stays seen) and costs a few bytes.
 *
 * **The tip gives way** (setRoom()): it is the least important thing on the
 * screen, so the card shows only while nothing is on top of the window
 * (SmartTopBars' roomForTip). A tip due at the start while the top is busy
 * is **postponed, not lost**: it comes when the room does, and only then
 * does the day count as the day a tip was shown. A tip asked for from the
 * menu shows at once: the person asked.
 */
class TipController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QString currentTipId READ currentTipId NOTIFY currentTipChanged )
  Q_PROPERTY( QString currentTitle READ currentTitle NOTIFY currentTipChanged )
  Q_PROPERTY( QString currentText READ currentText NOTIFY currentTipChanged )
  Q_PROPERTY( QString currentPlainText READ currentPlainText NOTIFY currentTipChanged )
  Q_PROPERTY( bool cardShown READ isCardShown NOTIFY currentTipChanged )
  Q_PROPERTY( bool allSeen READ allSeen NOTIFY currentTipChanged )
  Q_PROPERTY( bool enabled READ isEnabled WRITE setEnabled NOTIFY enabledChanged )

public:
  /**
   * @param settings The user's settings, kept by the caller and outliving this.
   * @param tip_ids This platform's tips, in their order.
   * @param parent Optional QObject parent.
   */
  TipController( QSettings& settings, const QStringList& tip_ids, QObject* parent = nullptr );

  /**
   * @brief The tips' words for this platform: the card's title and text come from TipCatalogue in this language.
   * @param platform The platform the words are picked for: its own text of a tip, else its kind of device's, else everyone's.
   * @param key_text The key a text's %1 stands for, as this system writes it (the Find key, the Hide key).
   */
  void setWords( TipText::Platform platform, std::function<QString( TipText::Key )> key_text );

  /** @brief The tip the card shows; empty while it shows none. */
  [[nodiscard]] QString currentTipId() const;
  /** @brief The tip's title, translated; empty for a tip TipCatalogue does not have. */
  [[nodiscard]] QString currentTitle() const;
  /** @brief The tip's text, translated, its key filled in, for a StyledText label: escaped, the words between ** in bold. */
  [[nodiscard]] QString currentText() const;
  /** @brief The tip's text as a screen reader says it: translated, its key filled in, no markup, whole. */
  [[nodiscard]] QString currentPlainText() const;
  /**
   * @brief Every tip of this platform, in order, for the "All tips" page: each a map of title, text (StyledText, as
   * currentText()) and plainText (as currentPlainText()).
   */
  [[nodiscard]] Q_INVOKABLE QVariantList allTips() const;
  /** @brief The card is on screen: a tip, and room for it -- or asked for from the menu. */
  [[nodiscard]] bool isCardShown() const noexcept;
  /** @brief Whether the top of the window leaves room for the tip; a tip postponed for want of it comes once it does. */
  void setRoom( bool room );
  /** @brief True while the card shows a tip asked for although every tip is seen (the card says so). */
  [[nodiscard]] bool allSeen() const noexcept;
  [[nodiscard]] bool isEnabled() const noexcept;
  /** @brief Tips on or off -- "No more tips", and Settings' switch. Off hides the card. */
  void setEnabled( bool enabled );

  /** @brief At the start: the card shows the next tip not seen, at most once a day; today the system's day. */
  Q_INVOKABLE void showAtStart();
  /** @brief showAtStart() on a given day: the tests'. */
  void showAtStart( const QDate& today );
  /** @brief "Got it": the tip shown is seen, the card closes. */
  Q_INVOKABLE void gotIt();
  /** @brief "No more tips": tips off, the card closes. */
  Q_INVOKABLE void noMoreTips();
  /** @brief The desktop menu's "Tip of the day": the next tip not seen now, tips on or off, any day. */
  Q_INVOKABLE void showNow();

signals:
  void currentTipChanged();
  void enabledChanged();

private:
  void show( const QString& tip_id, bool all_seen );
  [[nodiscard]] QStringList seenIds() const;
  [[nodiscard]] QString wordsOf( const QString& tip_id ) const;
  [[nodiscard]] QString titleOf( const QString& tip_id ) const;

  QSettings& m_settings;
  QStringList m_tipIds;
  TipText::Platform m_platform = TipText::Platform::All;
  std::function<QString( TipText::Key )> m_keyText;
  QString m_currentTipId;
  bool m_allSeen = false;
  bool m_enabled = true;
  bool m_room = true;
  bool m_askedNow = false;
  QDate m_postponedDay;
};

#endif // MM_TIPCONTROLLER_H
