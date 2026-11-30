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

#ifndef MM_TRANSLATABLETEXT_H
#define MM_TRANSLATABLETEXT_H

#include <QByteArray>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>

/**
 * @class TranslatableText
 * @brief A text for people that travels as its English source and is translated only where the interface shows it.
 *
 * **Logs and the console are English, the interface alone is translated**:
 * a text that reaches a log line or a console reply or
 * event as well as the screen is never translated where it is made. It
 * keeps the source text of `QT_TRANSLATE_NOOP( context, source )` -- the
 * context the class's own tr() would use, so the translations already
 * written for it still match -- with its arguments and its plural count;
 * english() gives the log and the console their line, translated() gives
 * the interface its own at the moment it shows it. **Several parts joined
 * by a space** (followedBy()), for a summary made of sentences each with
 * its own plural. plain() holds a text that is never translated (a name,
 * a path, a library's own error); rendered() one the interface layer
 * composed in both forms.
 */
class TranslatableText
{
public:
  TranslatableText() = default;

  /**
   * @brief A text of the translations, its source marked with QT_TRANSLATE_NOOP( context, source ).
   * @param context The context of the translations: the class name tr() would use there.
   * @param source The English source text, with %1... for arguments and %n for the plural count.
   * @param arguments The values of %1, %2..., in order.
   * @param count The plural count, or -1 for none.
   * @param disambiguation The source's comment for translators, if it has one.
   */
  TranslatableText( const char* context, const char* source, const QStringList& arguments = {}, int count = -1, const char* disambiguation = nullptr );

  /** @brief A text that is never translated: shown as it is everywhere. */
  [[nodiscard]] static TranslatableText plain( const QString& text );

  /**
   * @brief A text composed where it is made, in both forms at once: what english() and translated() give.
   *
   * For the interface layer's own summaries, whose sentences nest translated
   * plurals in their arguments: the interface is the edge already, so it
   * makes the English twin from the same sources beside the translation.
   */
  [[nodiscard]] static TranslatableText rendered( const QString& english, const QString& translated );

  /** @brief This text and next, joined by one space, each translated by itself. */
  [[nodiscard]] TranslatableText followedBy( const TranslatableText& next ) const;

  [[nodiscard]] bool isEmpty() const noexcept;

  /** @brief The English text: what a log line and the console carry. */
  [[nodiscard]] QString english() const;

  /** @brief The text in the language of the translations installed now: what the interface shows. */
  [[nodiscard]] QString translated() const;

  [[nodiscard]] bool operator==( const TranslatableText& other ) const = default;

private:
  /** @brief One sentence: a source of the translations, or a plain text when the context is empty. A plain data holder. */
  struct Part
  {
    QByteArray context;
    QByteArray source;
    QByteArray disambiguation;
    QStringList arguments;
    int count{ -1 };
    QString plainEnglish;    ///< With an empty context: the text as it is, or rendered()'s English.
    QString plainTranslated; ///< With an empty context: the same, or rendered()'s translation.

    [[nodiscard]] bool operator==( const Part& other ) const = default;
  };

  [[nodiscard]] static QString render( const Part& part, bool translate );

  QList<Part> m_parts;
};

Q_DECLARE_METATYPE( TranslatableText )

#endif // MM_TRANSLATABLETEXT_H
