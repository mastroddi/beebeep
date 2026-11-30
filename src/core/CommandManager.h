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


#ifndef MM_COMMANDMANAGER_H
#define MM_COMMANDMANAGER_H

#include "CommandArgumentType.h"
#include "CommandReplyCodeWords.h"
#include "CommandValueShape.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <climits>
#include <functional>
#include <optional>
#include <utility>

/**
 * @brief One argument a registered command accepts, for validation and for describe()'s own "help" output.
 *
 * The fields after `required` are declared in the order a registration
 * most often needs them, so a positional brace list stops where its last
 * non-default field is. **`scope` and `valueScopes` are an argument that
 * outranks its command**: present at all, it needs `scope`; present with
 * a value `valueScopes` lists (a JSON string, compared exactly), it
 * needs that value's scope as well. Both are opaque integers here, like
 * the command's own scope: the surface's guard gives them meaning,
 * through scopeNeededBy().
 *
 * **`type`, `enumValues` and `limits` are the argument's one shape**
 * (shape()): CommandManager::dispatch() holds every present value to it
 * before any handler runs, and `help` prints the same declaration -- a
 * handler never checks a value's form again. `limits` carries only the
 * bounds within the type (a minimum, a length, a format); its own `type`
 * and `enumValues` are not read.
 *
 * **`valuesDependOn` and `valuesBy` say what the argument takes for each
 * value of another one** (`set`'s `value` for each `param`), and
 * CommandManager::dispatch() holds the value to it too: `help` prints the
 * same declaration the check reads.
 *
 * **`valueScopes` is default-deny**: a value it does not list -- another
 * spelling, an empty string, a number -- needs the **highest** scope it
 * names, never the command's own. The guard and the handler must never
 * disagree on what a value is: a handler that lowercases, or reads "1" as
 * true, would otherwise let an unlisted spelling of an `admin` value
 * through at `read`.
 */
struct CommandArgument
{
  QString name;
  QString description;
  bool required = true;
  CommandArgumentType type = CommandArgumentType::Unspecified;
  QStringList enumValues;             /**< The closed set of values, for `help`; empty when open. */
  int scope = 0;                      /**< Present at all, the argument needs this scope. */
  QHash<QString, int> valueScopes;    /**< Present with one of these values, the argument needs its scope. */
  bool isLocalPath = false;           /**< A path on this machine: the console's file root applies. */
  QString valuesDependOn;             /**< The argument whose value picks this one's shape in valuesBy. */
  QHash<QString, CommandValueShape> valuesBy; /**< valuesDependOn's value -> what this argument takes then. */
  CommandValueShape limits;           /**< The bounds within type: minimum, maximum, maxLength, minItems, format, pattern, caseInsensitive. */

  /** @brief What the argument takes: its type and enum with limits' bounds. */
  [[nodiscard]] CommandValueShape shape() const
  {
    CommandValueShape argument_shape = limits;
    argument_shape.type = type;
    argument_shape.enumValues = enumValues;
    return argument_shape;
  }

  /** @brief The scope this argument needs when present with value: `scope`, raised by `valueScopes` (default-deny, see the struct's comment). */
  [[nodiscard]] int scopeNeededBy( const QJsonValue& value ) const
  {
    if( valueScopes.isEmpty() )
      return scope;

    const auto it = value.isString() ? valueScopes.constFind( value.toString() ) : valueScopes.constEnd();
    const int value_scope = it != valueScopes.constEnd() ? it.value() : *std::max_element( valueScopes.cbegin(), valueScopes.cend() );
    return std::max( scope, value_scope );
  }
};

/**
 * @class CommandManager
 * @brief A name -> handler registry for a line-based JSON command surface, with required-argument validation, an optional guard and self-description ("help") built in.
 *
 * Born as ConsoleServer's own dispatch mechanism (`ConsoleCommandManager`,
 * still its name there: `CommandManager<QLocalSocket>`), made a template
 * on the client type when the plugin bridge came to share it: the bridge's
 * client is its own connection object, which knows the one session it may
 * name. dispatch() owns the "is the required field present" check once,
 * from each command's registered CommandArgument list, and
 * describeAll()/describe() expose the same registry for a "help" command.
 *
 * A plain (non-QObject) registry, the non-copyable-manager idiom
 * GroupManager/UserManager/OutboxMessageManager already use.
 *
 * **A scope per command, opaque here**: registerCommand() takes an integer
 * the surface's guard interprets (the console's ConsoleScope); the plugin
 * bridge registers everything at 0 and never notices. describeAll() and
 * describe() print it only once setScopeNames() gave its words.
 *
 * **Deliberately has no opinion on authentication**: each caller gates
 * "auth" before reaching dispatch(), a concern of that caller alone.
 * **The guard is the one rule every command of a surface obeys** (the
 * bridge's "a connection names only its own session"): run by dispatch()
 * after the argument check and before any handler, so that no handler
 * repeats it -- and none can forget it.
 */
template<typename Client>
class CommandManager
{
public:
  /** @brief A registered command's handler: the decoded request plus the client it arrived from. */
  using Handler = std::function<QJsonObject( const QJsonObject& request, Client* client )>;

  /**
   * @brief Run before every handler: an empty object lets the command through, anything else is the reply instead.
   *
   * **The guard may rewrite the request** (dispatch() hands it a copy, and
   * the handler receives what the guard left): the console's guard removes
   * every field its command does not register. A guard that only reads it
   * may take it by const reference.
   */
  using Guard = std::function<QJsonObject( const QString& name, QJsonObject& request, Client* client )>;

  /**
   * @brief Run after the values are admitted and before the handler: an empty object lets the command through, anything else is the reply instead; it may rewrite the request as the Guard.
   *
   * **The second half of a surface's guard, split off for the order of the
   * refusals**: the console's file root resolves a path here, once the
   * value is known to be a string -- a path sent as a number is then an
   * `invalidType`, never a misleading `pathNotAllowed`. The scope is still
   * judged first, by the Guard, so a connection learns nothing about a
   * value or a path it may not send.
   */
  using Resolver = Guard;

  CommandManager() = default;

  CommandManager( const CommandManager& ) = delete;
  CommandManager& operator=( const CommandManager& ) = delete;
  CommandManager( CommandManager&& ) = delete;
  CommandManager& operator=( CommandManager&& ) = delete;

  /**
   * @brief Registers one command under name, replacing any prior registration under the same name.
   * @param name The command's own wire name (the "cmd" field a client sends).
   * @param description One line, shown by describeAll()/describe().
   * @param arguments Every field this command accepts; dispatch() rejects a request missing a required one before handler ever runs.
   * @param handler Called only once every required argument is present and the guard let the request through.
   */
  void registerCommand( const QString& name, const QString& description, const QList<CommandArgument>& arguments, Handler handler )
  {
    registerCommand( name, 0, description, arguments, std::move( handler ) );
  }

  /** @brief Registers one command needing scope, an integer only the surface's guard interprets; otherwise as the overload without it. */
  void registerCommand( const QString& name, int scope, const QString& description, const QList<CommandArgument>& arguments, Handler handler )
  {
    // A registration's own mistakes, never a client's: limits carrying a type or an enum shape() would drop
    // in silence (the argument's own are the ones read), or a pattern that refuses every value.
    for( [[maybe_unused]] const CommandArgument& argument : arguments )
    {
      Q_ASSERT_X( argument.limits.type == CommandArgumentType::Unspecified && argument.limits.enumValues.isEmpty(), "CommandManager::registerCommand",
                  "limits carries only bounds: give the type and the enum on the argument itself" );
      Q_ASSERT_X( argument.limits.pattern.isEmpty() || QRegularExpression( argument.limits.pattern ).isValid(), "CommandManager::registerCommand", "an invalid pattern" );
    }
    m_commands.insert( name, Entry{ description, arguments, std::move( handler ), scope } );
  }

  /** @brief The words describeAll()/describe() print for a scope, indexed by its value; empty (the default) prints no scope at all. */
  void setScopeNames( const QStringList& names ) { m_scopeNames = names; }

  /** @brief Sets the guard every dispatched command passes before its handler; an empty function removes it. */
  void setGuard( Guard guard ) { m_guard = std::move( guard ); }

  /** @brief Sets the resolver every dispatched command passes after its values are admitted; an empty function removes it. */
  void setResolver( Resolver resolver ) { m_resolver = std::move( resolver ); }

  /**
   * @brief Removes every command registered with a scope above scope.
   *
   * The console's `debug` commands without `--console-debug`: absent, so
   * "unknown command" and never in describeAll() -- one call after the
   * registrations instead of a condition around each.
   */
  void removeCommandsAbove( int scope )
  {
    m_commands.removeIf( [ scope ]( const auto& it ) { return it.value().scope > scope; } );
  }

  /**
   * @brief Raises every isLocalPath argument's own scope to at least scope.
   *
   * The console without a file root: a path on this machine is then
   * `admin`'s, and the ordinary outranking rule -- the guard's refusal,
   * help's filter -- carries it with no rule of its own.
   */
  void raiseLocalPathArguments( int scope )
  {
    for( Entry& entry : m_commands )
    {
      for( CommandArgument& argument : entry.arguments )
      {
        if( argument.isLocalPath )
          argument.scope = std::max( argument.scope, scope );
      }
    }
  }

  /** @brief Returns true if a command was registered under name. */
  [[nodiscard]] bool hasCommand( const QString& name ) const { return m_commands.contains( name ); }

  /** @brief The scope name was registered with; 0 for a name not registered. */
  [[nodiscard]] int scopeOf( const QString& name ) const
  {
    const auto it = m_commands.constFind( name );
    return it == m_commands.constEnd() ? 0 : it->scope;
  }

  /** @brief The arguments name was registered with; empty for a name not registered. */
  [[nodiscard]] QList<CommandArgument> argumentsOf( const QString& name ) const
  {
    const auto it = m_commands.constFind( name );
    return it == m_commands.constEnd() ? QList<CommandArgument>() : it->arguments;
  }

  /**
   * @brief Removes from request every field that is neither kept_field nor one of name's registered arguments.
   *
   * For a guard (the console's): what reaches a handler is only what the
   * registration declares, so only what the guard judged -- a field a
   * handler learned to read without declaring it would otherwise pass
   * every scope unchecked.
   */
  void removeUnregisteredFields( const QString& name, QJsonObject& request, const QString& kept_field ) const
  {
    const QList<CommandArgument> arguments = argumentsOf( name );
    const QStringList keys = request.keys();
    for( const QString& key : keys )
    {
      if( key != kept_field && std::none_of( arguments.cbegin(), arguments.cend(), [ &key ]( const CommandArgument& argument ) { return argument.name == key; } ) )
        request.remove( key );
    }
  }

  /**
   * @brief Validates name is registered and every required argument is present in request (a JSON null is an argument absent: removed, or missingField when required), asks the guard, admits every present value to its shape (then to the shape valuesBy picks), asks the resolver, then runs its handler.
   *
   * **The values after the guard**: a connection learns what a value may
   * be only for a command and a parameter its scope reaches. **The
   * resolver after the values**: it reads a value already known to be of
   * its type.
   * @return The handler's own reply; `{"ok":false,"error":"unknown command: <name>","code":"unknownCommand"}` if name isn't registered; `{"ok":false,"error":"missing field: <argument>","code":"missingField"}` for the first missing required argument; the guard's reply when it refuses; `{"ok":false,"error":"<argument> must be <type>","code":"invalidType"}` for a value of the wrong JSON type and `{"ok":false,"error":"<argument> must be <what>","code":"invalidValue"}` for one outside its bounds (`<argument> of <value> must be ...` for a valuesBy shape); the resolver's reply when it refuses.
   */
  [[nodiscard]] QJsonObject dispatch( const QString& name, const QJsonObject& request, Client* client ) const
  {
    const auto it = m_commands.constFind( name );
    if( it == m_commands.constEnd() )
      return makeError( QStringLiteral( "unknown command: %1" ).arg( name ), CommandReplyCode::UnknownCommand );

    // A JSON null is the argument not given: a program, or a tool call
    // generated from help's schema, often sends null for "absent". Settled
    // before the guard -- an argument not really sent needs no scope, and
    // must not be refused as if it outranked the connection.
    QJsonObject checked_request = request;
    for( const CommandArgument& argument : it->arguments )
    {
      const auto field = checked_request.constFind( argument.name );
      const bool given = field != checked_request.constEnd() && !field->isNull();
      if( argument.required && !given )
        return makeError( QStringLiteral( "missing field: %1" ).arg( argument.name ), CommandReplyCode::MissingField );
      if( !given )
        checked_request.remove( argument.name );
    }

    if( m_guard )
    {
      const QJsonObject refusal = m_guard( name, checked_request, client );
      if( !refusal.isEmpty() )
        return refusal;
    }

    QJsonObject value_refusal = admitValues( it->arguments, checked_request );
    if( value_refusal.isEmpty() )
      value_refusal = admitDependentValues( it->arguments, checked_request );
    if( !value_refusal.isEmpty() )
      return value_refusal;

    if( m_resolver )
    {
      const QJsonObject refusal = m_resolver( name, checked_request, client );
      if( !refusal.isEmpty() )
        return refusal;
    }

    return it->handler( checked_request, client );
  }

  /**
   * @brief Every registered command's own {name, description, arguments} a client at max_scope may use -- powers "help" with no target command given.
   *
   * **Nothing the guard would refuse is offered**: a command above
   * max_scope is left out, and so is one with a required argument above it
   * (it could never be called whole); so are an argument and an enum value
   * (valueScopes' entry with it) that need more -- a tool schema generated
   * from this reply offers a model only what the server accepts.
   */
  [[nodiscard]] QJsonObject describeAll( int max_scope = INT_MAX ) const
  {
    QJsonArray commands;
    for( auto it = m_commands.constBegin(); it != m_commands.constEnd(); ++it )
    {
      if( isOffered( it.value(), max_scope ) )
        commands.append( describeEntry( it.key(), it.value(), max_scope ) );
    }

    QJsonObject data;
    data["commands"] = commands;
    return data;
  }

  /** @brief One registered command's own {name, description, arguments}, filtered as describeAll(); an error object if name isn't registered or is above max_scope, the same one -- powers "help" for one named command. */
  [[nodiscard]] QJsonObject describe( const QString& name, int max_scope = INT_MAX ) const
  {
    const auto it = m_commands.constFind( name );
    if( it == m_commands.constEnd() || !isOffered( it.value(), max_scope ) )
      return makeError( QStringLiteral( "unknown command: %1" ).arg( name ), CommandReplyCode::UnknownCommand );

    return describeEntry( name, it.value(), max_scope );
  }

private:
  struct Entry
  {
    QString description;
    QList<CommandArgument> arguments;
    Handler handler;
    int scope = 0;
  };

  [[nodiscard]] static QJsonObject makeError( const QString& message, CommandReplyCode code )
  {
    QJsonObject response;
    response["ok"] = false;
    response["error"] = message;
    response["code"] = CommandReplyCodeWords::codeWord( code );
    return response;
  }

  /** @brief True when a client at max_scope may call entry: its own scope, and every required argument's, not above it. */
  [[nodiscard]] static bool isOffered( const Entry& entry, int max_scope )
  {
    return entry.scope <= max_scope
        && std::none_of( entry.arguments.cbegin(), entry.arguments.cend(),
                         [ max_scope ]( const CommandArgument& argument ) { return argument.required && argument.scope > max_scope; } );
  }

  /** @brief A scope's word, or an empty string when no words were given (or the scope has none): the caller prints nothing then. */
  [[nodiscard]] QString scopeName( int scope ) const
  {
    return scope >= 0 && scope < m_scopeNames.size() ? m_scopeNames.at( scope ) : QString();
  }

  [[nodiscard]] QJsonObject describeEntry( const QString& name, const Entry& entry, int max_scope ) const
  {
    QJsonArray arguments;
    for( const CommandArgument& argument : entry.arguments )
    {
      if( argument.scope > max_scope )
        continue;

      QJsonObject descriptor{
        { "name", argument.name },
        { "description", argument.description },
        { "required", argument.required }
      };
      const QString type_word = commandArgumentTypeWord( argument.type );
      if( !type_word.isEmpty() )
        descriptor["type"] = type_word;
      QStringList enum_values;
      for( const QString& value : argument.enumValues )
      {
        if( argument.scopeNeededBy( QJsonValue( value ) ) <= max_scope )
          enum_values.append( value );
      }
      if( !argument.enumValues.isEmpty() && enum_values.isEmpty() )
        continue; // every value needs more than max_scope: nothing of it to offer
      if( !enum_values.isEmpty() )
        descriptor["enum"] = QJsonArray::fromStringList( enum_values );
      const QJsonObject bounds = argument.shape().boundsToJson();
      for( auto bound = bounds.constBegin(); bound != bounds.constEnd(); ++bound )
        descriptor[ bound.key() ] = bound.value();
      const QString scope_word = argument.scope > 0 ? scopeName( argument.scope ) : QString();
      if( !scope_word.isEmpty() )
        descriptor["scope"] = scope_word;
      if( !argument.valueScopes.isEmpty() && !m_scopeNames.isEmpty() )
      {
        QJsonObject value_scopes;
        for( auto it = argument.valueScopes.constBegin(); it != argument.valueScopes.constEnd(); ++it )
        {
          if( it.value() <= max_scope )
            value_scopes[ it.key() ] = scopeName( it.value() );
        }
        descriptor["valueScopes"] = value_scopes;
      }
      if( !argument.valuesBy.isEmpty() )
        descriptor["valuesBy"] = describeValuesBy( argument, entry.arguments, max_scope );
      arguments.append( descriptor );
    }

    QJsonObject descriptor;
    descriptor["name"] = name;
    descriptor["description"] = entry.description;
    const QString scope_word = scopeName( entry.scope );
    if( !scope_word.isEmpty() )
      descriptor["scope"] = scope_word;
    descriptor["arguments"] = arguments;
    return descriptor;
  }

  /** @brief The refusal of value by shape, named as what (the argument, or "<argument> of <value>"); an empty object, value rewritten to its canonical form, when shape admits it. */
  [[nodiscard]] static QJsonObject admitValue( const CommandValueShape& shape, const QString& what, QJsonValue& value )
  {
    if( !shape.takesTypeOf( value ) )
      return makeError( QStringLiteral( "%1 must be %2" ).arg( what, shape.typeInWords() ), CommandReplyCode::InvalidType );

    const std::optional<QJsonValue> admitted = shape.admit( value );
    if( !admitted )
      return makeError( QStringLiteral( "%1 must be %2" ).arg( what, shape.expectation() ), CommandReplyCode::InvalidValue );
    value = *admitted;
    return QJsonObject();
  }

  /** @brief Holds every present argument to its own shape, in registration order, rewriting it to its canonical form; the first refusal, or an empty object. */
  [[nodiscard]] static QJsonObject admitValues( const QList<CommandArgument>& arguments, QJsonObject& request )
  {
    for( const CommandArgument& argument : arguments )
    {
      const auto field = request.find( argument.name );
      if( field == request.end() )
        continue;

      QJsonValue value = field.value();
      const QJsonObject refusal = admitValue( argument.shape(), argument.name, value );
      if( !refusal.isEmpty() )
        return refusal;
      if( value != field.value() )
        field.value() = value; // the handler gets exactly what was checked, in its canonical form
    }
    return QJsonObject();
  }

  /**
   * @brief Holds every argument with a valuesBy to the shape its valuesDependOn's value picks, rewriting it to its canonical form; the refusal, or an empty object.
   *
   * A valuesDependOn value with no shape (an unknown `param`) passes: the
   * handler answers it on its own terms.
   */
  [[nodiscard]] static QJsonObject admitDependentValues( const QList<CommandArgument>& arguments, QJsonObject& request )
  {
    for( const CommandArgument& argument : arguments )
    {
      if( argument.valuesBy.isEmpty() || !request.contains( argument.name ) )
        continue;

      const QString depended_value = request.value( argument.valuesDependOn ).toString();
      const auto shape = argument.valuesBy.constFind( depended_value );
      if( shape == argument.valuesBy.constEnd() )
        continue;

      QJsonValue value = request.value( argument.name );
      const QJsonObject refusal = admitValue( *shape, QStringLiteral( "%1 of %2" ).arg( argument.name, depended_value ), value );
      if( !refusal.isEmpty() )
        return refusal;
      request[ argument.name ] = value;
    }
    return QJsonObject();
  }

  /** @brief argument's valuesBy as `help` prints it, `{"argument": <name>, "values": {<value>: <shape>}}`; a value its own argument needs more than max_scope for is left out, as from `enum`. */
  [[nodiscard]] static QJsonObject describeValuesBy( const CommandArgument& argument, const QList<CommandArgument>& siblings, int max_scope )
  {
    const auto depended = std::find_if( siblings.cbegin(), siblings.cend(), [ &argument ]( const CommandArgument& sibling ) { return sibling.name == argument.valuesDependOn; } );
    QJsonObject values;
    for( auto it = argument.valuesBy.constBegin(); it != argument.valuesBy.constEnd(); ++it )
    {
      if( depended == siblings.cend() || depended->scopeNeededBy( QJsonValue( it.key() ) ) <= max_scope )
        values[ it.key() ] = it.value().toJson();
    }
    return QJsonObject{ { "argument", argument.valuesDependOn }, { "values", values } };
  }

  QHash<QString, Entry> m_commands;
  QStringList m_scopeNames;
  Guard m_guard;
  Resolver m_resolver;
};

#endif // MM_COMMANDMANAGER_H
