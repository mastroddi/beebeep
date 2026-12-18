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

#include "ThemeController.h"

#include "ColorContrast.h"
#include "Log.h"
#include "LogText.h"
#include "PrivateFolder.h"
#include "QuickStyleFont.h"
#include "SystemColorSchemeInterface.h"

#include <QEvent>
#include <QFile>
#include <QFontDatabase>
#include <QFontInfo>
#include <QGlyphRun>
#include <QAccessibilityHints>
#include <QGuiApplication>
#include <QMetaProperty>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QScreen>
#include <QSettings>
#include <QStyleHints>
#include <QTextLayout>
#include <QUrl>
#include <QWindow>

#include <algorithm>
#include <cmath>

namespace
{

constexpr auto c_customThemeFileName = "beebeep-custom-theme.qml";
constexpr auto c_compiledThemeUrl = "qrc:/themes/beebeep-custom-theme.qml";
constexpr auto c_themeContextPropertyName = "theme";
constexpr auto c_themeDarkPropertyName = "dark";
constexpr auto c_themeSystemFontPropertyName = "systemFontPointSize";
constexpr auto c_themeBodyFontPropertyName = "fontSizeBody";
constexpr auto c_themePlatformPropertyName = "platform";
constexpr auto c_themeWindowClassPropertyName = "windowClass";
constexpr auto c_themeReducedMotionPropertyName = "reducedMotion";
// Material 3's breakpoints, the lower edge of medium, expanded and large.
constexpr qreal c_mediumWidth = 600;
constexpr qreal c_expandedWidth = 840;
constexpr qreal c_largeWidth = 1200;
constexpr auto c_themeModeSettingsKey = "Appearance/Theme";
constexpr auto c_textSizeSettingsKey = "Appearance/TextSize";
// The largest body text a step gives, in device-independent pixels: what every screen was proved to hold in the longest
// words of every language on a phone's width (23 points at 96 dots per inch).
constexpr qreal c_largestSteppedPixels = 30;

} // anonymous namespace

ThemeController::ThemeController( const QDir& themes_dir, QSettings& settings, SystemColorSchemeInterface& system_color_scheme, QObject* parent )
 : QObject( parent )
 , m_themesDir( themes_dir )
 , m_settings( settings )
 , m_systemColorScheme( system_color_scheme )
 , m_platform( buildPlatform() )
{
  m_systemPointSize = []() { return QFontDatabase::systemFont( QFontDatabase::GeneralFont ).pointSizeF(); };
  setObjectName( QStringLiteral( "ThemeController" ) );

  bool ok = false;
  const QString stored_mode = m_settings.value( QLatin1String( c_themeModeSettingsKey ), themeModeToString( ThemeMode::System ) ).toString();
  m_themeMode = themeModeFromString( stored_mode, &ok );
  if( !ok )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "ignoring unknown persisted theme mode" << stored_mode << "-- using" << themeModeToString( m_themeMode );

  if( const QString stored_size = m_settings.value( QLatin1String( c_textSizeSettingsKey ) ).toString(); !stored_size.isEmpty() )
  {
    const TextSize size = textSizeFromString( stored_size, &ok );
    if( ok )
      m_ownTextSize = size;
    else
      qCWarning( lcUi ) << qPrintable( objectName() ) << "ignoring unknown persisted text size" << stored_size << "-- using" << textSizeName();
  }

  // Before any window exists, so the platform style's first frame is
  // already in the scheme in effect.
  requestPlatformColorScheme();
  m_dark = computeDark();
  connect( &m_systemColorScheme, &SystemColorSchemeInterface::colorSchemeChanged, this, &ThemeController::applyDark );
  if( qApp != nullptr )
    qApp->installEventFilter( this );
  if( qGuiApp != nullptr )
    connect( QGuiApplication::styleHints()->accessibility(), &QAccessibilityHints::motionPreferenceChanged, this, &ThemeController::applyReducedMotion );
}

void ThemeController::setOnlyOursRoot( const QString& root )
{
  m_onlyOursRoot = root;
}

void ThemeController::setSystemPointSizeSource( SystemPointSizeFunction source )
{
  if( source )
    m_systemPointSize = std::move( source );
}

void ThemeController::setTextSizeDefault( const std::optional<QString>& name )
{
  m_defaultTextSize = textSizeFromString( name.value_or( QString() ) );
}

void ThemeController::publishTo( QQmlApplicationEngine& engine )
{
  mp_engine = &engine;
  loadTheme();
  if( mp_theme != nullptr )
  {
    // A theme that moves its body while running (the console's gui_theme) moves the application's font with it.
    const QMetaProperty body = mp_theme->metaObject()->property( mp_theme->metaObject()->indexOfProperty( c_themeBodyFontPropertyName ) );
    if( body.hasNotifySignal() )
      connect( mp_theme, body.notifySignal(), this, metaObject()->method( metaObject()->indexOfMethod( "applyBodyFont()" ) ) );
  }
  followSystemFont();

  // Always applied once here, even when m_dark is still false: the theme
  // object's own "dark" property starts at whatever literal its file
  // carries, which is not necessarily false.
  m_dark = computeDark();
  if( mp_theme )
    mp_theme->setProperty( c_themeDarkPropertyName, m_dark );
  applyPlatform();
  applyWindowClass();
  applyReducedMotion();
}

void ThemeController::loadTheme()
{
  const QString disk_path = m_themesDir.filePath( QLatin1String( c_customThemeFileName ) );
  if( QFile::exists( disk_path ) && !m_onlyOursRoot.isEmpty() && !PrivateFolder::isOnlyOurs( disk_path, m_onlyOursRoot ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "not loading" << qPrintable( LogText::ownPath( disk_path ) )
                      << "-- it, or a folder above it, is not this user's alone -- using the compiled-in theme";
  }
  else if( QFile::exists( disk_path ) )
  {
    QString error;
    mp_theme = createThemeObject( *mp_engine, QUrl::fromLocalFile( disk_path ), &error );
    if( mp_theme )
    {
      m_loadedFromDisk = true;
      qCDebug( lcUi ) << qPrintable( objectName() ) << "loaded theme from disk" << qPrintable( LogText::ownPath( disk_path ) );
      return;
    }
    qCWarning( lcUi ) << qPrintable( objectName() ) << "failed to load" << qPrintable( LogText::ownPath( disk_path ) ) << "--" << error << "-- falling back to the compiled-in theme";
  }
  else
  {
    // The normal case on Android/iOS (no editable folder next to a packaged
    // binary) -- not a warning.
    qCDebug( lcUi ) << qPrintable( objectName() ) << "no theme file at" << qPrintable( LogText::ownPath( disk_path ) ) << "-- using the compiled-in theme";
  }

  QString error;
  mp_theme = createThemeObject( *mp_engine, QUrl( QLatin1String( c_compiledThemeUrl ) ), &error );
  if( !mp_theme )
  {
    // Every theme.xxx binding in QML now reads undefined -- a loud, visible
    // degradation (unstyled UI), never a crash and never a silently wrong
    // color. Only reachable if the compiled-in resource itself is broken.
    qCWarning( lcUi ) << qPrintable( objectName() ) << "failed to load the compiled-in theme" << c_compiledThemeUrl << "--" << error;
  }
}

QObject* ThemeController::createThemeObject( QQmlApplicationEngine& engine, const QUrl& url, QString* error )
{
  QQmlComponent theme_component( &engine, url );
  QObject* theme_object = theme_component.create( engine.rootContext() );
  if( !theme_object )
  {
    if( error )
    {
      // The error names the file by its URL: only the home folder of it is logged.
      *error = theme_component.errorString();
      if( url.isLocalFile() )
        error->replace( url.toString(), LogText::ownPath( url.toLocalFile() ) );
    }
    return nullptr;
  }

  // Parented to the engine itself, not to this: the live QML scene graph
  // keeps re-evaluating theme.xxx bindings while the engine tears down,
  // and a theme object owned by anything destroyed earlier would be
  // dereferenced dead ("TypeError: Cannot read property '...' of null"
  // from whichever screen was still on screen at quit -- the exact bug
  // this class's own two-step construction, see the header, also avoids
  // for the controller itself). Tying its lifetime to the engine keeps it
  // alive exactly as long as the scene graph that might still read it.
  theme_object->setParent( &engine );
  engine.rootContext()->setContextProperty( QLatin1String( c_themeContextPropertyName ), theme_object );
  return theme_object;
}

QObject* ThemeController::themeObject() const noexcept
{
  return mp_theme;
}

bool ThemeController::isThemeLoadedFromDisk() const noexcept
{
  return m_loadedFromDisk;
}

ThemeController::ThemeMode ThemeController::themeMode() const noexcept
{
  return m_themeMode;
}

void ThemeController::setThemeMode( ThemeMode mode )
{
  if( mode >= ThemeMode::NumThemeModes )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "ignoring out-of-range theme mode" << static_cast<int>( mode );
    return;
  }

  if( m_themeMode == mode )
    return;

  m_themeMode = mode;
  m_settings.setValue( QLatin1String( c_themeModeSettingsKey ), themeModeToString( mode ) );
  emit themeModeChanged();
  requestPlatformColorScheme();
  applyDark();
}

QString ThemeController::themeModeName() const
{
  return themeModeToString( m_themeMode );
}

void ThemeController::setThemeModeName( const QString& name )
{
  bool ok = false;
  const ThemeMode mode = themeModeFromString( name, &ok );
  if( !ok )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "ignoring unknown theme mode name" << name;
    return;
  }
  setThemeMode( mode );
}

ThemeController::TextSize ThemeController::textSize() const noexcept
{
  return m_ownTextSize.value_or( m_defaultTextSize );
}

void ThemeController::setTextSize( TextSize size )
{
  if( size >= TextSize::NumTextSizes )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "ignoring out-of-range text size" << static_cast<int>( size );
    return;
  }

  if( m_ownTextSize == size )
    return;

  const bool is_changed = textSize() != size;
  m_ownTextSize = size;
  m_settings.setValue( QLatin1String( c_textSizeSettingsKey ), textSizeToString( size ) );
  if( !is_changed )
    return;
  followSystemFont();
  emit textSizeChanged();
}

QString ThemeController::textSizeName() const
{
  return textSizeToString( textSize() );
}

void ThemeController::setTextSizeName( const QString& name )
{
  bool ok = false;
  const TextSize size = textSizeFromString( name, &ok );
  if( !ok )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "ignoring unknown text size name" << name;
    return;
  }
  setTextSize( size );
}

bool ThemeController::isDark() const noexcept
{
  return m_dark;
}

QString ThemeController::platform() const
{
  return m_platform;
}

void ThemeController::setPlatform( const QString& platform )
{
  if( !platformWords().contains( platform ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "ignoring unknown platform" << platform;
    return;
  }
  m_platform = platform;
  applyPlatform();
}

QColor ThemeController::legibleOn( const QColor& color, const QColor& background ) const
{
  return ColorContrast::legibleOn( color, background );
}

bool ThemeController::drawsItalic( const QString& text, [[maybe_unused]] int font_revision ) const
{
  // Laid out as Qt will draw it, its own fallback included: a glyph 0 is a
  // box. QFontMetricsF::inFont() would ask the fallbacks too, but not the
  // way a face the family claims for the script is taken.
  QFont italic = QGuiApplication::font();
  italic.setItalic( true );
  QTextLayout layout( text, italic );
  layout.beginLayout();
  static_cast<void>( layout.createLine() );
  layout.endLayout();
  for( const QGlyphRun& run : layout.glyphRuns() )
  {
    if( run.glyphIndexes().contains( 0 ) )
      return false;
  }
  return true;
}

int ThemeController::fontRevision() const noexcept
{
  return m_fontRevision;
}

void ThemeController::watchWindow( QWindow* p_window )
{
  if( mp_window )
    disconnect( mp_window, nullptr, this, nullptr );
  mp_window = p_window;
  if( mp_window )
    connect( mp_window, &QWindow::widthChanged, this, &ThemeController::applyWindowClass );
  applyWindowClass();
}

ThemeController::WindowClass ThemeController::windowClass() const noexcept
{
  return m_windowClass;
}

QString ThemeController::buildPlatform()
{
  // Android first: Q_OS_LINUX is defined there too.
#if defined( Q_OS_ANDROID )
  return QStringLiteral( "android" );
#elif defined( Q_OS_IOS )
  return QStringLiteral( "ios" );
#elif defined( Q_OS_MACOS )
  return QStringLiteral( "macos" );
#elif defined( Q_OS_WIN )
  return QStringLiteral( "windows" );
#else
  return QStringLiteral( "linux" );
#endif
}

QStringList ThemeController::platformWords()
{
  return { QStringLiteral( "android" ), QStringLiteral( "ios" ), QStringLiteral( "macos" ), QStringLiteral( "windows" ), QStringLiteral( "linux" ) };
}

ThemeController::WindowClass ThemeController::windowClassFor( qreal width ) noexcept
{
  if( width >= c_largeWidth )
    return WindowClass::Large;
  if( width >= c_expandedWidth )
    return WindowClass::Expanded;
  if( width >= c_mediumWidth )
    return WindowClass::Medium;
  return WindowClass::Compact;
}

QString ThemeController::themeModeToString( ThemeMode mode )
{
  switch( mode )
  {
  case ThemeMode::System: return QStringLiteral( "System" );
  case ThemeMode::Light: return QStringLiteral( "Light" );
  case ThemeMode::Dark: return QStringLiteral( "Dark" );
  case ThemeMode::NumThemeModes: break;
  }
  return QStringLiteral( "System" );
}

ThemeController::ThemeMode ThemeController::themeModeFromString( const QString& text, bool* ok )
{
  for( quint8 raw = 0; raw < static_cast<quint8>( ThemeMode::NumThemeModes ); ++raw )
  {
    if( text == themeModeToString( static_cast<ThemeMode>( raw ) ) )
    {
      if( ok )
        *ok = true;
      return static_cast<ThemeMode>( raw );
    }
  }
  if( ok )
    *ok = false;
  return ThemeMode::System;
}

QString ThemeController::textSizeToString( TextSize size )
{
  switch( size )
  {
  case TextSize::Small: return QStringLiteral( "Small" );
  case TextSize::Default: return QStringLiteral( "Default" );
  case TextSize::Large: return QStringLiteral( "Large" );
  case TextSize::Larger: return QStringLiteral( "Larger" );
  case TextSize::Largest: return QStringLiteral( "Largest" );
  case TextSize::NumTextSizes: break;
  }
  return QStringLiteral( "Default" );
}

ThemeController::TextSize ThemeController::textSizeFromString( const QString& text, bool* ok )
{
  for( quint8 raw = 0; raw < static_cast<quint8>( TextSize::NumTextSizes ); ++raw )
  {
    if( text == textSizeToString( static_cast<TextSize>( raw ) ) )
    {
      if( ok )
        *ok = true;
      return static_cast<TextSize>( raw );
    }
  }
  if( ok )
    *ok = false;
  return TextSize::Default;
}

qreal ThemeController::textSizeFactor( TextSize size ) noexcept
{
  switch( size )
  {
  case TextSize::Small: return 0.9;
  case TextSize::Large: return 1.15;
  case TextSize::Larger: return 1.3;
  case TextSize::Largest: return 1.5;
  case TextSize::Default:
  case TextSize::NumTextSizes: break;
  }
  return 1.0;
}

qreal ThemeController::steppedPointSize( qreal system_points, TextSize size, qreal largest_points ) noexcept
{
  if( size == TextSize::Default )
    return system_points;
  // To the half point, as Qt Quick draws: a text measured at 11.7 points and drawn at 11.5 does not fit its own box.
  const qreal stepped = std::round( system_points * textSizeFactor( size ) * 2 ) / 2;
  // The bound is the step's, never the system's: a system already over it keeps the size it asks for.
  return stepped <= system_points ? stepped : std::max( system_points, std::min( stepped, largest_points ) );
}

void ThemeController::requestPlatformColorScheme()
{
  // **Deliberately Unknown for System, never the OS's current value**: a
  // pinned scheme would stop the OS's later changes from reaching
  // computeDark(), and Unknown is what lifts an earlier pin.
  Qt::ColorScheme scheme = Qt::ColorScheme::Unknown;
  switch( m_themeMode )
  {
  case ThemeMode::Light: scheme = Qt::ColorScheme::Light; break;
  case ThemeMode::Dark: scheme = Qt::ColorScheme::Dark; break;
  case ThemeMode::System:
  case ThemeMode::NumThemeModes: break;
  }
  m_systemColorScheme.requestColorScheme( scheme );
}

bool ThemeController::computeDark() const
{
  switch( m_themeMode )
  {
  case ThemeMode::Light: return false;
  case ThemeMode::Dark: return true;
  case ThemeMode::System:
  case ThemeMode::NumThemeModes: break;
  }
  // Qt::ColorScheme::Unknown (a platform that reports nothing) deliberately
  // reads as light.
  return m_systemColorScheme.colorScheme() == Qt::ColorScheme::Dark;
}

bool ThemeController::eventFilter( QObject* watched, QEvent* event )
{
  // ThemeChange: Qt has read the system's fonts again (iOS's Larger Text,
  // Windows' text size). ApplicationFontChange: the application's font was
  // set -- by applyBodyFont() itself, which reads nothing again.
  if( watched == qApp && ( event->type() == QEvent::ThemeChange || event->type() == QEvent::ApplicationFontChange ) )
  {
    if( !m_writingFont )
      followSystemFont();
    ++m_fontRevision;
    emit fontRevisionChanged(); // its face may have changed: every drawsItalic() binding asks again
  }
  return QObject::eventFilter( watched, event );
}

void ThemeController::followSystemFont()
{
  // **Deliberately pushed, not bound**: QML reads Qt.application.font once,
  // so the theme's sizes would stay at the system's first size.
  if( mp_theme != nullptr )
  {
    const qreal system_size = m_systemPointSize();
    const QScreen* screen = QGuiApplication::primaryScreen();
    const qreal largest = c_largestSteppedPixels * 72 / ( screen != nullptr ? screen->logicalDotsPerInchY() : 96 );
    const qreal point_size = steppedPointSize( system_size, textSize(), largest );
    if( point_size > 0 && !qFuzzyCompare( mp_theme->property( c_themeSystemFontPropertyName ).toReal(), point_size ) )
    {
      mp_theme->setProperty( c_themeSystemFontPropertyName, point_size );
      qCDebug( lcUi ) << qPrintable( objectName() ) << "the text size is now" << point_size << "points: the system's" << system_size << "at" << textSizeName();
    }
  }
  applyBodyFont();
}

void ThemeController::applyBodyFont()
{
  if( mp_theme != nullptr )
  {
    const qreal body = mp_theme->property( c_themeBodyFontPropertyName ).toReal();
    QFont font = QGuiApplication::font();
    if( body > 0 && !( font.pointSizeF() > 0 && qFuzzyCompare( font.pointSizeF(), body ) ) )
    {
      font.setPointSizeF( body ); // a pixel-sized font (Qt's on Android) becomes point-sized
      m_writingFont = true;
      QGuiApplication::setFont( font );
      m_writingFont = false;
      qCDebug( lcUi ) << qPrintable( objectName() ) << "the application's font is the theme's body size," << body << "points";
    }
  }
  if( mp_engine == nullptr )
    return;
  followApplicationFontInQuickStyle( *mp_engine );
  // Compared with what was last carried, not with what was just written: the system sets the font itself on some platforms.
  const qreal points = QGuiApplication::font().pointSizeF();
  if( m_carriedPointSize > 0 && !qFuzzyCompare( m_carriedPointSize, points ) )
    followApplicationFontInOpenWindows( m_carriedPointSize );
  m_carriedPointSize = points;
}

void ThemeController::applyPlatform()
{
  if( mp_theme == nullptr || mp_theme->property( c_themePlatformPropertyName ).toString() == m_platform )
    return;
  mp_theme->setProperty( c_themePlatformPropertyName, m_platform );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the theme's platform is" << m_platform;
}

void ThemeController::applyReducedMotion()
{
  const bool reduced = qGuiApp != nullptr
                       && QGuiApplication::styleHints()->accessibility()->motionPreference() == Qt::MotionPreference::ReducedMotion;
  if( mp_theme == nullptr || mp_theme->property( c_themeReducedMotionPropertyName ).toBool() == reduced )
    return;
  mp_theme->setProperty( c_themeReducedMotionPropertyName, reduced );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the system asks" << ( reduced ? "for reduced motion" : "for motion as usual" );
}

void ThemeController::applyWindowClass()
{
  // Compact while no window is watched: a phone's sizes are the safe
  // floor, never a tablet's on a screen too small for them.
  const WindowClass window_class = mp_window ? windowClassFor( mp_window->width() ) : WindowClass::Compact;
  m_windowClass = window_class;
  if( mp_theme == nullptr || mp_theme->property( c_themeWindowClassPropertyName ).toInt() == static_cast<int>( window_class ) )
    return;
  mp_theme->setProperty( c_themeWindowClassPropertyName, static_cast<int>( window_class ) );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the window's class is now" << static_cast<int>( window_class ) << "at" << ( mp_window ? mp_window->width() : 0 ) << "wide";
}

void ThemeController::applyDark()
{
  const bool dark = computeDark();
  if( dark == m_dark )
    return;

  m_dark = dark;
  if( mp_theme )
    mp_theme->setProperty( c_themeDarkPropertyName, m_dark );
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( m_dark ? "dark" : "light" ) << "palette in effect (mode" << themeModeToString( m_themeMode ) << ")";
  emit darkChanged();
}

QString ThemeController::fixedFontFamily()
{
  QFont fixed_font = QFontDatabase::systemFont( QFontDatabase::FixedFont );
  // The system may name only an alias ("monospace" on Linux, which some font
  // databases do not resolve): the hint makes the match a fixed font anyway,
  // and QFontInfo gives the real family matched, which QML can name.
  fixed_font.setStyleHint( QFont::TypeWriter );
  return QFontInfo( fixed_font ).family();
}
