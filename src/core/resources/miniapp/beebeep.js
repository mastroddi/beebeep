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


/**
 * @brief beebeep.js -- the plugin bridge for a mini-app's page, served by BeeBEEP itself beside every bundle's files.
 *
 * **One command set, two carriers**: every function below is one command of the plugin bridge, with the same name, the same
 * argument names and the same replies; every event is one of the bridge's events, with the same `data`. Only the carrier differs:
 * a WebSocket to the page's own origin instead of a local socket, one JSON object per message instead of per line. The page
 * never sees a token or a `sessionId` argument: this file reads them from the URL's fragment (`#session=...&token=...`, which
 * a browser never sends to a server), removes them from the address bar at once, and fills `sessionId` into every command.
 *
 * ```
 * import { beebeep } from './beebeep.js';
 * const session = await beebeep.connect();          // { sessionId, localUserId, pluginId, modeId, participants, locale, colorScheme, protocol, maxDataBytes }
 * beebeep.on( 'data', ( { from, sequence, bytes } ) => ... );   // bytes: Uint8Array
 * const sequence = await beebeep.send( bytes, { deliveryClass: 'durable' } );
 * ```
 *
 * **A reload is not the end**: the `auth` reply carries a single-use resume token, kept in `sessionStorage` (this tab and
 * this bundle's origin only), with which a reloaded page -- or this file itself after an unexpected close -- comes back
 * within `reconnectSecs`. A page closed with the reason "replaced" (under the normal close code) was replaced by a new launch of
 * the same session and does not come back: its `closed` event says `replaced: true`, the page's cue to say it is open elsewhere.
 *
 * `createBeebeep( environment )` builds an instance over an injected `{ WebSocket, location, history, sessionStorage }`
 * (the tests' seam); `beebeep` is the page's own, over the browser's globals, resolved at `connect()`.
 */

const c_closeReplacedReason = 'replaced';
const c_reconnectDelayMsecs = 1000;
const c_resumeKeyPrefix = 'beebeep.resume.';
const c_eventNames = [ 'started', 'path', 'presence', 'data', 'deliveryFailed', 'suspended', 'ended', 'closed', 'connected' ];

function toView( bytes )
{
  if( bytes instanceof Uint8Array )
    return bytes;
  if( bytes instanceof ArrayBuffer )
    return new Uint8Array( bytes );
  if( ArrayBuffer.isView( bytes ) )
    return new Uint8Array( bytes.buffer, bytes.byteOffset, bytes.byteLength );
  throw new TypeError( 'bytes must be a Uint8Array, an ArrayBuffer or a typed array view' );
}

/** BeeBEEP's refusal as an Error; its `code`, where it has one, is the word a page compares. */
function refusal( answer, otherwise )
{
  const error = new Error( answer.error || otherwise );
  if( answer.code )
    error.code = answer.code;
  return error;
}

function toBase64( bytes )
{
  const view = toView( bytes );
  let binary = '';
  const c_chunk = 0x8000;
  for( let index = 0; index < view.length; index += c_chunk )
    binary += String.fromCharCode.apply( null, view.subarray( index, index + c_chunk ) );
  return btoa( binary );
}

function fromBase64( text )
{
  const binary = atob( text );
  const bytes = new Uint8Array( binary.length );
  for( let index = 0; index < binary.length; ++index )
    bytes[ index ] = binary.charCodeAt( index );
  return bytes;
}

function readFragment( location )
{
  const fields = new URLSearchParams( ( location.hash || '' ).replace( /^#/, '' ) );
  return { session: fields.get( 'session' ), token: fields.get( 'token' ) };
}

function safeStorage( storage, action )
{
  try
  {
    return action( storage );
  }
  catch( error )
  {
    return null; // a private window, blocked storage: the page works without it, only a reload cannot come back
  }
}

export function createBeebeep( environment = null )
{
  const listeners = new Map( c_eventNames.map( ( name ) => [ name, new Set() ] ) );
  const pending = [];
  let env = null;
  let socket = null;
  let sessionId = null;
  let resumeToken = null;
  let reconnectSecs = 0;
  let over = false;         // ended, suspended or replaced: never reconnect
  let goneSince = 0;
  let connectPromise = null;
  let imageWaiting = null;  // the shareImage() under way: { resolve, reject } of its answer

  const api = { session: null };

  function environmentNow()
  {
    if( env )
      return env;
    env = environment || { WebSocket: globalThis.WebSocket, location: globalThis.location, history: globalThis.history, sessionStorage: globalThis.sessionStorage };
    return env;
  }

  function resumeKey()
  {
    return c_resumeKeyPrefix + sessionId;
  }

  function emit( name, data )
  {
    for( const fn of listeners.get( name ) || [] )
    {
      try
      {
        fn( data );
      }
      catch( error )
      {
        console.error( 'beebeep.js: a listener of', name, 'threw', error );
      }
    }
  }

  function rejectPending( reason )
  {
    while( pending.length > 0 )
      pending.shift().reject( new Error( reason ) );
  }

  /** Settles the shareImage() under way, if any: what BeeBEEP answered, or the connection gone. */
  function settleImage( settle )
  {
    const waiter = imageWaiting;
    imageWaiting = null;
    if( waiter )
      settle( waiter );
  }

  function onEvent( name, data )
  {
    if( name === 'imageAnswered' ) // shareImage()'s answer, not an event a page listens to
    {
      settleImage( ( waiter ) => ( data.code ? waiter.reject( refusal( data, 'refused' ) ) : waiter.resolve( { taken: data.taken === true } ) ) );
      return;
    }
    if( name === 'data' && data && typeof data.bytes === 'string' )
      data = { ...data, bytes: fromBase64( data.bytes ) };
    if( name === 'ended' || name === 'suspended' )
    {
      over = true;
      safeStorage( environmentNow().sessionStorage, ( storage ) => storage.removeItem( resumeKey() ) );
    }
    emit( name, data );
  }

  function request( cmd, fields = {} )
  {
    return new Promise( ( resolve, reject ) =>
    {
      if( !socket || socket.readyState !== 1 )
      {
        reject( new Error( 'not connected' ) );
        return;
      }
      pending.push( { resolve, reject } );
      socket.send( JSON.stringify( { cmd, sessionId, ...fields } ) );
    } );
  }

  function open( token )
  {
    return new Promise( ( resolve, reject ) =>
    {
      const { WebSocket, location } = environmentNow();
      const base = location.pathname.replace( /[^/]*$/, '' ); // /s/<capability>/
      const ws = new WebSocket( `ws://${ location.host }${ base }bridge` );
      let stage = 'banner';
      socket = ws;
      ws.onmessage = ( message ) =>
      {
        let object;
        try
        {
          object = JSON.parse( message.data );
        }
        catch( error )
        {
          return;
        }
        if( stage === 'banner' )
        {
          stage = 'auth';
          ws.send( JSON.stringify( { cmd: 'auth', sessionId, token } ) );
          return;
        }
        if( stage === 'auth' )
        {
          if( !object.ok )
          {
            stage = 'refused'; // never an open connection: its close is no session dropping, and nothing comes back from it
            reject( new Error( object.error || 'not authenticated' ) );
            return;
          }
          stage = 'open';
          const facts = object.data;
          resumeToken = facts.resumeToken || null;
          reconnectSecs = facts.reconnectSecs || 0;
          delete facts.resumeToken;
          delete facts.reconnectSecs;
          safeStorage( environmentNow().sessionStorage, ( storage ) =>
          {
            if( resumeToken )
              storage.setItem( resumeKey(), resumeToken );
            else
              storage.removeItem( resumeKey() );
          } );
          goneSince = 0;
          api.session = facts;
          resolve( facts );
          // A connection made anew -- the first one, or a reload's resumed after this file's own reconnect: the page's cue to say it is
          // here (a game tells its host "hello" and is sent the table again). The facts are the new connection's.
          emit( 'connected', facts );
          return;
        }
        if( typeof object.event === 'string' )
          onEvent( object.event, object.data || {} );
        else if( pending.length > 0 )
        {
          const waiter = pending.shift(); // replies come in request order
          if( object.ok )
            waiter.resolve( object.data || {} );
          else
            waiter.reject( refusal( object, 'refused' ) );
        }
      };
      ws.onclose = ( event ) =>
      {
        if( socket === ws )
          socket = null;
        if( stage !== 'open' )
        {
          reject( new Error( 'closed before authentication' ) ); // a no-op after a refusal: the promise is settled already
          return;
        }
        // Only a connection that was open is a session's carrier gone: pending requests fail, the listeners hear it.
        rejectPending( 'closed' );
        settleImage( ( waiter ) => waiter.reject( new Error( 'closed' ) ) );
        const replaced = event.reason === c_closeReplacedReason;
        if( replaced )
          over = true;
        emit( 'closed', { code: event.code, reason: event.reason, replaced } );
        scheduleReconnect();
      };
    } );
  }

  function scheduleReconnect()
  {
    if( over || !resumeToken || reconnectSecs <= 0 )
      return;
    if( goneSince === 0 )
      goneSince = Date.now();
    if( Date.now() - goneSince > reconnectSecs * 1000 )
      return;
    setTimeout( () =>
    {
      if( over || socket )
        return;
      // The same token until one attempt is accepted -- a refused one spends nothing (BeeBEEP may not have seen the old
      // socket go yet) -- and the accepted reply brings the next token.
      open( resumeToken ).catch( () => scheduleReconnect() );
    }, c_reconnectDelayMsecs );
  }

  /** Connects and authenticates; resolves with the session's facts (also `beebeep.session`). */
  api.connect = function()
  {
    if( connectPromise )
      return connectPromise;
    if( socket && api.session )
      return Promise.resolve( api.session ); // connected already: the live socket is never replaced by a second connect()
    const { location, history, sessionStorage } = environmentNow();
    const fragment = readFragment( location );
    let token = fragment.token;
    sessionId = fragment.session;
    if( fragment.token || fragment.session )
    {
      // Read once and gone from the address bar, the history entry and any bookmark.
      history.replaceState( null, '', location.pathname + location.search );
    }
    if( sessionId )
      safeStorage( sessionStorage, ( storage ) => storage.setItem( c_resumeKeyPrefix + 'session', sessionId ) );
    else
      sessionId = safeStorage( sessionStorage, ( storage ) => storage.getItem( c_resumeKeyPrefix + 'session' ) );
    if( !token && sessionId )
      token = safeStorage( sessionStorage, ( storage ) => storage.getItem( resumeKey() ) );
    if( !sessionId || !token )
      return Promise.reject( new Error( 'no session to connect to: open this page from BeeBEEP' ) );
    safeStorage( sessionStorage, ( storage ) => storage.removeItem( resumeKey() ) ); // single-use, whatever happens next
    connectPromise = open( token ).finally( () => { connectPromise = null; } );
    return connectPromise;
  };

  /** `send`: bytes to every other participant; resolves with their sequence. */
  api.send = function( bytes, { deliveryClass = 'durable', deadlineMsecs, priority } = {} )
  {
    const fields = { bytes: toBase64( bytes ), deliveryClass };
    if( deadlineMsecs !== undefined )
      fields.deadlineMsecs = deadlineMsecs;
    if( priority !== undefined )
      fields.priority = priority;
    return request( 'send', fields ).then( ( data ) => data.sequence );
  };

  /** `sendTo`: bytes to one participant (a dealt hand); resolves with their sequence. */
  api.sendTo = function( participant, bytes, { deliveryClass = 'durable', deadlineMsecs, priority } = {} )
  {
    const fields = { participant, bytes: toBase64( bytes ), deliveryClass };
    if( deadlineMsecs !== undefined )
      fields.deadlineMsecs = deadlineMsecs;
    if( priority !== undefined )
      fields.priority = priority;
    return request( 'sendTo', fields ).then( ( data ) => data.sequence );
  };

  /** `participants`: `[{ userId, displayName }]`, the inviter first. */
  api.participants = () => request( 'participants' ).then( ( data ) => data.participants );
  /** `localUserId`. */
  api.localUserId = () => request( 'localUserId' ).then( ( data ) => data.localUserId );
  /** `pathTo`: `{ kind, hopCount, rttMsecs, channel }`. */
  api.pathTo = ( participant ) => request( 'pathTo', { participant } ).then( ( data ) => data.path );
  /** `notify`: BeeBEEP's own notification -- the one way a page may notify. */
  api.notify = ( title, text ) => request( 'notify', { title, text } ).then( () => undefined );
  /**
   * `shareImage`: a picture handed to the person, who may send it into a chat; resolves with `{ taken }`.
   *
   * bytes: a PNG or a JPEG, at most 4 MiB and 16 megapixels. BeeBEEP puts it among the files waiting in a chat, and only
   * the person's Send sends it. `taken` false is the person's or the office's no; true says it is in a chat's composer,
   * never which chat nor whether it was sent. **Only the page's own mistakes reject**, with a fixed `code`:
   * `imageTooLarge`, `imageNotSupported` (not a PNG or a JPEG), `imageBusy` (one is already waiting: one at a time).
   * The answer waits for the person; every other command goes on meanwhile. An older BeeBEEP has no such function:
   * `typeof beebeep.shareImage === 'function'` before showing a button.
   */
  api.shareImage = async function( bytes )
  {
    const view = toView( bytes );
    if( imageWaiting )
      throw refusal( { error: 'an image is already waiting', code: 'imageBusy' } );
    const answer = new Promise( ( resolve, reject ) => { imageWaiting = { resolve, reject }; } );
    const mine = imageWaiting;
    answer.catch( () => {} ); // a piece refused is thrown below: the answer is then nobody's
    try
    {
      const piece_bytes = ( api.session && api.session.maxDataBytes ) || view.length || 1;
      let index = 0;
      do
      {
        const next = index + piece_bytes;
        await request( 'shareImage', { bytes: toBase64( view.subarray( index, next ) ), more: next < view.length } );
        index = next;
      } while( index < view.length );
    }
    catch( error )
    {
      if( imageWaiting === mine ) // a listener of `closed` may have shared another already
        imageWaiting = null;
      throw error;
    }
    return answer;
  };

  /** `suspend`: a persistent session put aside; `suspended` and the close follow. */
  api.suspend = () => request( 'suspend' ).then( () => undefined );
  /** `end`: the session over for everybody, `ended` (default) or `error`; `ended` and the close follow. */
  api.end = ( reason ) => request( 'end', reason === undefined ? {} : { reason } ).then( () => undefined );
  /** `help`. */
  api.help = ( command ) => request( 'help', command === undefined ? {} : { command } );

  /** Listens to one of the bridge's events (or `closed`, the carrier's own); returns the function that stops listening. */
  api.on = function( name, fn )
  {
    const set = listeners.get( name );
    if( !set )
      throw new Error( `beebeep.js: no event ${ name }` );
    set.add( fn );
    return () => set.delete( fn );
  };

  return api;
}

export const beebeep = createBeebeep();

if( typeof window !== 'undefined' )
  window.beebeep = beebeep;
