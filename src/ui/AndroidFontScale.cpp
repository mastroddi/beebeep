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

#include "AndroidFontScale.h"
#include "Log.h"

#include <QFont>
#include <QGuiApplication>
#include <QScreen>

#if defined( Q_OS_ANDROID )
#include <QCoreApplication>
#include <QJniObject>
#endif

namespace
{

/** Android's own bounds for the font scale (Settings goes from 0.85 to 2): anything outside is a misreading. */
constexpr double c_minimumScale = 0.5;
constexpr double c_maximumScale = 3.0;
/** TypedValue.COMPLEX_UNIT_SP. */
#if defined( Q_OS_ANDROID )
constexpr jint c_complexUnitSp = 2;
#endif

double systemScaledSize( double dp )
{
#if defined( Q_OS_ANDROID )
  const QJniObject context = QNativeInterface::QAndroidApplication::context();
  if( !context.isValid() )
    return dp;
  const QJniObject resources = context.callObjectMethod( "getResources", "()Landroid/content/res/Resources;" );
  if( !resources.isValid() )
    return dp;
  const QJniObject metrics = resources.callObjectMethod( "getDisplayMetrics", "()Landroid/util/DisplayMetrics;" );
  if( !metrics.isValid() )
    return dp;
  const float density = metrics.getField<jfloat>( "density" );
  if( density <= 0 )
    return dp;
  const jfloat pixels = QJniObject::callStaticMethod<jfloat>( "android/util/TypedValue", "applyDimension", "(IFLandroid/util/DisplayMetrics;)F",
                                                              c_complexUnitSp, static_cast<jfloat>( dp ), metrics.object() );
  return pixels / density;
#else
  return dp;
#endif
}

/** A size in density-independent pixels as the points Qt draws it at: on Android a point is a logical pixel, a dp. */
double toPoints( double dp )
{
  const QScreen* screen = QGuiApplication::primaryScreen();
  return screen != nullptr && screen->logicalDotsPerInch() > 0 ? dp * 72.0 / screen->logicalDotsPerInch() : dp;
}

}

AndroidFontScale::AndroidFontScale( ScaledSizeFunction scaled_size )
  : m_scaledSize( scaled_size ? std::move( scaled_size ) : ScaledSizeFunction( systemScaledSize ) )
{
}

bool AndroidFontScale::update()
{
  const double read = m_scaledSize( c_bodySp ) / c_bodySp;
  const double scale = ( read >= c_minimumScale && read <= c_maximumScale ) ? read : 1;
  const double point_size = toPoints( c_bodySp * scale );
  m_scale = scale;
  QFont font = QGuiApplication::font();
  if( font.pointSizeF() > 0 && qFuzzyCompare( font.pointSizeF(), point_size ) )
    return false;
  font.setPointSizeF( point_size ); // a pixel-sized font becomes point-sized
  QGuiApplication::setFont( font );
  qCDebug( lcUi ) << "AndroidFontScale: the system draws its" << c_bodySp << "sp body text at" << c_bodySp * scale
                  << "dp -- the application's font is now" << font.pointSizeF() << "points";
  return true;
}
