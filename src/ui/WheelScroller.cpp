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

#include "WheelScroller.h"

#include <QEasingCurve>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QStyleHints>
#include <QWheelEvent>

#include <QtQuick/private/qquickflickable_p.h>
#include <QtQuick/private/qquickflickable_p_p.h>
#include <QtQuick/private/qquickflickablebehavior_p.h>
#include <QtQuick/private/qquickgridview_p.h>
#include <QtQuick/private/qquickitemview_p.h>
#include <QtQuick/private/qquicklistview_p.h>

#include <algorithm>
#include <cmath>

namespace
{

constexpr qreal c_anglePerNotch = 120.0;
constexpr qreal c_pixelsPerLine = 24.0; // Qt's own, in QQuickFlickable::wheelEvent()
constexpr int c_movementMsecs = 300;    // Qt's own for a notch
constexpr int c_jumpMsecs = 1;          // in place at the next frame, with the movement's signals as ever

/** What a Flickable keeps for its subclasses: its ends, as each kind of list computes them, and the start of a movement. */
struct FlickableAccess : QQuickFlickable
{
  static bool scrollsVertically( const QQuickFlickable& flickable ) { return ( flickable.*( &FlickableAccess::yflick ) )(); }
  static bool scrollsHorizontally( const QQuickFlickable& flickable ) { return ( flickable.*( &FlickableAccess::xflick ) )(); }
  static qreal firstY( const QQuickFlickable& flickable ) { return -( flickable.*( &FlickableAccess::minYExtent ) )(); }
  static qreal lastY( const QQuickFlickable& flickable ) { return std::max( firstY( flickable ), -( flickable.*( &FlickableAccess::maxYExtent ) )() ); }
  static void startMovement( QQuickFlickable& flickable ) { ( flickable.*( &FlickableAccess::movementStarting ) )(); }
};

/** Whether Qt would move by the angle turned, with its linear movement, and by nothing else: a wheel, or a touchpad that tells no pixels. */
bool isPlainVerticalNotch( QQuickFlickable& flickable, const QWheelEvent& event )
{
  if( event.phase() != Qt::NoScrollPhase || event.angleDelta().y() == 0 )
    return false;
  if( !flickable.isInteractive() || !FlickableAccess::scrollsVertically( flickable ) )
    return false;
  if( event.angleDelta().x() != 0 && FlickableAccess::scrollsHorizontally( flickable ) )
    return false;
  // QT_QUICK_FLICKABLE_WHEEL_DECELERATION set by the person: the accelerated wheel they asked for.
  return QQuickFlickablePrivate::get( &flickable )->wheelDeceleration > _q_MaximumWheelDeceleration;
}

/** A list that comes to rest on a row: Qt settles it at the end of its own movement only. */
bool snapsToRows( const QQuickFlickable& flickable )
{
  const auto* view = qobject_cast<const QQuickItemView*>( &flickable );
  const auto* list = qobject_cast<const QQuickListView*>( &flickable );
  const auto* grid = qobject_cast<const QQuickGridView*>( &flickable );
  return ( view && view->highlightRangeMode() == QQuickItemView::StrictlyEnforceRange )
         || ( list && list->snapMode() != QQuickListView::NoSnap )
         || ( grid && grid->snapMode() != QQuickGridView::NoSnap );
}

bool isBottomToTop( const QQuickFlickable& flickable )
{
  const auto* view = qobject_cast<const QQuickItemView*>( &flickable );
  return view && view->verticalLayoutDirection() == QQuickItemView::BottomToTop;
}

bool isMotionReduced( const QQuickFlickable& flickable )
{
  const QQmlEngine* engine = qmlEngine( &flickable );
  const QObject* theme = engine ? engine->rootContext()->contextProperty( QStringLiteral( "theme" ) ).value<QObject*>() : nullptr;
  return theme && theme->property( "reducedMotion" ).toBool();
}

}

WheelScroller::WheelScroller( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "WheelScroller" ) );
}

bool WheelScroller::eventFilter( QObject* watched, QEvent* event )
{
  if( event->type() == QEvent::Wheel )
  {
    auto* flickable = qobject_cast<QQuickFlickable*>( watched );
    if( flickable && scroll( *flickable, *static_cast<QWheelEvent*>( event ) ) )
    {
      event->accept();
      return true;
    }
  }
  return QObject::eventFilter( watched, event );
}

bool WheelScroller::scroll( QQuickFlickable& flickable, const QWheelEvent& event )
{
  const qreal notch = QGuiApplication::styleHints()->wheelScrollLines() * c_pixelsPerLine;
  if( notch <= 0.0 || !isPlainVerticalNotch( flickable, event ) || snapsToRows( flickable ) )
    return false;

  const bool is_moving_it = mp_flickable == &flickable && !m_isInterrupted;
  const qreal step = -event.angleDelta().y() / c_anglePerNotch * notch;
  if( is_moving_it )
  {
    // Turned back, the wheel starts from the end itself, not from what was asked beyond it.
    if( aimAt( m_target + ( m_beyond * step > 0.0 ? m_beyond : 0.0 ) + step ) )
      moveToTarget();
    return true;
  }

  const qreal from = flickable.contentY();
  if( std::clamp( from + step, FlickableAccess::firstY( flickable ), FlickableAccess::lastY( flickable ) ) == from )
    return false; // at rest at its end: the wheel is for the list around it
  follow( flickable );
  aimAt( from + step );
  moveToTarget();
  return true;
}

void WheelScroller::follow( QQuickFlickable& flickable )
{
  release();
  mp_flickable = &flickable;
  m_height = flickable.height();
  connect( &flickable, &QQuickFlickable::movingVerticallyChanged, this, [ this ]()
  {
    if( mp_flickable && !mp_flickable->isMovingVertically() )
      onMovementEnded();
  } );
  // A finger or the mouse takes over a content that is still moving: the movement goes on, and it is no longer the wheel's.
  connect( &flickable, &QQuickFlickable::dragStarted, this, &WheelScroller::release );
  connect( &flickable, &QQuickFlickable::flickStarted, this, &WheelScroller::release );
  connect( &flickable, &QQuickFlickable::contentHeightChanged, this, &WheelScroller::onEndsMoved );
  connect( &flickable, &QQuickFlickable::originYChanged, this, &WheelScroller::onEndsMoved );
  connect( &flickable, &QQuickItem::xChanged, this, &WheelScroller::onGeometryChanged );
  connect( &flickable, &QQuickItem::yChanged, this, &WheelScroller::onGeometryChanged );
  connect( &flickable, &QQuickItem::widthChanged, this, &WheelScroller::onGeometryChanged );
  connect( &flickable, &QQuickItem::heightChanged, this, &WheelScroller::onGeometryChanged );
}

void WheelScroller::release()
{
  if( mp_flickable )
    disconnect( mp_flickable, nullptr, this, nullptr );
  mp_flickable.clear();
  m_isInterrupted = false;
  m_beyond = 0.0;
}

bool WheelScroller::aimAt( qreal asked )
{
  const qreal target = std::clamp( asked, FlickableAccess::firstY( *mp_flickable ), FlickableAccess::lastY( *mp_flickable ) );
  const bool is_another = target != m_target;
  m_target = target;
  m_beyond = asked - target;
  return is_another;
}

void WheelScroller::onMovementEnded()
{
  if( mp_flickable->contentY() == m_place || !isBottomToTop( *mp_flickable ) )
  {
    release();
    return;
  }
  m_isInterrupted = true;
  m_lowerEdge = mp_flickable->contentY() + m_height;
  // The change of geometry that may have done it says so before the next event; nothing else is waited for.
  QMetaObject::invokeMethod( this, [ this ]()
  {
    if( m_isInterrupted )
      release();
  }, Qt::QueuedConnection );
}

void WheelScroller::onEndsMoved()
{
  if( mp_flickable && !m_isInterrupted && aimAt( m_target + m_beyond ) )
    moveToTarget();
}

void WheelScroller::onGeometryChanged()
{
  if( !mp_flickable )
    return;
  const qreal grown = mp_flickable->height() - m_height;
  m_height = mp_flickable->height();
  if( !m_isInterrupted )
  {
    onEndsMoved();
    return;
  }
  m_isInterrupted = false;
  if( std::abs( mp_flickable->contentY() + m_height - m_lowerEdge ) >= 1.0 )
  {
    release(); // moved elsewhere on purpose
    return;
  }
  aimAt( m_target + m_beyond - grown );
  moveToTarget();
}

void WheelScroller::moveToTarget()
{
  QQuickFlickable& flickable = *mp_flickable;
  QQuickFlickablePrivate* flickable_private = QQuickFlickablePrivate::get( &flickable );
  flickable_private->moveReason = QQuickFlickablePrivate::Mouse;
  flickable_private->vMoved = true;
  flickable_private->resetTimeline( flickable_private->vData );
  // Not a settling at the ends: Qt would end one, wherever it is, when the content's estimated height changes.
  flickable_private->vData.fixingUp = false;
  FlickableAccess::startMovement( flickable );
  // A whole pixel, or the text at rest is blurred; the target keeps the fraction for the next event.
  m_place = std::clamp( std::round( m_target ), FlickableAccess::firstY( flickable ), FlickableAccess::lastY( flickable ) );
  flickable_private->timeline.move( flickable_private->vData.move, -m_place, QEasingCurve( QEasingCurve::OutExpo ),
                                    isMotionReduced( flickable ) ? c_jumpMsecs : c_movementMsecs );
}
