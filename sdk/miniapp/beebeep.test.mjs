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
 * @brief beebeep.js's own tests, over an injected fake WebSocket, location,
 * history and sessionStorage: every command's request, the replies in order,
 * the events, base64 both ways, the fragment read and removed, the resume
 * token, the "replaced" close. The real carrier is proven separately, in headless
 * Chrome. Run: `node --test sdk/miniapp`.
 */

import { test } from 'node:test';
import assert from 'node:assert/strict';

import { createBeebeep } from '../../src/core/resources/miniapp/beebeep.js';

const c_session = '5b1e0000-0000-4000-8000-000000000001';
const c_token = 'a'.repeat( 64 );

class FakeSocket
{
  constructor( url )
  {
    this.url = url;
    this.readyState = 1;
    this.sent = [];
    FakeSocket.opened.push( this );
  }

  send( text )
  {
    this.sent.push( JSON.parse( text ) );
  }

  receive( object )
  {
    this.onmessage( { data: JSON.stringify( object ) } );
  }

  closeFromServer( code = 1000, reason = '' )
  {
    this.readyState = 3;
    this.onclose( { code, reason } );
  }
}
FakeSocket.opened = [];

function makeEnvironment( hash )
{
  const storage = new Map();
  const environment = {
    WebSocket: FakeSocket,
    location: { host: '127.0.0.1:41234', pathname: '/s/0123456789abcdef0123456789abcdef/index.html', search: '', hash },
    history: { replaced: [], replaceState( state, title, url ) { this.replaced.push( url ); environment.location.hash = ''; } },
    sessionStorage: { getItem: ( key ) => ( storage.has( key ) ? storage.get( key ) : null ), setItem: ( key, value ) => storage.set( key, String( value ) ), removeItem: ( key ) => storage.delete( key ) },
    storage
  };
  return environment;
}

async function connected( environment, facts = {} )
{
  FakeSocket.opened.length = 0;
  const beebeep = createBeebeep( environment );
  const promise = beebeep.connect();
  const socket = FakeSocket.opened[ 0 ];
  socket.receive( { bridge: 'BeeBEEP plugin bridge', protocol: 1 } );
  socket.receive( { ok: true, data: { sessionId: c_session, localUserId: 'u1', participants: [ { userId: 'u1', displayName: 'Anna' } ],
                                      protocol: 1, maxDataBytes: 48768, resumeToken: 'b'.repeat( 64 ), reconnectSecs: 15, ...facts } } );
  const session = await promise;
  return { beebeep, socket, session };
}

test( 'connect reads the fragment, removes it, and authenticates on the page\'s own bridge path', async () =>
{
  const environment = makeEnvironment( `#session=${ c_session }&token=${ c_token }` );
  const { beebeep, socket, session } = await connected( environment );
  assert.equal( socket.url, 'ws://127.0.0.1:41234/s/0123456789abcdef0123456789abcdef/bridge' );
  assert.deepEqual( socket.sent[ 0 ], { cmd: 'auth', sessionId: c_session, token: c_token } );
  assert.deepEqual( environment.history.replaced, [ '/s/0123456789abcdef0123456789abcdef/index.html' ] );
  assert.equal( session.maxDataBytes, 48768 );
  assert.equal( session.resumeToken, undefined ); // the page never sees a token
  assert.equal( beebeep.session, session );
  assert.equal( environment.storage.get( `beebeep.resume.${ c_session }` ), 'b'.repeat( 64 ) );
} );

test( 'every command carries the session id and 7.5\'s argument names; replies resolve in request order', async () =>
{
  const { beebeep, socket } = await connected( makeEnvironment( `#session=${ c_session }&token=${ c_token }` ) );
  const sent = beebeep.send( new Uint8Array( [ 1, 2, 255 ] ), { deliveryClass: 'bounded', deadlineMsecs: 15000, priority: 'media' } );
  const to = beebeep.sendTo( 'u2', new TextEncoder().encode( 'hand' ) );
  const path = beebeep.pathTo( 'u2' );
  assert.deepEqual( socket.sent[ 1 ], { cmd: 'send', sessionId: c_session, bytes: 'AQL/', deliveryClass: 'bounded', deadlineMsecs: 15000, priority: 'media' } );
  assert.deepEqual( socket.sent[ 2 ], { cmd: 'sendTo', sessionId: c_session, participant: 'u2', bytes: btoa( 'hand' ), deliveryClass: 'durable' } );
  assert.deepEqual( socket.sent[ 3 ], { cmd: 'pathTo', sessionId: c_session, participant: 'u2' } );
  socket.receive( { event: 'presence', data: { participant: 'u2', online: true } } ); // an event between replies changes nothing
  socket.receive( { ok: true, data: { sequence: 4 } } );
  socket.receive( { ok: true, data: { sequence: 5 } } );
  socket.receive( { ok: true, data: { path: { kind: 'direct', hopCount: 0, rttMsecs: 1.5, channel: 'none' } } } );
  assert.equal( await sent, 4 );
  assert.equal( await to, 5 );
  assert.equal( ( await path ).kind, 'direct' );

  beebeep.notify( 'T', 'x' );
  beebeep.end( 'error' );
  beebeep.suspend();
  beebeep.participants();
  assert.deepEqual( socket.sent.slice( 4 ).map( ( r ) => r.cmd ), [ 'notify', 'end', 'suspend', 'participants' ] );
  assert.deepEqual( socket.sent[ 5 ], { cmd: 'end', sessionId: c_session, reason: 'error' } );
} );

test( 'an error reply rejects with the bridge\'s own words', async () =>
{
  const { beebeep, socket } = await connected( makeEnvironment( `#session=${ c_session }&token=${ c_token }` ) );
  const refused = beebeep.send( new Uint8Array( 1 ), { deliveryClass: 'bounded' } );
  socket.receive( { ok: false, error: 'a bounded send needs deadlineMsecs above 0' } );
  await assert.rejects( refused, /deadlineMsecs above 0/ );
  assert.throws( () => beebeep.send( 'not bytes' ), TypeError );
} );

test( 'events reach their listeners; data arrives as a Uint8Array; a listener can stop listening', async () =>
{
  const { beebeep, socket } = await connected( makeEnvironment( `#session=${ c_session }&token=${ c_token }` ) );
  const seen = [];
  const stop = beebeep.on( 'data', ( data ) => seen.push( data ) );
  socket.receive( { event: 'data', data: { from: 'u2', sequence: 3, bytes: btoa( 'e2e4' ) } } );
  assert.equal( seen.length, 1 );
  assert.ok( seen[ 0 ].bytes instanceof Uint8Array );
  assert.equal( new TextDecoder().decode( seen[ 0 ].bytes ), 'e2e4' );
  assert.equal( seen[ 0 ].sequence, 3 );
  stop();
  socket.receive( { event: 'data', data: { from: 'u2', sequence: 4, bytes: '' } } );
  assert.equal( seen.length, 1 );
  assert.throws( () => beebeep.on( 'nonsense', () => {} ) );
} );

test( 'a failed auth rejects connect', async () =>
{
  FakeSocket.opened.length = 0;
  const beebeep = createBeebeep( makeEnvironment( `#session=${ c_session }&token=${ c_token }` ) );
  const promise = beebeep.connect();
  const socket = FakeSocket.opened[ 0 ];
  socket.receive( { bridge: 'BeeBEEP plugin bridge', protocol: 1 } );
  socket.receive( { ok: false, error: 'not authenticated' } );
  socket.closeFromServer();
  await assert.rejects( promise, /not authenticated/ );
} );

test( 'a reloaded page connects with the resume token kept in sessionStorage', async () =>
{
  const environment = makeEnvironment( `#session=${ c_session }&token=${ c_token }` );
  await connected( environment );
  environment.location.hash = ''; // the reload: no fragment any more
  FakeSocket.opened.length = 0;
  const reloaded = createBeebeep( environment );
  const promise = reloaded.connect();
  const socket = FakeSocket.opened[ 0 ];
  socket.receive( { bridge: 'BeeBEEP plugin bridge', protocol: 1 } );
  assert.deepEqual( socket.sent[ 0 ], { cmd: 'auth', sessionId: c_session, token: 'b'.repeat( 64 ) } );
  socket.receive( { ok: true, data: { sessionId: c_session, participants: [], resumeToken: 'c'.repeat( 64 ), reconnectSecs: 15 } } );
  await promise;
  assert.equal( environment.storage.get( `beebeep.resume.${ c_session }` ), 'c'.repeat( 64 ) ); // rotated
} );

test( 'no fragment and no stored session: connect says to open the page from BeeBEEP', async () =>
{
  await assert.rejects( createBeebeep( makeEnvironment( '' ) ).connect(), /open this page from BeeBEEP/ );
} );

test( 'a close rejects what is pending and tells the listeners; the reason "replaced" says so and never reconnects', async () =>
{
  const environment = makeEnvironment( `#session=${ c_session }&token=${ c_token }` );
  const { beebeep, socket } = await connected( environment );
  const closes = [];
  beebeep.on( 'closed', ( close ) => closes.push( close ) );
  const pending = beebeep.participants();
  FakeSocket.opened.length = 0;
  socket.closeFromServer( 1000, 'replaced' );
  await assert.rejects( pending, /closed/ );
  assert.deepEqual( closes, [ { code: 1000, reason: 'replaced', replaced: true } ] );
  await new Promise( ( resolve ) => setTimeout( resolve, 1200 ) );
  assert.equal( FakeSocket.opened.length, 0 ); // replaced: no reconnect
} );

test( 'an unexpected close reconnects with the resume token; ended forgets it', async () =>
{
  const environment = makeEnvironment( `#session=${ c_session }&token=${ c_token }` );
  const { beebeep, socket } = await connected( environment );
  const connectedEvents = [];
  beebeep.on( 'connected', ( facts ) => connectedEvents.push( facts.sessionId ) );
  const closes = [];
  beebeep.on( 'closed', ( close ) => closes.push( close ) );
  FakeSocket.opened.length = 0;
  socket.closeFromServer( 1006, '' );
  await new Promise( ( resolve ) => setTimeout( resolve, 1200 ) );
  assert.deepEqual( closes, [ { code: 1006, reason: '', replaced: false } ] ); // not replaced: it comes back
  assert.equal( FakeSocket.opened.length, 1 );
  const again = FakeSocket.opened[ 0 ];
  again.receive( { bridge: 'BeeBEEP plugin bridge', protocol: 1 } );
  assert.deepEqual( again.sent[ 0 ], { cmd: 'auth', sessionId: c_session, token: 'b'.repeat( 64 ) } );
  again.receive( { ok: true, data: { sessionId: c_session, participants: [], resumeToken: 'd'.repeat( 64 ), reconnectSecs: 15 } } );
  await new Promise( ( resolve ) => setTimeout( resolve, 10 ) );
  // A connection made anew tells the page, which says hello to its game's host: only the one made after the page's listener was there.
  assert.deepEqual( connectedEvents, [ c_session ] );
  const ended = [];
  beebeep.on( 'ended', ( data ) => ended.push( data ) );
  again.receive( { event: 'ended', data: { reason: 'ended' } } );
  assert.deepEqual( ended, [ { reason: 'ended' } ] );
  assert.equal( environment.storage.has( `beebeep.resume.${ c_session }` ), false );
  FakeSocket.opened.length = 0;
  again.closeFromServer( 1000, '' );
  await new Promise( ( resolve ) => setTimeout( resolve, 1200 ) );
  assert.equal( FakeSocket.opened.length, 0 ); // over: never again
} );

test( 'a refused reconnect is tried again with the same token until one is accepted', async () =>
{
  const environment = makeEnvironment( `#session=${ c_session }&token=${ c_token }` );
  const { socket } = await connected( environment );
  FakeSocket.opened.length = 0;
  socket.closeFromServer( 1006, '' );
  await new Promise( ( resolve ) => setTimeout( resolve, 1100 ) );
  const first = FakeSocket.opened[ 0 ];
  first.receive( { bridge: 'BeeBEEP plugin bridge', protocol: 1 } );
  assert.equal( first.sent[ 0 ].token, 'b'.repeat( 64 ) );
  first.receive( { ok: false, error: 'not authenticated' } ); // BeeBEEP has not seen the old socket go yet
  first.closeFromServer( 1000, '' );
  await new Promise( ( resolve ) => setTimeout( resolve, 1100 ) );
  assert.equal( FakeSocket.opened.length, 2 );
  const second = FakeSocket.opened[ 1 ];
  second.receive( { bridge: 'BeeBEEP plugin bridge', protocol: 1 } );
  assert.equal( second.sent[ 0 ].token, 'b'.repeat( 64 ) ); // the same token: a refusal spent nothing
  second.receive( { ok: true, data: { sessionId: c_session, participants: [], resumeToken: 'e'.repeat( 64 ), reconnectSecs: 15 } } );
  await new Promise( ( resolve ) => setTimeout( resolve, 10 ) );
  assert.equal( environment.storage.get( `beebeep.resume.${ c_session }` ), 'e'.repeat( 64 ) );
} );

test( 'a second connect() gives the live session and never replaces its socket', async () =>
{
  const { beebeep, session } = await connected( makeEnvironment( `#session=${ c_session }&token=${ c_token }` ) );
  FakeSocket.opened.length = 0;
  assert.equal( await beebeep.connect(), session );
  assert.equal( FakeSocket.opened.length, 0 );
} );

test( 'a refused auth is no dropped session: no closed event, no reconnect', async () =>
{
  FakeSocket.opened.length = 0;
  const beebeep = createBeebeep( makeEnvironment( `#session=${ c_session }&token=${ c_token }` ) );
  const closes = [];
  beebeep.on( 'closed', ( close ) => closes.push( close ) );
  const promise = beebeep.connect();
  const socket = FakeSocket.opened[ 0 ];
  socket.receive( { bridge: 'BeeBEEP plugin bridge', protocol: 1 } );
  socket.receive( { ok: false, error: 'not authenticated' } );
  socket.closeFromServer( 1000, '' );
  await assert.rejects( promise, /not authenticated/ );
  await new Promise( ( resolve ) => setTimeout( resolve, 1200 ) );
  assert.deepEqual( closes, [] );
  assert.equal( FakeSocket.opened.length, 1 );
} );

/** Lets the promises between two pieces run: a piece leaves only once the one before it was answered. */
const turn = () => new Promise( ( resolve ) => setTimeout( resolve, 0 ) );

test( 'shareImage cuts the picture in pieces a message can carry, one after the other, and tells only whether it was taken', async () =>
{
  const { beebeep, socket } = await connected( makeEnvironment( `#session=${ c_session }&token=${ c_token }` ), { maxDataBytes: 5 } );
  const events = [];
  beebeep.on( 'data', ( data ) => events.push( data ) );
  const shared = beebeep.shareImage( new Uint8Array( [ 1, 2, 3, 4, 5, 6, 7 ] ) );
  assert.deepEqual( socket.sent.slice( 1 ), [ { cmd: 'shareImage', sessionId: c_session, bytes: 'AQIDBAU=', more: true } ] ); // the next waits for its reply
  socket.receive( { ok: true, data: {} } );
  await turn();
  assert.deepEqual( socket.sent.slice( 2 ), [ { cmd: 'shareImage', sessionId: c_session, bytes: 'Bgc=', more: false } ] );
  socket.receive( { ok: true, data: {} } );
  // The person has not chosen yet: every other command goes on, its reply its own.
  const people = beebeep.participants();
  socket.receive( { ok: true, data: { participants: [] } } );
  assert.deepEqual( await people, [] );
  socket.receive( { event: 'imageAnswered', data: { taken: true } } );
  assert.deepEqual( await shared, { taken: true } );

  // A no is an answer, not an error; and the next picture may go.
  const refused = beebeep.shareImage( new Uint8Array( [ 9 ] ) );
  socket.receive( { ok: true, data: {} } );
  await turn();
  socket.receive( { event: 'imageAnswered', data: { taken: false } } );
  assert.deepEqual( await refused, { taken: false } );
} );

test( 'shareImage rejects the page\'s own mistakes with a fixed code, and is free again after each', async () =>
{
  const { beebeep, socket } = await connected( makeEnvironment( `#session=${ c_session }&token=${ c_token }` ), { maxDataBytes: 4 } );
  // Too large: told at the piece that passes the limit, and no other piece leaves.
  const large = beebeep.shareImage( new Uint8Array( 40 ) );
  socket.receive( { ok: false, error: 'the image is too large', code: 'imageTooLarge' } );
  await assert.rejects( large, { message: 'the image is too large', code: 'imageTooLarge' } );
  await turn();
  assert.equal( socket.sent.length, 2 );

  // Not a picture: known only once it was read, so it comes with the answer.
  const text = beebeep.shareImage( new Uint8Array( [ 1 ] ) );
  socket.receive( { ok: true, data: {} } );
  await turn();
  // One at a time: a second one is refused here, never mixed with the first one's pieces.
  await assert.rejects( beebeep.shareImage( new Uint8Array( [ 2 ] ) ), { code: 'imageBusy' } );
  assert.equal( socket.sent.length, 3 );
  socket.receive( { event: 'imageAnswered', data: { taken: false, code: 'imageNotSupported', error: 'not a PNG or JPEG image' } } );
  await assert.rejects( text, { message: 'not a PNG or JPEG image', code: 'imageNotSupported' } );

  await assert.rejects( beebeep.shareImage( 'a string' ), TypeError );
  const after = beebeep.shareImage( new Uint8Array( [ 3 ] ) );
  assert.equal( socket.sent.length, 4 );
  socket.receive( { ok: true, data: {} } );
  await turn();
  socket.receive( { event: 'imageAnswered', data: { taken: true } } );
  assert.deepEqual( await after, { taken: true } );
} );

test( 'a connection closed between the pieces, or before the answer, ends shareImage and leaves nothing waiting', async () =>
{
  for( const closed_after of [ 'a piece', 'the last piece' ] )
  {
    const { beebeep, socket } = await connected( makeEnvironment( `#session=${ c_session }&token=${ c_token }` ), { maxDataBytes: 2, resumeToken: null } );
    const shared = beebeep.shareImage( new Uint8Array( closed_after === 'a piece' ? 4 : 2 ) );
    if( closed_after === 'the last piece' )
    {
      socket.receive( { ok: true, data: {} } );
      await turn();
    }
    socket.closeFromServer( 1000, '' );
    await assert.rejects( shared, /closed/ );
    await assert.rejects( beebeep.shareImage( new Uint8Array( [ 1 ] ) ), /not connected/ ); // not "busy"
  }
} );
