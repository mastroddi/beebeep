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

#include "PluginSessionStateWatch.h"

#include "Log.h"

#include <QMetaMethod>
#include <QMetaProperty>
#include <QSet>

#include <algorithm>

PluginSessionStateWatch::PluginSessionStateWatch( QObject* state_object, std::function<qint64()> now_msecs, QObject* parent )
  : QObject( parent ),
    mp_stateObject( state_object ),
    m_nowMsecs( std::move( now_msecs ) )
{
  setObjectName( QStringLiteral( "PluginSessionStateWatch" ) );
  if( state_object == nullptr )
    return;

  const QMetaObject* meta = state_object->metaObject();
  QSet<QString> not_mirrored;
  const int info_index = meta->indexOfClassInfo( c_notMirroredClassInfo );
  if( info_index >= 0 )
  {
    const QStringList names = QString::fromUtf8( meta->classInfo( info_index ).value() ).split( QLatin1Char( ' ' ), Qt::SkipEmptyParts );
    not_mirrored = QSet<QString>( names.cbegin(), names.cend() );
  }

  const QMetaMethod on_notify = staticMetaObject.method( staticMetaObject.indexOfSlot( "onNotify()" ) );
  QSet<int> connected_signals;
  for( int i = QObject::staticMetaObject.propertyCount(); i < meta->propertyCount(); ++i )
  {
    const QMetaProperty property = meta->property( i );
    if( !property.isReadable() || not_mirrored.contains( QString::fromLatin1( property.name() ) ) )
      continue;
    if( property.metaType().flags().testFlag( QMetaType::PointerToQObject ) )
    {
      m_hasObjectProperties = true;
      continue;
    }
    m_mirroredProperties.append( i );
    // One connection per signal: a class whose properties share one `changed` is told once per emission.
    if( property.hasNotifySignal() && !connected_signals.contains( property.notifySignalIndex() ) )
    {
      connected_signals.insert( property.notifySignalIndex() );
      connect( state_object, property.notifySignal(), this, on_notify );
    }
  }
  m_state = read();
}

bool PluginSessionStateWatch::refresh()
{
  if( !m_maybeChanged )
    return false;

  m_maybeChanged = false;
  QVariantMap now = read();
  if( now == m_state )
    return false;

  noteChange( m_state, now );
  m_state = std::move( now );
  return true;
}

PluginInvokeResult PluginSessionStateWatch::invoke( const QString& name, const QVariantList& args )
{
  PluginInvokeResult result;
  QObject* object = mp_stateObject.data();
  if( object == nullptr )
  {
    result.refusal = QStringLiteral( "the session has no state object" );
    return result;
  }

  const QMetaObject* meta = object->metaObject();
  const QByteArray wanted = name.toUtf8();
  QMetaMethod method;
  for( int i = QObject::staticMetaObject.methodCount(); i < meta->methodCount(); ++i )
  {
    const QMetaMethod candidate = meta->method( i );
    if( candidate.methodType() == QMetaMethod::Method && candidate.access() == QMetaMethod::Public && candidate.name() == wanted
        && candidate.parameterCount() == args.size() )
    {
      method = candidate;
      break;
    }
  }
  if( !method.isValid() )
  {
    result.refusal = QStringLiteral( "%1 offers no invokable %2 taking %3 argument(s)" ).arg( QString::fromLatin1( meta->className() ), name ).arg( args.size() );
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "refused to call" << qPrintable( name ) << "--" << qPrintable( result.refusal );
    return result;
  }

  QVariantList arguments = args;
  QList<void*> argv;
  argv.reserve( arguments.size() + 1 );
  const QMetaType return_type = method.returnMetaType();
  QVariant return_value;
  if( return_type.isValid() && return_type.id() != QMetaType::Void )
    return_value = QVariant( return_type );
  argv.append( return_value.isValid() ? return_value.data() : nullptr );
  for( int i = 0; i < arguments.size(); ++i )
  {
    const QMetaType parameter_type = method.parameterMetaType( i );
    QVariant& argument = arguments[ i ];
    if( argument.metaType() != parameter_type && !argument.convert( parameter_type ) )
    {
      result.refusal = QStringLiteral( "argument %1 of %2 is not a %3" ).arg( i + 1 ).arg( name, QString::fromLatin1( parameter_type.name() ) );
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "refused to call" << qPrintable( name ) << "--" << qPrintable( result.refusal );
      return result;
    }
    argv.append( argument.data() );
  }

  QMetaObject::metacall( object, QMetaObject::InvokeMetaMethod, method.methodIndex(), argv.data() );
  result.ok = true;
  result.value = return_value;
  return result;
}

void PluginSessionStateWatch::onNotify()
{
  if( m_maybeChanged )
    return;
  m_maybeChanged = true;
  emit maybeChanged();
}

QVariantMap PluginSessionStateWatch::read() const
{
  QVariantMap map;
  const QObject* object = mp_stateObject.data();
  if( object == nullptr )
    return map;
  const QMetaObject* meta = object->metaObject();
  for( const int index : m_mirroredProperties )
  {
    const QMetaProperty property = meta->property( index );
    map.insert( QString::fromLatin1( property.name() ), property.read( object ) );
  }
  return map;
}

void PluginSessionStateWatch::noteChange( const QVariantMap& before, const QVariantMap& after )
{
#if !defined( QT_NO_DEBUG )
  if( m_busyWarned || !m_nowMsecs )
    return;

  QStringList changed;
  for( auto it = after.cbegin(); it != after.cend(); ++it )
  {
    if( before.value( it.key() ) != it.value() )
      changed.append( it.key() );
  }
  const qint64 now = m_nowMsecs();
  m_recentChanges.append( { now, changed } );
  m_recentChanges.removeIf( [ now ]( const std::pair<qint64, QStringList>& change ) { return now - change.first > c_busyWindowMsecs; } );
  const qsizetype busy = static_cast<qsizetype>( c_busyChangesPerSecond * c_busyWindowMsecs / 1000 );
  if( m_recentChanges.size() <= busy )
    return;

  QStringList names;
  for( const auto& change : std::as_const( m_recentChanges ) )
  {
    for( const QString& name : change.second )
    {
      if( !names.contains( name ) )
        names.append( name );
    }
  }
  std::ranges::sort( names );
  m_busyWarned = true;
  qCWarning( lcPlugins ) << qPrintable( objectName() ) << "the state of" << ( mp_stateObject ? mp_stateObject->metaObject()->className() : "a gone object" )
                         << "changed" << m_recentChanges.size() << "times in" << c_busyWindowMsecs << "ms; list what moves this often in"
                         << c_notMirroredClassInfo << ":" << qPrintable( names.join( QStringLiteral( ", " ) ) );
#else
  Q_UNUSED( before ) Q_UNUSED( after )
#endif
}
