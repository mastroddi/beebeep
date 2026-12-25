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

#ifndef MM_CHATWINDOWS_H
#define MM_CHATWINDOWS_H

#include "ChatWindowServices.h"
#include "CoreTypes.h"

#include <QObject>
#include <QRect>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

#include <QWindowList>

#include <functional>
#include <map>
#include <memory>
#include <vector>

class ChatWindowModels;
class ChatWindowsSetting;
class QQmlComponent;
class QQuickItem;
class QQuickWindow;
class QWindow;

/**
 * @class ChatWindows
 * @brief Desktop-only. The chats that have a window of their own: which they are, each one's window and its models.
 *
 * **One chat in one place**: a chat asked for again is brought forward,
 * never opened twice. Nothing is made until the first one leaves the main
 * window, which only happens while ChatWindowsSetting is on.
 *
 * **What the composer holds goes with the chat**, both ways: the one who
 * moves it puts the old composer in the properties (`composer`), the new
 * conversation takes it. A window closed with its X keeps the draft alone.
 *
 * **A window goes a turn after it is closed**: its own button is what
 * closes it. Its pages go before it and its models after both: a page
 * still reads its models while it goes.
 *
 * **A chat given back leaves its window in sight until the main one has the
 * focus** (or a short limit): hidden at once while it had it, the window
 * manager gives the focus to the window used before, another person's chat,
 * just as the main one asks for it, and the next words may land in the
 * wrong chat. What is pressed or typed in it meanwhile goes nowhere. One in
 * full screen on a Mac stays until the Space has changed too: gone while the
 * screen still slides, macOS gives the focus to the next full screen.
 *
 * **And if the desktop gives the focus to another chat's window all the
 * same**, that window is deaf to keys, and the main one is asked for again,
 * until a moment after the hand-over, or until the person presses in it or
 * asks for it: words meant for one chat never land in another's composer.
 *
 * **A closed chat's models wait for a message still leaving**: the answer
 * to a send empties the draft, and the message model is who hears it.
 * Gone before the answer, the message would be sent and its text would be
 * back in the composer at the next opening. The chat counts as closed all
 * the same; opened again meanwhile, it gets those models back, so that the
 * answer finds the composer it is for.
 */
class ChatWindows : public QObject
{
  Q_OBJECT
  /** A chat may leave the main window: ChatWindowsSetting. */
  Q_PROPERTY( bool enabled READ isEnabled NOTIFY enabledChanged )
  /** The chats in a window of their own. */
  Q_PROPERTY( QVariantList openChats READ openChats NOTIFY openChatsChanged )
  /** As many chats as may have a window have one. */
  Q_PROPERTY( bool full READ isFull NOTIFY openChatsChanged )
  /** The chat whose own window has the focus; 0 with none. */
  Q_PROPERTY( QVariant activeChat READ activeChat NOTIFY activeChanged )

public:
  /** @brief The most chats in a window of their own at once. */
  static constexpr int c_maxWindows = 10;

  /**
   * @param services What the windows share with the main one; all must outlive this object.
   * @param setting Whether a chat may leave the main window; must outlive this object.
   * @param window_source ChatWindow.qml.
   * @param parent Optional QObject parent.
   */
  ChatWindows( const ChatWindowServices& services, ChatWindowsSetting& setting, const QUrl& window_source, QObject* parent = nullptr );
  ~ChatWindows() override;

  [[nodiscard]] bool isEnabled() const;
  [[nodiscard]] QVariantList openChats() const;
  [[nodiscard]] bool isFull() const;
  [[nodiscard]] bool isOpen( VNumber chat_id ) const;
  /** @brief Whether the window with the focus is one of these. */
  [[nodiscard]] bool isActive() const;
  [[nodiscard]] QVariant activeChat() const;
  /** @brief How many chats are open in a window, the closed ones still waiting not counted. */
  [[nodiscard]] int count() const;
  /** @brief How many chats hold models, the closed ones still waiting included. */
  [[nodiscard]] int modelCount() const;
  /** @brief chat_id's window, null while it has none. */
  [[nodiscard]] QQuickWindow* window( VNumber chat_id ) const;

  /**
   * @brief Whether chat_id, opened now, goes to a window of its own: every chat does, or it was detached before (ChatWindowsSetting). False at the limit.
   *
   * **The one place that decides it.** Asked only when the person opens a chat: no window opens by itself.
   */
  Q_INVOKABLE bool opensApart( VNumber chat_id ) const;

  /** @brief opensApart(), but for the limit: the person is told why the chat stays in the main window. */
  Q_INVOKABLE bool isKeptByTheLimit( VNumber chat_id ) const;

  /** @brief Every chat attached again and its place forgotten: "Reset BeeBEEP's window". One that holds what a draft does not keep stays open (ChatWindow.qml puts it back as new). */
  void resetLayout();

  /** @brief chat_id's models, made now unless it is open already; valid until close(). Null for an invalid chat. */
  ChatWindowModels* open( VNumber chat_id );

  /**
   * @brief Opens a window on a chat, in front and with the keyboard, over the column the chat leaves.
   * @param conversation The conversation's properties: `chatId`, `chatTitle`, ..., and `composer` when one is handed over.
   * @param column The main window's column, in screen coordinates.
   * @return False when it may not (off, the limit reached, a window already): nothing is made, the composer is still the caller's.
   */
  Q_INVOKABLE bool detach( const QVariantMap& conversation, const QRectF& column );

  /** @brief The chat goes back to the main window: it comes forward, attachRequested() follows with conversation, its composer in it; its own window goes once the focus has left it. */
  Q_INVOKABLE void attach( VNumber chat_id, const QVariantMap& conversation );

  /** @brief A window in full screen is a Space of its own here (macOS): given back, it waits for onActiveSpaceChanged(). */
  void setFullScreenIsASpace( bool is_a_space ) noexcept;
  /** @brief Another Space has come to the screen. */
  void onActiveSpaceChanged();

  /** @brief Brings chat_id's window to the front, from minimized too. @return Its conversation; null when it has no window. */
  Q_INVOKABLE QQuickItem* bringForward( VNumber chat_id );

  /** @brief The notices of chat_id's window (WindowNotices: its snackbar, its questions); null while it has none. */
  Q_INVOKABLE QObject* noticesOf( VNumber chat_id ) const;

  /**
   * @brief Gives window its chat's picture as its icon (ChatWindowIcon), grey while the person is, with a dot when unread: ChatWindow.qml asks at each change of any of them.
   * @param window The chat's own window.
   * @param chat_id The chat whose picture it is.
   * @param name The chat's name: drawn when it has no picture.
   * @param color_hex The chat's colour: drawn when it has no picture.
   * @param grey True for the picture without its colours.
   * @param unread True for the dot.
   */
  Q_INVOKABLE void dress( QQuickWindow* window, VNumber chat_id, const QString& name, const QString& color_hex, bool grey, bool unread ) const;

  /**
   * @brief Hides every chat's window with hide (WindowHider's own), as the person hides BeeBEEP: remembered for bringBack().
   *
   * Asked again with some away already (Hide twice; the main window alone shown by a notification, then Hide): those
   * stay remembered as they were the first time, and the others join them.
   * The main window's close button is not this: it puts that one away, and the chats stay where they are.
   */
  void putAway( const std::function<void( QWindow* window )>& hide );

  /**
   * @brief Shows main_window and the windows putAway() hid, each as it was, the one used last in front and alone with the keyboard.
   * @param main_window BeeBEEP's main window.
   * @param activate False while nobody is at the screen: shown, no focus asked.
   * @return False when putAway() hid none: nothing is done, the main window is the caller's.
   */
  bool bringBack( QWindow* main_window, bool activate );

  /**
   * @brief Whether one of windows is shown, the chats' own apart: what a click on the Mac's Dock icon asks.
   *
   * With a chat's window in sight and the main one hidden the click brings the main one back; a ring's or a game's
   * window holds it back, as without the feature.
   */
  [[nodiscard]] bool anyOtherShown( QWindowList windows ) const;

  /** @brief The open windows for a menu: `chatId`, `title` and `active` (it has the focus) each. */
  Q_INVOKABLE QVariantList menuEntries() const;
  /** @brief The Window menu's own commands, on the window in front, a game's and the main one included: minimized; as large as the screen and back. */
  Q_INVOKABLE void minimizeFront() const;
  Q_INVOKABLE void zoomFront() const;
  /** @brief Every window shown comes over the other programs', the one in front still in front. */
  Q_INVOKABLE void raiseAll() const;

  /** @brief chat_id's window is gone: its draft is written, its models go, at once or when the message leaving has its answer. */
  Q_INVOKABLE void close( VNumber chat_id );

  /**
   * @brief Where a chat's window goes: over column, its right edge on the column's (the header's last icon stays under the pointer).
   *
   * Never narrower than minimum, never lying exactly on one of taken: moved
   * down and back by a title's height then, shorter where the screen ends, so
   * that no title is covered; inside the screen that holds most of it.
   */
  [[nodiscard]] static QRect placeOver( const QRect& column, const QSize& minimum, const QList<QRect>& taken, const QList<QRect>& available_areas );

signals:
  /** @brief A chat's window goes: what it still held for the person (WindowNotices.handOver()) is the main window's. */
  void noticesLeft( const QVariant& held );
  void enabledChanged();
  void openChatsChanged();
  /** @brief A chat's window got or lost the focus: isActive(). */
  void activeChanged();
  /** @brief An open window's title changed: a contact renamed. */
  void titlesChanged();
  /** @brief The main window opens conversation in its column and comes to the front. */
  void attachRequested( const QVariantMap& conversation );
  /** @brief A page in a chat's window asks for another chat. */
  void conversationRequested( const QVariantMap& conversation );
  /** @brief A page in a chat's window asks for a section of Settings, which the main window has. */
  void settingsSectionRequested( const QString& source, const QString& name );
  /** @brief What was asked from a chat's window is shown in the main one: it comes to the front. */
  void mainWindowRequested();

protected:
  /** @brief A window given back takes no key and no press: its chat is already elsewhere. Meanwhile the other chats' take no key. */
  bool eventFilter( QObject* watched, QEvent* event ) override;

private:
  [[nodiscard]] bool wantsItsOwnWindow( VNumber chat_id ) const;

  struct Entry
  {
    std::unique_ptr<ChatWindowModels> models;
    std::unique_ptr<QQuickWindow> window; // after the models: gone before them
    bool closed = false; ///< Waiting for its window to go or for the answer to a send, then gone.
  };

  /** A window closed, to be let go at the next turn. */
  struct Leaving
  {
    VNumber chatId;
    std::unique_ptr<QQuickWindow> window;
    bool inSight = false; ///< Given back: shown until the main window has the focus.
  };

  /** A window hidden with BeeBEEP, to come back as it was. */
  struct PutAway
  {
    VNumber chatId;
    Qt::WindowStates states;
  };

  /** @brief Remembers the window with the focus as the last one used; the tray's menu, the ring's window or none changes nothing. */
  void noteLastUsed();
  /** @brief Closes chat_id: its draft written, its window hidden and let go, or left in sight for m_handBackTimer. */
  void leave( VNumber chat_id, bool in_sight );
  /** @brief The focus moved to focused while a window given back is still in sight: when it goes. */
  void watchFocus( const QWindow* focused );
  /** @brief Hides the windows given back, and lets them go. */
  void finishHandBack();
  /** @brief Whether window is an open chat's. */
  [[nodiscard]] bool isAChats( const QObject* window ) const;
  /** @brief A chat goes back from a Mac's full screen: no other chat's window takes a key until a press in one, or the time is over. */
  void startGuard();
  /** @brief The other chats' windows take keys again: also when the guard's time is over, whatever has the focus. */
  void endGuard();

  /** @brief The feature turned off: every window closes, but one that holds what a draft does not keep. */
  void closeAllIdle();
  /** @brief Lets the windows closed go, then the models nobody waits for. */
  void letGo();
  /** @brief Lets chat_id's models go if it is closed, with no window left and no message leaving. */
  void settle( VNumber chat_id );
  [[nodiscard]] static QQuickItem* conversationOf( const QQuickWindow& window );
  /** @brief Lets a window go, its pages first: a StackView would let its own go a turn later, after the models they read. */
  static void destroyWindow( std::unique_ptr<QQuickWindow> window );

  const ChatWindowServices m_services;
  ChatWindowsSetting& m_setting;
  const QUrl m_windowSource;
  std::unique_ptr<QQmlComponent> m_component; ///< Made at the first window.
  std::map<VNumber, Entry> m_entries;
  std::vector<Leaving> m_leaving;
  QTimer m_handBackTimer; ///< Ends the stay of the windows given back.
  QTimer m_guardTimer;    ///< How long the other chats' windows stay deaf after a hand-over.
  bool m_guarded = false; ///< The other chats' windows take no key.
  bool m_fullScreenIsASpace = false;
  bool m_spaceChanged = false; ///< Since the last attach().
  std::vector<PutAway> m_putAway;
  VNumber m_lastUsedChat{ ID_INVALID }; ///< The chat whose window was the last one used; none, the main window.
};

#endif // MM_CHATWINDOWS_H
