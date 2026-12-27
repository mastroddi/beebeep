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

#ifndef MM_TEXTRULES_H
#define MM_TEXTRULES_H

#include "PresetMessageRefusal.h"
#include "UserProfile.h"

#include <QString>
#include <QUuid>

/**
 * @namespace TextRules
 * @brief Which characters a name or profile field may hold and how long it may be, and how long a chat message may be.
 *
 * One place for every text limit, so Core (on send and on receive), the
 * console and QML (through AppController) can never disagree.
 *
 * **Two levels, on purpose**: clean*() only removes what nobody should be
 * able to put in a single-line label -- control and invisible formatting
 * characters (bidi overrides that make a name read differently from what
 * it is, the U+2028/2029 separators the 5.x wire format splits vCards on),
 * repeated spaces -- and cuts to the length limit; it never refuses
 * anything, so it is what peer data gets. validateName() adds the rules
 * that only make sense for the local user's own input: not empty, first
 * visible character a letter or a digit (the generated avatar draws it),
 * not over the limit.
 *
 * Name and profile limits count visible characters (grapheme clusters: an
 * emoji made of several code points counts once); the chat text limit
 * counts UTF-16 units, what QML's own `length` reports, so the composer's
 * counter and the check always agree.
 */
namespace TextRules
{

/** @brief A display name or group name, in visible characters. */
constexpr int c_maxNameLength = 50;
/** @brief A name's hard cap in UTF-8 bytes, against a few visible characters made of endless combining marks. */
constexpr int c_maxNameUtf8Bytes = 256;
constexpr int c_maxFirstNameLength = 50;
constexpr int c_maxLastNameLength = 50;
constexpr int c_maxEmailLength = 254;
constexpr int c_maxPhoneNumberLength = 32;
constexpr int c_maxLocationLength = 64;
constexpr int c_maxInfoLength = 500;
/** @brief A chat message's text, in UTF-16 units. */
constexpr int c_maxChatTextLength = 10000;
/**
 * @brief A message of the room of whoever is online now, in UTF-8 bytes: the longest one the room takes.
 *
 * What a reader keeps in the room as it is, and what a writer may send
 * while nothing of it can go over the Bluetooth mesh
 * (Core::maxDefaultChatTextBytes()). **A format bound, not a tuning
 * number**, so it is not a `[Scaling]` parameter. **Bytes, not
 * characters**: the composer's counter counts what the wire carries --
 * about one byte a Latin letter, two an accented one, four an emoji. A
 * longer text arriving (from a 5.x peer) is kept whole in its sender's
 * private chat, a preview of it in the room.
 */
constexpr int c_maxDefaultChatUtf8Bytes = 1000;
/**
 * @brief A beep over the Bluetooth mesh, in UTF-8 bytes: with the longest name and the slots it fits the one packet every phone around carries.
 *
 * The writer's limit too while a beep may go that way, and the reader's
 * for one from the air: every version drops a longer one.
 */
constexpr int c_maxMeshBeepUtf8Bytes = 200;

/** @brief A preset message's optional name, in visible characters: a short label, the text says the rest. */
constexpr int c_maxPresetMessageNameLength = 64;
/**
 * @brief How many preset messages one installation keeps.
 *
 * **A list to scroll, not a database**: the picker shows them all above
 * the composer, and a hand-edited or damaged 5.x file imported cannot
 * fill the table. At the cap a new one is refused and the import stops.
 */
constexpr int c_maxPresetMessages = 200;

/**
 * @enum NameProblem
 * @brief Why validateName() refused a name -- local only, never serialized.
 */
enum class NameProblem
{
  None,
  Empty,                       /**< Nothing visible left once cleaned. */
  FirstCharacterNotLetterOrDigit,
  TooLong,                     /**< Over c_maxNameLength visible characters. */
  TooManyBytes                 /**< Within c_maxNameLength visible characters, over c_maxNameUtf8Bytes: emoji sequences or combining marks. */
};

/**
 * @brief Cleans a single-line field: NFC, forbidden characters removed, whitespace (line breaks included) collapsed to single spaces, trimmed, cut to max_length visible characters.
 * @param text Untrusted or raw input.
 * @param max_length Maximum visible characters kept.
 * @return The cleaned text; possibly empty.
 */
[[nodiscard]] QString cleanSingleLine( const QString& text, int max_length );

/**
 * @brief cleanSingleLine()'s multi-line sibling for the info field: line breaks kept (CRLF/CR folded to LF, at most two in a row), other whitespace collapsed per line.
 */
[[nodiscard]] QString cleanMultiLine( const QString& text, int max_length );

/** @brief cleanSingleLine() at c_maxNameLength, also cut to c_maxNameUtf8Bytes -- what a display name or group name from a peer gets. */
[[nodiscard]] QString cleanName( const QString& text );

/**
 * @brief cleanName(), a name over the limits cut at its last whole word: what a domain, an account or a 5.x profile gives, proposed or taken as the local user's own.
 *
 * "Maria Antonietta della..." and not half a surname. A single word longer
 * than the limit is cut inside, as cleanName() does.
 */
[[nodiscard]] QString cleanNameToWholeWords( const QString& text );

/** @brief profile with every text field cleaned to its own limit (the display name through cleanName(), info multi-line); birth date, color and lastModified untouched. */
[[nodiscard]] UserProfile cleanProfile( const UserProfile& profile );

/**
 * @brief Checks a name the local user typed, before it is saved.
 * @param text The raw input; it is cleaned first, so surrounding spaces or a stray tab never count against it.
 * @return NameProblem::None if cleanName( text ) may be saved.
 */
[[nodiscard]] NameProblem validateName( const QString& text );

/**
 * @brief The stand-in display name for a user who has none -- "Bee-" plus six decimal digits folded from uuid.
 *
 * **Derived from the uuid, never random**: the same user gets the same
 * stand-in on every device and every restart, with nothing to persist and
 * no rename to re-announce to peers each time -- a random number would
 * need storing per user, would differ between this installation and the
 * next for the same never-met peer, and would re-roll on every start of a
 * node with no settings file. Six digits over the uuid's own 122 random
 * bits is a deliberate lossy fold: two peers collide once in a million,
 * which costs a duplicate label on a screen nobody keeps looking at,
 * while the uuid itself stays the only thing anything is ever keyed by.
 *
 * **Deliberately digits, not hex**: this reads as a name, not as a
 * machine identifier, and the uuid it is folded from is not something to
 * put in front of the user even though every peer already holds it
 * (it is gossiped).
 *
 * The result always passes validateName() -- it starts with 'b' and is 10
 * characters long -- so it can be persisted and sent like any name the
 * user typed. A null uuid yields "Bee-000000" rather than an empty name:
 * a caller reaching for a fallback has nothing better to offer.
 */
[[nodiscard]] QString fallbackName( const QUuid& uuid );

/** @brief uuid's fallbackName() when name is empty, name itself otherwise -- what every place that must show *something* calls. */
[[nodiscard]] QString nameOrFallback( const QString& name, const QUuid& uuid );

/**
 * @brief Whether name is a name of its own for uuid's user: neither empty nor uuid's fallbackName().
 *
 * Every list of people that sorts by name puts the ones without one last, so
 * a column of "Bee-123456" never pushes the named people down.
 */
[[nodiscard]] bool isOwnName( const QString& name, const QUuid& uuid );

/**
 * @brief The stand-in name of a group whose name is empty, or empty once cleaned -- "Hive-" plus six decimal digits folded from uuid.
 *
 * fallbackName()'s sibling, the same fold: the same group gets the same
 * label on every device and every run. Never translated, and it passes
 * validateName(). **Only shown, never carried**: Group::name() and
 * GroupPayload::name() return it, while signedName() keeps the bytes as
 * the admin signed them, so a signature and the digest are unchanged.
 */
[[nodiscard]] QString groupFallbackName( const QUuid& uuid );

/** @brief uuid's groupFallbackName() when name is empty, name itself otherwise. */
[[nodiscard]] QString groupNameOrFallback( const QString& name, const QUuid& uuid );

/** @brief True if text's first visible character is a letter or a digit of any script. */
[[nodiscard]] bool startsWithLetterOrDigit( const QString& text );

/**
 * @brief True if text holds '<' or '>': a name an installed app gives itself, its modes or its author is refused with one.
 *
 * Every screen shows such a name as written, but a control drawn by the
 * style's own label renders markup, and Qt crashes on an `<img>` there; so an
 * app's manifest never carries one in what is shown. Not for a person's
 * name: that is theirs to write, and shown as written.
 */
[[nodiscard]] bool hasMarkupBrackets( const QString& text ) noexcept;

/**
 * @brief text cut after max_length visible characters (grapheme clusters), never inside one.
 * @param text The text to cut; returned whole when it fits.
 * @param max_length Visible characters kept; 0 or less keeps nothing.
 * @return The longest prefix of whole grapheme clusters within max_length.
 */
[[nodiscard]] QString truncateAt( const QString& text, int max_length );

/**
 * @brief text cut to at most max_bytes once encoded in UTF-8, never inside a visible character.
 *
 * **Grapheme clusters, not code points or UTF-16 units**: a cut inside a
 * surrogate pair leaves half an emoji, one inside a cluster drops a
 * letter's accent or splits a flag or a family emoji -- whatever a person
 * sees as one character stays whole or goes whole.
 * @param text The text to cut; returned whole when it fits.
 * @param max_bytes The UTF-8 size the result may reach; 0 or less keeps nothing.
 * @return The longest prefix of whole grapheme clusters within max_bytes.
 */
[[nodiscard]] QString truncateAtByte( const QString& text, int max_bytes );

/** @brief The number of visible characters (grapheme clusters) in text. */
[[nodiscard]] int visibleLength( const QString& text );

/**
 * @brief What leaves of a text the person typed: its ends trimmed, every whitespace and newline before and after it cut.
 *
 * **Deliberately trimmed(), never simplified()**: the inside is the
 * person's -- blank lines between paragraphs, an indent, two spaces --
 * and only what was typed by mistake around it goes, as WhatsApp does.
 * The one rule for every typed text sent or edited; a forward carries the
 * original's text, and a code keeps its first line's indent: neither
 * comes here.
 */
[[nodiscard]] inline QString outgoingChatText( const QString& typed_text ) { return typed_text.trimmed(); }

/** @brief True if a chat message's text fits c_maxChatTextLength. */
[[nodiscard]] inline bool isChatTextWithinLimit( const QString& text ) noexcept { return text.size() <= c_maxChatTextLength; }

/**
 * @brief A received chat text cut to c_maxChatTextLength UTF-16 units, never inside a visible character.
 *
 * **Deliberately a cut, never a refusal**: this build never sends a longer
 * text, a later one may, and a text dropped leaves its sender without a
 * receipt -- or, for an edit, owing it for ever. What is kept is the
 * longest prefix of whole grapheme clusters within the limit.
 * @param text The text as received; returned whole when it fits.
 */
[[nodiscard]] QString cutToChatTextLimit( const QString& text );

/** @brief The size of text once encoded in UTF-8, in bytes. */
[[nodiscard]] int utf8Size( const QString& text );

/** @brief True if a message to the room of whoever is online now fits c_maxDefaultChatUtf8Bytes. */
[[nodiscard]] bool isDefaultChatTextWithinLimit( const QString& text );

/** @brief True if a beep fits c_maxMeshBeepUtf8Bytes, what one packet of the Bluetooth mesh carries. */
[[nodiscard]] bool isMeshBeepTextWithinLimit( const QString& text );

/**
 * @brief A preset message's name as it is kept: one line, cleaned like any label (cleanSingleLine()), never cut.
 *
 * **Never cut**: the length is judged by validatePresetMessage(), so the
 * user is told rather than finding a shorter name than the one typed.
 */
[[nodiscard]] QString cleanPresetMessageName( const QString& name );

/**
 * @brief Checks a preset message before it is kept: the text not blank and within c_maxChatTextLength, the name within c_maxPresetMessageNameLength once cleaned.
 *
 * **A preset that could never be sent is refused when saved**, not when
 * it is tapped: the text follows a chat message's own limit. The name is
 * optional; the text is kept exactly as written.
 * @param name The name as typed; cleaned first (cleanPresetMessageName()).
 * @param text The text as typed.
 * @return PresetMessageRefusal::None when both may be kept.
 */
[[nodiscard]] PresetMessageRefusal validatePresetMessage( const QString& name, const QString& text );

} // namespace TextRules

#endif // MM_TEXTRULES_H
