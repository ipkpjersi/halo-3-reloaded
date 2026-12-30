#!/usr/bin/env node
// Invite players to beta builds: make access codes, see who has used them, switch one off.
// It edits DATA_DIR/beta.json, which the server reads again whenever it changes: no restart is needed.
//
//   node beta.js channel <id> "<name>"     add a build line, or rename it (id: a short word such as "bots"; the name
//                                          is what a player sees in the launcher, such as "Bots beta")
//   node beta.js invite "<who>" <id>[,<id>]  make a code for one person, for one or more build lines
//   node beta.js list                      every code: who it is for, who used it and when, which build they have
//   node beta.js off <code or who>         switch a code off (the others keep working)
//   node beta.js on <code or who>          switch it back on
//   node beta.js unlock <code or who>      forget which gamertag a code belongs to (the next one to use it keeps it)
//   node beta.js grant <code or who> <id>  open another build line to a code that exists
//   node beta.js close <id> | open <id>    finish a build line for everyone, or open it again
//   node beta.js move <old id> <new id>    finish a build line and move its players onto another one: every code
//                                          for the old line opens the new one too, and a launcher that followed the
//                                          old line follows the new one from then on, without the player doing anything
//   node beta.js log [lines]               what happened lately (codes used, refused, builds downloaded)
//   node beta.js repo <owner/name>         the private GitHub repository the builds are in
//   node beta.js token                     save the GitHub token that reads that repository (typed or piped in)
//
// Options:  --data-dir <dir>   the server's data folder (default: DATA_DIR, /opt/halo3-server/data, or ../data)
//           --ssh "<where>"    run on the server from your own PC, e.g. --ssh "-i ~/.ssh/key user@host"
//                              (or set HALO3_BETA_SSH once). This file is sent over; nothing is installed there.
'use strict';

const crypto = require('crypto');
const fs = require('fs');
const path = require('path');

function fail(text) {
    console.error(text);
    process.exit(1);
}

const args = [];
let dataDir = '';
let ssh = process.env.HALO3_BETA_SSH || '';
for (let i = 2; i < process.argv.length; i++) {
    const a = process.argv[i];
    if (a === '--data-dir' && i + 1 < process.argv.length)
        dataDir = path.resolve(process.argv[++i]);
    else if (a === '--ssh' && i + 1 < process.argv.length)
        ssh = process.argv[++i];
    else if (a === '--local')
        ssh = '';
    else
        args.push(a);
}

if (ssh && !dataDir) {
    // Run this same file on the server, as the server's own user. It is sent from this PC each time.
    const quote = (s) => "'" + String(s).replace(/'/g, "'\\''") + "'";
    let remote = 'sudo -u halo3 node - ' + args.map(quote).join(' ');
    const input = fs.readFileSync(__filename);
    const token = args[0] === 'token';
    if (token) {
        // The token arrives on the input as well: the server takes exactly this file's bytes off the front, and
        // what is typed or piped in follows. (The file cannot ride in the command itself: it is too long for one.)
        if (process.stdin.isTTY)
            console.error('Paste the GitHub token and press Enter:');
        remote = `T=$(mktemp) && dd bs=${input.length} count=1 iflag=fullblock of="$T" 2>/dev/null && chmod 644 "$T" && ` +
            'sudo -u halo3 node "$T" token; R=$?; rm -f "$T"; exit $R';
    }
    const child = require('child_process').spawn('ssh', [...ssh.split(/\s+/).filter(Boolean), remote],
        { stdio: ['pipe', 'inherit', 'inherit'] });
    child.on('error', (e) => fail('ssh could not be started: ' + e.message));
    child.on('exit', (code) => process.exit(code === null ? 1 : code));
    child.stdin.on('error', () => {});
    if (token) {
        child.stdin.write(input);
        process.stdin.pipe(child.stdin);
    } else {
        child.stdin.end(input);
    }
} else {
    main();
}

function main() {
if (!dataDir) {
    if (process.env.DATA_DIR)
        dataDir = path.resolve(process.env.DATA_DIR);
    else if (fs.existsSync('/opt/halo3-server/data'))
        dataDir = '/opt/halo3-server/data';
    else
        dataDir = path.resolve(__dirname, '..', 'data');
}
const FILE = path.join(dataDir, 'beta.json');
const USE_FILE = path.join(dataDir, 'beta-use.json');
const LOG_FILE = path.join(dataDir, 'beta-log.ndjson');
const TOKEN_FILE = path.join(dataDir, 'beta-github.token');

function readJson(file, fallback) {
    try {
        return JSON.parse(fs.readFileSync(file, 'utf8'));
    } catch (e) {
        if (e.code === 'ENOENT')
            return fallback;
        fail(`${file} could not be read: ${e.message}`);
    }
}

const admin = readJson(FILE, {});
admin.channels = admin.channels && typeof admin.channels === 'object' ? admin.channels : {};
admin.codes = admin.codes && typeof admin.codes === 'object' ? admin.codes : {};

function save() {
    fs.mkdirSync(dataDir, { recursive: true });
    const tmp = FILE + '.tmp';
    fs.writeFileSync(tmp, JSON.stringify(admin, null, 1) + '\n', { mode: 0o600 });
    fs.renameSync(tmp, FILE);
}

const plain = (text) => String(text || '').toUpperCase().replace(/[^A-Z0-9]/g, '');
const dashed = (code) => code.length === 10 ? code.slice(0, 5) + '-' + code.slice(5) : code;
const when = (ms) => ms ? new Date(ms).toISOString().slice(0, 16).replace('T', ' ') : '';

// A code or the name it was made for -> the code.
function find(text) {
    if (!text)
        fail('Say which code: the code itself, or who it is for.');
    const code = plain(text);
    if (admin.codes[code])
        return code;
    const named = Object.keys(admin.codes).filter((c) => String(admin.codes[c].for).toLowerCase() === String(text).toLowerCase());
    if (named.length === 1)
        return named[0];
    fail(named.length ? `More than one code is for "${text}": use the code itself.` : `No code "${text}".`);
}

function channel(id) {
    if (!/^[a-z][a-z0-9]{0,15}$/.test(String(id || '')))
        fail('A build line is a short lower-case word, such as "bots" (letters and digits, starting with a letter).');
    return id;
}

const [command, a1, a2] = args;
switch (command) {
case 'channel': {
    const id = channel(a1);
    const name = String(a2 || '').trim();
    if (!name || name.length > 24 || !/^[\x20-\x7b\x7d\x7e]+$/.test(name))
        fail('Give the name players will see, up to 24 plain characters: node beta.js channel bots "Bots beta"');
    admin.channels[id] = { ...admin.channels[id], name };
    save();
    console.log(`Build line "${id}" is shown to players as "${name}". Its builds are tagged vX.Y.Z-${id}.N.`);
    break;
}
case 'close':
case 'open': {
    const id = channel(a1);
    if (!admin.channels[id])
        fail(`No build line "${id}".`);
    admin.channels[id].closed = command === 'close' ? new Date().toISOString() : undefined;
    if (command === 'open')
        admin.channels[id].next = undefined;
    save();
    console.log(command === 'close'
        ? `"${id}" is finished: nobody gets its builds now, and its players go back to Release.`
        : `"${id}" is open again.`);
    break;
}
case 'move': {
    const from = channel(a1), to = channel(a2);
    if (!admin.channels[from])
        fail(`No build line "${from}".`);
    if (!admin.channels[to])
        fail(`No build line "${to}" yet. Add it first: node beta.js channel ${to} "<name players see>"`);
    if (from === to || admin.channels[to].closed)
        fail(`"${to}" cannot take over from "${from}".`);
    let moved = 0;
    for (const code of Object.keys(admin.codes)) {
        const list = new Set(admin.codes[code].channels || []);
        if (!list.has(from))
            continue;
        list.add(to);
        admin.codes[code].channels = [...list];
        moved++;
    }
    admin.channels[from].closed = admin.channels[from].closed || new Date().toISOString();
    admin.channels[from].next = to;
    save();
    console.log(`"${from}" is finished and "${to}" has taken over: ${moved} code(s) now open "${admin.channels[to].name}".`);
    console.log(`A launcher on an older "${from}" build is given its last one first, then moves to "${to}" on its own.`);
    break;
}
case 'invite': {
    const who = String(a1 || '').trim();
    const ids = String(a2 || '').split(',').filter(Boolean).map(channel);
    if (!who || !ids.length)
        fail('usage: node beta.js invite "<who>" <build line>[,<build line>]');
    for (const id of ids)
        if (!admin.channels[id])
            fail(`No build line "${id}" yet. Add it first: node beta.js channel ${id} "<name players see>"`);
    // ten characters that cannot be mistaken for one another when read out or typed
    const letters = 'ABCDEFGHJKMNPQRSTUVWXYZ23456789';
    let code;
    do {
        code = Array.from(crypto.randomBytes(10), (b) => letters[b % letters.length]).join('');
    } while (admin.codes[code]);
    admin.codes[code] = { for: who, channels: ids, created: new Date().toISOString() };
    save();
    console.log(`Access code for ${who}:  ${dashed(code)}`);
    console.log(`It opens: ${ids.map((id) => admin.channels[id].name).join(', ')}. It will belong to the first gamertag that uses it.`);
    break;
}
case 'grant': {
    const code = find(a1);
    const id = channel(a2);
    if (!admin.channels[id])
        fail(`No build line "${id}".`);
    const list = new Set(admin.codes[code].channels || []);
    list.add(id);
    admin.codes[code].channels = [...list];
    save();
    console.log(`${dashed(code)} (${admin.codes[code].for}) now also opens "${admin.channels[id].name}".`);
    break;
}
case 'off':
case 'on': {
    const code = find(a1);
    admin.codes[code].revoked = command === 'off' ? new Date().toISOString() : undefined;
    save();
    console.log(command === 'off'
        ? `${dashed(code)} (${admin.codes[code].for}) is switched off. Their launcher goes back to Release the next time it checks.`
        : `${dashed(code)} (${admin.codes[code].for}) is switched on again.`);
    break;
}
case 'unlock': {
    const code = find(a1);
    // Each unlock needs a distinct marker, even on a coarse clock or after a clock adjustment.
    const entry = admin.codes[code];
    entry.reset = Math.max(Date.now(), (entry.reset || 0) + 1);
    save();
    console.log(`${dashed(code)} (${admin.codes[code].for}) is free again: the next gamertag to use it keeps it.`);
    break;
}
case 'repo': {
    if (!/^[\w.-]{1,64}\/[\w.-]{1,64}$/.test(String(a1 || '')))
        fail('usage: node beta.js repo <owner/name>');
    admin.repo = a1;
    save();
    console.log(`Beta builds are read from the GitHub repository ${a1}.`);
    break;
}
case 'token': {
    let token = '';
    process.stdin.setEncoding('utf8');
    if (process.stdin.isTTY)
        console.error('Paste the GitHub token and press Enter:');
    process.stdin.on('data', (c) => {
        token += c;
        if (token.includes('\n'))
            process.stdin.pause(), done();
    });
    process.stdin.on('end', done);
    let saved = false;
    function done() {
        if (saved)
            return;
        saved = true;
        token = token.trim().split(/\s+/)[0] || '';
        if (token.length < 20)
            fail('That does not look like a token.');
        fs.mkdirSync(dataDir, { recursive: true });
        fs.writeFileSync(TOKEN_FILE, token + '\n', { mode: 0o600 });
        fs.chmodSync(TOKEN_FILE, 0o600);
        console.log(`Saved the token (${token.length} characters) to ${TOKEN_FILE}.`);
    }
    break;
}
case 'list': {
    const use = readJson(USE_FILE, {});
    const names = Object.keys(admin.channels);
    console.log('Build lines:' + (names.length ? '' : ' none yet'));
    for (const id of names)
        console.log(`  ${id.padEnd(10)} "${admin.channels[id].name}"${admin.channels[id].closed ? '  (finished' + (admin.channels[id].next ? `, moved to ${admin.channels[id].next})` : ')') : ''}`);
    const codes = Object.keys(admin.codes);
    console.log('\nCodes:' + (codes.length ? '' : ' none yet'));
    for (const code of codes) {
        const c = admin.codes[code];
        let u = use[code];
        // Match betaAccess in server.js, including claims saved before the reset marker was recorded.
        if (u && c.reset && (u.reset === undefined ? !(u.firstUsed > c.reset) : u.reset !== c.reset))
            u = null;
        const state = c.revoked ? 'SWITCHED OFF' : u ? 'in use' : 'not used yet';
        console.log(`  ${dashed(code)}  for ${c.for}  [${(c.channels || []).join(', ')}]  ${state}`);
        if (u) {
            console.log(`      gamertag ${u.gamertag}, first used ${when(u.firstUsed)}, last seen ${when(u.lastUsed)} (UTC)`);
            console.log(`      launcher on ${u.launcher || 'unknown'}, newest build offered ${u.tag || 'none'}, downloads ${u.downloads || 0}`);
        }
    }
    console.log(`\nGitHub repository: ${admin.repo || '(the server\'s default)'}; token ${fs.existsSync(TOKEN_FILE) ? 'saved' : 'NOT saved yet'}`);
    break;
}
case 'log': {
    let lines = [];
    try {
        lines = fs.readFileSync(LOG_FILE, 'utf8').trim().split('\n');
    } catch { /* nothing has happened yet */ }
    for (const line of lines.slice(-(+a1 || 30))) {
        try {
            const { at, event, ...rest } = JSON.parse(line);
            const who = rest.for ? `${rest.for} (${rest.gamertag})` : rest.gamertag || '';
            const more = [rest.code && dashed(rest.code), rest.channel || (rest.channels || []).join(','), rest.tag, rest.file,
                rest.owner && `belongs to ${rest.owner}`].filter(Boolean).join('  ');
            console.log(`${at.slice(0, 16).replace('T', ' ')}  ${event.padEnd(34)} ${who}  ${more}`);
        } catch { /* a broken line */ }
    }
    if (!lines.length || !lines[0])
        console.log('Nothing yet.');
    break;
}
default:
    console.error(fs.readFileSync(__filename, 'utf8').split('\n').slice(1, 20).map((l) => l.replace(/^\/\/ ?/, '')).join('\n'));
    process.exit(2);
}
}
