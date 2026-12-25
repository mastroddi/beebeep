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

#include "ChatWindows.h"
#include "ChatWindowIcon.h"
#include "ChatWindowLayout.h"
#include "ChatWindowModels.h"
#include "ChatWindowsSetting.h"
#include "CoreClient.h"
#include "DockReopenWatcher.h"
#include "Log.h"
#include "QuietShow.h"
#include "UserAvatarImageProvider.h"
#include "WindowGeometryController.h"
#include "WindowShower.h"

#include <QEvent>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>

#include <algorithm>
#include <chrono>
#include <utility>

namespace
{
constexpr int c_titleHeight = 32; ///< About a title bar's, whatever the desktop: how far a window is moved off another's.
constexpr std::chrono::milliseconds c_handBackLimit{ 400 }; ///< The longest a window given back waits for the main one to have the focus: a desktop may refuse it.
constexpr std::chrono::milliseconds c_spaceLimit{ 2000 };   ///< The same for one in full screen on a Mac: the screen slides to the main one's Space first, or never does (two screens).
constexpr std::chrono::milliseconds c_guardAfter{ 1000 };   ///< How long after it is gone the other chats' windows still take no key: a desktop gives the focus on at once.
constexpr std::chrono::milliseconds c_focusSettle{ 50 };    ///< From the focus gone to the window hidden: the desktop may learn of it after Qt does.
} // anonymous namespace

ChatWindows::ChatWindows( const ChatWindowServices& services, ChatWindowsSetting& setting, const QUrl& window_source, QObject* parent )
  : QObject( parent ), m_services( services ), m_setting( setting ), m_windowSource( window_source )
{
  setObjectName( QStringLiteral( "ChatWindows" ) );
  connect( &m_setting, &ChatWindowsSetting::enabledChanged, this, [ this ]()
  {
    if( !m_setting.isEnabled() )
      closeAllIdle();
    emit enabledChanged();
  } );
  // A chat with somebody no longer in the list closes, whoever removed them.
  connect( &m_services.client, &CoreClient::userRemoved, this, [ this ]( VNumber user_id )
  {
    close( user_id );
    m_services.layout.forget( user_id );
  } );
  // Queued: windows being hidden one after the other pass the focus on, and none of those is the one in use.
  connect( qGuiApp, &QGuiApplication::focusWindowChanged, this, &ChatWindows::noteLastUsed, Qt::QueuedConnection );
  m_handBackTimer.setSingleShot( true );
  connect( &m_handBackTimer, &QTimer::timeout, this, &ChatWindows::finishHandBack );
  m_guardTimer.setSingleShot( true );
  connect( &m_guardTimer, &QTimer::timeout, this, &ChatWindows::endGuard );
  connect( qGuiApp, &QGuiApplication::focusWindowChanged, this, &ChatWindows::watchFocus );
}

ChatWindows::~ChatWindows()
{
  for( Leaving& leaving : m_leaving )
    destroyWindow( std::move( leaving.window ) );
  for( auto& [ chat_id, entry ] : m_entries )
    destroyWindow( std::move( entry.window ) );
}

bool ChatWindows::isEnabled() const
{
  return m_setting.isEnabled();
}

QVariantList ChatWindows::openChats() const
{
  QVariantList chats;
  for( const auto& [ chat_id, entry ] : m_entries )
  {
    if( !entry.closed )
      chats.append( QVariant::fromValue( chat_id ) );
  }
  return chats;
}

bool ChatWindows::isFull() const
{
  return count() >= c_maxWindows;
}

bool ChatWindows::wantsItsOwnWindow( VNumber chat_id ) const
{
  return chat_id != ID_INVALID && isEnabled() && !isOpen( chat_id ) && ( m_setting.isEveryChat() || m_services.layout.isRemembered( chat_id ) );
}

bool ChatWindows::opensApart( VNumber chat_id ) const
{
  return wantsItsOwnWindow( chat_id ) && !isFull();
}

bool ChatWindows::isKeptByTheLimit( VNumber chat_id ) const
{
  return wantsItsOwnWindow( chat_id ) && isFull();
}

void ChatWindows::resetLayout()
{
  closeAllIdle();
  m_services.layout.forgetAll(); // after: a window that closes writes its place
}

bool ChatWindows::isOpen( VNumber chat_id ) const
{
  const auto it = m_entries.find( chat_id );
  return it != m_entries.end() && !it->second.closed;
}

bool ChatWindows::isActive() const
{
  return std::any_of( m_entries.begin(), m_entries.end(), []( const auto& entry ) { return entry.second.window && entry.second.window->isActive(); } );
}

QVariant ChatWindows::activeChat() const
{
  const auto it = std::find_if( m_entries.begin(), m_entries.end(), []( const auto& entry ) { return entry.second.window && entry.second.window->isActive(); } );
  return QVariant::fromValue( it != m_entries.end() ? it->first : VNumber( ID_INVALID ) );
}

int ChatWindows::count() const
{
  return static_cast<int>( std::count_if( m_entries.begin(), m_entries.end(), []( const auto& entry ) { return !entry.second.closed; } ) );
}

int ChatWindows::modelCount() const
{
  return static_cast<int>( m_entries.size() );
}

QQuickWindow* ChatWindows::window( VNumber chat_id ) const
{
  const auto it = m_entries.find( chat_id );
  return it != m_entries.end() ? it->second.window.get() : nullptr;
}

ChatWindowModels* ChatWindows::open( VNumber chat_id )
{
  if( chat_id == ID_INVALID )
    return nullptr;

  Entry& entry = m_entries[ chat_id ];
  if( entry.models && !entry.closed )
    return entry.models.get();
  finishHandBack(); // the same chat's old window may still be in sight, on these models

  if( !entry.models )
  {
    entry.models = std::make_unique<ChatWindowModels>( m_services );
    // Queued: the model is still in the middle of its answer when it says so, and may go because of it.
    connect( &entry.models->messages(), &ChatMessageListModel::sendPendingChanged, this, [ this, chat_id ]() { settle( chat_id ); }, Qt::QueuedConnection );
  }
  entry.closed = false;
  entry.models->messages().setChatId( chat_id );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "opens chat" << chat_id << "--" << count() << "open";
  emit openChatsChanged();
  return entry.models.get();
}

bool ChatWindows::detach( const QVariantMap& conversation, const QRectF& column )
{
  const VNumber chat_id = conversation.value( QStringLiteral( "chatId" ) ).value<VNumber>();
  if( chat_id == ID_INVALID || !isEnabled() || isFull() || isOpen( chat_id ) )
    return false;

  if( !m_component )
    m_component = std::make_unique<QQmlComponent>( m_services.context.engine(), m_windowSource );
  if( !m_component->isReady() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot open a chat's window:" << qPrintable( m_component->errorString() );
    return false;
  }

  endGuard(); // the person opens it
  ChatWindowModels* models = open( chat_id );
  QObject* created = m_component->createWithInitialProperties( { { QStringLiteral( "conversationProperties" ), conversation } }, &models->context() );
  QQuickWindow* window = qobject_cast<QQuickWindow*>( created );
  if( !window )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "made no window for chat" << chat_id << ":" << qPrintable( m_component->errorString() );
    delete created;
    close( chat_id );
    return false;
  }

  QList<QRect> taken;
  for( const auto& [ other_id, entry ] : m_entries )
  {
    if( entry.window && !entry.closed )
      taken.append( entry.window->geometry() );
  }
  QList<QRect> available_areas;
  for( const QScreen* screen : QGuiApplication::screens() )
    available_areas.append( screen->availableGeometry() );
  // The client area's place, never the frame's: it lies on the column, and the title bar on what is above it.
  window->setGeometry( placeOver( column.toAlignedRect(), window->minimumSize(), taken, available_areas ) );
  m_services.layout.restore( *window, chat_id ); // where the person had put it, if they did

  m_entries[ chat_id ].window.reset( window );
  connect( window, &QWindow::activeChanged, this, &ChatWindows::activeChanged );
  connect( window, &QWindow::windowTitleChanged, this, &ChatWindows::titlesChanged );
  WindowShower::showAsItWas( window );
  window->raise();
  window->requestActivate();
  m_services.layout.follow( *window, chat_id );
  return true;
}

void ChatWindows::attach( VNumber chat_id, const QVariantMap& conversation )
{
  if( !isOpen( chat_id ) )
    return;
  // **Deliberately only from a Mac's full screen**: there the focus may land on another chat's window while the screen
  // slides to the main window's Space. Elsewhere the desktop gives the focus where the person goes, Alt+Tab or a click,
  // and a guard would take it back from them.
  const QQuickWindow* given_back = window( chat_id );
  const bool from_a_space = m_fullScreenIsASpace && given_back && given_back->windowStates().testFlag( Qt::WindowFullScreen );
  leave( chat_id, true );
  m_services.layout.forget( chat_id );
  m_spaceChanged = false;
  if( from_a_space )
    startGuard();
  else
    endGuard();
  m_handBackTimer.start( c_handBackLimit );
  emit mainWindowRequested();
  emit attachRequested( conversation );
  watchFocus( QGuiApplication::focusWindow() ); // it may have gone already, or never been here
}

void ChatWindows::setFullScreenIsASpace( bool is_a_space ) noexcept
{
  m_fullScreenIsASpace = is_a_space;
}

void ChatWindows::onActiveSpaceChanged()
{
  m_spaceChanged = true;
  watchFocus( QGuiApplication::focusWindow() );
}

bool ChatWindows::isAChats( const QObject* window ) const
{
  return window && std::any_of( m_entries.begin(), m_entries.end(), [ window ]( const auto& entry ) { return !entry.second.closed && entry.second.window.get() == window; } );
}

void ChatWindows::startGuard()
{
  endGuard();
  m_guarded = true;
  for( const auto& [ chat_id, entry ] : m_entries )
  {
    if( !entry.closed && entry.window )
      entry.window->installEventFilter( this );
  }
  m_guardTimer.start( c_spaceLimit + c_guardAfter ); // counted again once the window is gone
}

void ChatWindows::endGuard()
{
  m_guardTimer.stop();
  if( !std::exchange( m_guarded, false ) )
    return;
  for( const auto& [ chat_id, entry ] : m_entries )
  {
    if( !entry.closed && entry.window )
      entry.window->removeEventFilter( this );
  }
}

void ChatWindows::watchFocus( const QWindow* focused )
{
  if( m_guarded && isAChats( focused ) )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "has the focus on another chat's window after a hand-over: asks for the main one again";
    // Not from inside the desktop's own change; and not at all if the person pressed in that window meanwhile.
    QMetaObject::invokeMethod( this, [ this ]()
    {
      if( m_guarded )
        emit mainWindowRequested();
    }, Qt::QueuedConnection );
  }
  if( !m_handBackTimer.isActive() || !focused )
    return; // no window of ours has it: another program may, the limit decides
  const bool still_there = std::any_of( m_leaving.begin(), m_leaving.end(), [ focused ]( const Leaving& leaving ) { return leaving.inSight && leaving.window.get() == focused; } );
  if( still_there )
    m_handBackTimer.start( c_handBackLimit );
  else
  {
    const bool in_a_space = m_fullScreenIsASpace && std::any_of( m_leaving.begin(), m_leaving.end(), []( const Leaving& leaving )
    {
      return leaving.inSight && leaving.window->windowStates().testFlag( Qt::WindowFullScreen );
    } );
    if( !in_a_space || m_spaceChanged )
      m_handBackTimer.start( c_focusSettle );
    else
      m_handBackTimer.start( c_spaceLimit );
  }
}

void ChatWindows::finishHandBack()
{
  m_handBackTimer.stop();
  bool any = false;
  for( Leaving& leaving : m_leaving )
  {
    if( !std::exchange( leaving.inSight, false ) )
      continue;
    any = true;
    leaving.window->hide();
  }
  if( !any )
    return;
  if( m_guarded )
    m_guardTimer.start( c_guardAfter );
  QMetaObject::invokeMethod( this, &ChatWindows::letGo, Qt::QueuedConnection );
}

bool ChatWindows::eventFilter( QObject* watched, QEvent* event )
{
  if( m_guarded && isAChats( watched ) )
  {
    switch( event->type() )
    {
    case QEvent::MouseButtonPress:
    case QEvent::TouchBegin:
      endGuard(); // the person went there
      return false;
    case QEvent::KeyPress:
    case QEvent::InputMethod:
      emit mainWindowRequested();
      return true;
    case QEvent::KeyRelease:
      return true;
    default:
      return false;
    }
  }
  switch( event->type() )
  {
  case QEvent::KeyPress:
  case QEvent::InputMethod:
  case QEvent::MouseButtonPress:
  case QEvent::TouchBegin:
    // **Asked again at each key or press it swallows**: Wayland's desktops refuse a request older than the person's last
    // act, and the window used before, another person's chat, would have the focus once this one goes.
    if( m_handBackTimer.isActive() )
    {
      m_handBackTimer.start( c_handBackLimit );
      emit mainWindowRequested();
    }
    return true;
  case QEvent::KeyRelease:
  case QEvent::MouseButtonDblClick:
  case QEvent::Wheel:
  case QEvent::Drop:
    return true;
  default:
    return QObject::eventFilter( watched, event );
  }
}

QQuickItem* ChatWindows::bringForward( VNumber chat_id )
{
  QQuickWindow* window = isOpen( chat_id ) ? this->window( chat_id ) : nullptr;
  if( !window )
    return nullptr;

  endGuard(); // asked for
  window->setWindowStates( window->windowStates() & ~Qt::WindowMinimized ); // maximized, it stays so
  if( !window->isVisible() )
    window->show();
  window->raise();
  window->requestActivate();
  return conversationOf( *window );
}

QObject* ChatWindows::noticesOf( VNumber chat_id ) const
{
  const QQuickWindow* window = isOpen( chat_id ) ? this->window( chat_id ) : nullptr;
  return window ? window->property( "notices" ).value<QObject*>() : nullptr;
}

void ChatWindows::putAway( const std::function<void( QWindow* window )>& hide )
{
  finishHandBack();
  endGuard();
  noteLastUsed();
  std::erase_if( m_putAway, [ this ]( const PutAway& one ) { return !isOpen( one.chatId ); } );
  for( const auto& [ chat_id, entry ] : m_entries )
  {
    if( entry.closed || !entry.window || !entry.window->isVisible() )
      continue;
    const Qt::WindowStates states = entry.window->windowStates();
    const auto known = std::find_if( m_putAway.begin(), m_putAway.end(), [ id = chat_id ]( const PutAway& one ) { return one.chatId == id; } );
    if( known == m_putAway.end() )
      m_putAway.push_back( PutAway{ chat_id, states } );
    else if( !states.testFlag( Qt::WindowMinimized ) )
      known->states = states; // brought back by itself meanwhile; minimized, it is where the first Hide put it
    hide( entry.window.get() );
  }
}

void ChatWindows::noteLastUsed()
{
  const QWindow* focused = QGuiApplication::focusWindow();
  if( !focused || focused->type() != Qt::Window || !focused->isVisible() || focused->windowStates().testFlag( Qt::WindowMinimized ) )
    return;
  const auto it = std::find_if( m_entries.begin(), m_entries.end(), [ focused ]( const auto& entry ) { return entry.second.window.get() == focused; } );
  m_lastUsedChat = it != m_entries.end() ? it->first : VNumber( ID_INVALID );
}

bool ChatWindows::bringBack( QWindow* main_window, bool activate )
{
  const std::vector<PutAway> away = std::exchange( m_putAway, {} );
  const VNumber front_chat = m_lastUsedChat;
  if( away.empty() || !main_window )
    return false;
  QuietShow::show( main_window, main_window->windowStates() & ~Qt::WindowMinimized );
  if( activate )
    main_window->raise();
  QWindow* front = main_window;
  for( const PutAway& one : away )
  {
    QQuickWindow* chat_window = isOpen( one.chatId ) ? window( one.chatId ) : nullptr;
    if( !chat_window )
      continue; // closed meanwhile
    QuietShow::show( chat_window, one.states );
    if( one.chatId == front_chat )
      front = chat_window;
    else if( activate && !one.states.testFlag( Qt::WindowMinimized ) )
      chat_window->raise();
  }
  if( activate )
  {
    front->raise();
    front->requestActivate();
  }
  return true;
}

bool ChatWindows::anyOtherShown( QWindowList windows ) const
{
  windows.removeIf( [ this ]( const QWindow* window )
  {
    return std::any_of( m_entries.begin(), m_entries.end(), [ window ]( const auto& entry ) { return entry.second.window.get() == window; } );
  } );
  return DockReopenWatcher::anyShown( windows );
}

QVariantList ChatWindows::menuEntries() const
{
  QVariantList entries;
  for( const auto& [ chat_id, entry ] : m_entries )
  {
    if( !entry.closed && entry.window )
      entries.append( QVariantMap{ { QStringLiteral( "chatId" ), QVariant::fromValue( chat_id ) }, { QStringLiteral( "title" ), entry.window->title() },
                                   { QStringLiteral( "active" ), entry.window->isActive() } } );
  }
  return entries;
}

void ChatWindows::minimizeFront() const
{
  if( QWindow* front = QGuiApplication::focusWindow() )
    front->showMinimized();
}

void ChatWindows::zoomFront() const
{
  QWindow* front = QGuiApplication::focusWindow();
  if( !front )
    return;
  if( front->windowStates().testFlag( Qt::WindowMaximized ) )
    front->showNormal();
  else
    front->showMaximized();
}

void ChatWindows::raiseAll() const
{
  QWindow* front = QGuiApplication::focusWindow();
  for( QWindow* window : QGuiApplication::topLevelWindows() )
  {
    if( window != front && window->type() == Qt::Window && window->isVisible() && !window->windowStates().testFlag( Qt::WindowMinimized ) )
      window->raise();
  }
  if( front )
    front->raise();
}

void ChatWindows::dress( QQuickWindow* window, VNumber chat_id, const QString& name, const QString& color_hex, bool grey, bool unread ) const
{
  auto* avatars = static_cast<QQuickImageProvider*>( m_services.context.engine()->imageProvider( QStringLiteral( "useravatar" ) ) );
  if( !window || !avatars )
    return;
  const QString id = UserAvatarImageProvider::idOf( chat_id, name, color_hex );
  window->setIcon( ChatWindowIcon::make( [ avatars, &id ]( int side )
  {
    QSize size;
    return avatars->requestImage( id, &size, QSize( side, side ) );
  }, grey, unread ) );
}

void ChatWindows::close( VNumber chat_id )
{
  leave( chat_id, false );
}

void ChatWindows::leave( VNumber chat_id, bool in_sight )
{
  const auto it = m_entries.find( chat_id );
  if( it == m_entries.end() || it->second.closed )
    return;

  Entry& entry = it->second;
  entry.closed = true;
  entry.models->messages().setChatId( ID_INVALID ); // writes the draft, cancels a search, as leaving the chat in the main window
  const bool sends = entry.models->messages().isSendPending();
  const bool had_window = entry.window != nullptr;
  QVariant held;
  if( had_window )
  {
    if( QObject* notices = entry.window->property( "notices" ).value<QObject*>() )
      QMetaObject::invokeMethod( notices, "handOver", Q_RETURN_ARG( QVariant, held ) );
    const bool was_active = entry.window->isActive();
    disconnect( entry.window.get(), &QWindow::activeChanged, this, nullptr );
    m_services.layout.save( *entry.window, chat_id );
    m_services.layout.unfollow( *entry.window );
    if( in_sight )
      entry.window->installEventFilter( this );
    else
      entry.window->hide();
    m_leaving.push_back( Leaving{ chat_id, std::move( entry.window ), in_sight } );
    // **Never now**: the window's own button or its own closing is what called.
    if( !in_sight )
      QMetaObject::invokeMethod( this, &ChatWindows::letGo, Qt::QueuedConnection );
    if( was_active )
      emit activeChanged();
  }
  else
    settle( chat_id );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "closes chat" << chat_id << ( sends ? "-- its models wait for the message leaving" : "" ) << "--" << count() << "open";
  emit openChatsChanged();
  if( held.isValid() )
    emit noticesLeft( held );
}

void ChatWindows::closeAllIdle()
{
  QList<VNumber> idle;
  for( const auto& [ chat_id, entry ] : m_entries )
  {
    const QQuickItem* conversation = entry.window && !entry.closed ? conversationOf( *entry.window ) : nullptr;
    if( conversation && conversation->property( "holdsMoreThanADraft" ).toBool() )
      qCDebug( lcUi ) << qPrintable( objectName() ) << "leaves the window of chat" << chat_id << "open: something in it waits to be sent";
    else if( !entry.closed )
      idle.append( chat_id );
  }
  for( const VNumber chat_id : std::as_const( idle ) )
    close( chat_id );
}

void ChatWindows::letGo()
{
  std::vector<Leaving> leaving;
  std::vector<Leaving> in_sight;
  for( Leaving& one : m_leaving )
    ( one.inSight ? in_sight : leaving ).push_back( std::move( one ) );
  m_leaving = std::move( in_sight );
  for( Leaving& gone : leaving )
  {
    destroyWindow( std::move( gone.window ) );
    settle( gone.chatId );
  }
}

void ChatWindows::settle( VNumber chat_id )
{
  const auto it = m_entries.find( chat_id );
  if( it == m_entries.end() || !it->second.closed || it->second.models->messages().isSendPending() )
    return;
  if( std::any_of( m_leaving.begin(), m_leaving.end(), [ chat_id ]( const Leaving& leaving ) { return leaving.chatId == chat_id; } ) )
    return; // letGo() comes back here
  m_entries.erase( it );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "lets the models of chat" << chat_id << "go";
}

QQuickItem* ChatWindows::conversationOf( const QQuickWindow& window )
{
  return window.property( "conversation" ).value<QQuickItem*>();
}

void ChatWindows::destroyWindow( std::unique_ptr<QQuickWindow> window )
{
  if( !window )
    return;
  if( const QQuickItem* pages = window->property( "pages" ).value<QQuickItem*>() )
  {
    const QList<QQuickItem*> children = pages->childItems();
    for( auto it = children.rbegin(); it != children.rend(); ++it ) // the one on top first
      delete *it;
  }
}

QRect ChatWindows::placeOver( const QRect& column, const QSize& minimum, const QList<QRect>& taken, const QList<QRect>& available_areas )
{
  QRect place( QPoint( 0, 0 ), column.size().expandedTo( minimum ) );
  place.moveTopRight( column.topRight() );
  place = WindowGeometryController::clampedFrame( place, available_areas );
  const auto covers = [ &place ]( const QRect& other )
  {
    return std::abs( other.top() - place.top() ) < c_titleHeight && std::abs( other.right() - place.right() ) < c_titleHeight;
  };
  for( qsizetype tries = taken.size(); tries > 0 && std::any_of( taken.begin(), taken.end(), covers ); --tries )
  {
    // Under a maximized main window there is no room below: it gets shorter, never back over the other's title.
    const QPoint corner = place.topRight() + QPoint( -c_titleHeight, c_titleHeight );
    place.translate( -c_titleHeight, c_titleHeight );
    for( const QRect& area : available_areas )
    {
      if( area.contains( corner ) )
        place = place.intersected( area );
    }
    place.setSize( place.size().expandedTo( minimum ) );
    place.moveTopRight( corner );
  }
  return WindowGeometryController::clampedFrame( place, available_areas );
}
