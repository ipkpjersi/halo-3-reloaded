'use strict';
// The queue of players' reports: bounded memory, room kept on the disk and for recordings, and a server that still
// answers during a burst. Run: node server/test/report-queue.js [path of another server.js to compare]
const assert = require('assert');
const { spawn } = require('child_process');
const crypto = require('crypto');
const fs = require('fs');
const http = require('http');
const os = require('os');
const path = require('path');
const zlib = require('zlib');

const script = path.resolve(process.argv[2] || path.join(__dirname, '..', 'server.js'));
const measureOnly = process.argv.length > 2;
const API = 18480;
const PLAYERS = 12;
let address = 0; // each request from its own address: new accounts are limited per address

function call(method, p, body, token, type = 'application/json') {
    return new Promise((resolve, reject) => {
        const data = Buffer.isBuffer(body) ? body : Buffer.from(body === undefined ? '' : JSON.stringify(body));
        const headers = { 'X-Halo3-Protocol-Version': '1', 'Content-Type': type, 'Content-Length': data.length };
        headers['X-Forwarded-For'] = '10.0.0.' + (++address % 250);
        if (Buffer.isBuffer(body)) headers['Content-Encoding'] = 'gzip';
        if (token) headers.Authorization = 'Bearer ' + token;
        const req = http.request({ host: '127.0.0.1', port: API, method, path: p, headers, agent: false }, (res) => {
            let text = '';
            res.on('data', (c) => (text += c));
            res.on('end', () => resolve([res.statusCode, text ? JSON.parse(text) : null]));
        });
        req.on('error', reject);
        req.end(data);
    });
}
const upload = (p, gz, token) => call('POST', p, gz, token, 'application/octet-stream');

// A match recording of `raw` bytes that packs down to roughly `packed`.
function recording(raw, packed) {
    const b = Buffer.alloc(raw);
    b.writeUInt32LE(0x43455242, 0);
    b.writeUInt16LE(1, 4);
    b.writeUInt16LE(44, 6);
    b.writeInt32LE(380, 8);
    b.writeInt32LE(1, 16);
    b.writeUInt32LE(raw - 44, 32);
    crypto.randomFillSync(b, 44, packed);
    return zlib.gzipSync(b);
}

function diagnostic(launch) {
    const d = Buffer.alloc(32768);
    [0x58443348, 1, 32768, 2, 4, launch, 456, 1].forEach((v, i) => d.writeUInt32LE(v, i * 4));
    for (const [i, v] of [[25, 1], [16, 1], [84, 127], [85, 96]]) d.writeUInt32LE(v, i * 4);
    d.writeUInt32LE(1, 896);
    d.writeUInt32LE(1, 908);
    crypto.randomFillSync(d, 32, 4);
    return zlib.gzipSync(d);
}

async function withServer(env, work) {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'h3-queue-'));
    let text = '';
    const server = spawn(process.execPath, [script], {
        env: { ...process.env, API_PORT: API, RELAY_PORT: API + 1, STORAGE_PORT: API + 2, DATA_DIR: path.join(dir, 'data'),
            STORAGE_DIR: dir, PUBLIC_IP: '127.0.0.1', BOT_TELEMETRY_MIN_INTERVAL_MS: '0', LOG: '1', ...env },
        stdio: ['ignore', 'pipe', 'pipe'],
    });
    for (const s of [server.stdout, server.stderr]) s.on('data', (c) => (text += c));
    try {
        for (let i = 0; ; ++i) {
            try { await call('GET', '/status'); break; } catch (e) {
                if (i > 50) throw e;
                await new Promise((r) => setTimeout(r, 100));
            }
        }
        await work({ dir: path.join(dir, 'data', 'bot_telemetry'), log: () => text });
    } finally {
        server.kill();
        await new Promise((r) => server.once('close', r));
        fs.rmSync(dir, { recursive: true, force: true });
    }
}

async function signUp(name) {
    const [st, body] = await call('POST', '/xlive/v1/accounts', { gamertag: name });
    assert.strictEqual(st, 201, JSON.stringify(body));
    return body.token;
}

async function main() {
    // A burst: everyone's match ends at once. The longest wait for a small request is what a relayed game would feel.
    await withServer({}, async ({ dir }) => {
        const token = await signUp('Queue Burst');
        const gz = recording(6 * 1024 * 1024, 700000);
        let busy = true, worst = 0;
        const probe = (async () => {
            while (busy) {
                const t = process.hrtime.bigint();
                await call('GET', '/status');
                worst = Math.max(worst, Number(process.hrtime.bigint() - t) / 1e6);
            }
        })();
        const all = await Promise.all(Array.from({ length: PLAYERS }, () => upload('/xlive/v1/bots/recordings', gz, token)));
        busy = false;
        await probe;
        console.log(`burst of ${PLAYERS}: ${all.filter(([s]) => s === 200).length} stored, longest wait ${worst.toFixed(0)} ms`);
        assert.ok(all.every(([s]) => s === 200), JSON.stringify(all));
        assert.strictEqual(fs.readdirSync(path.join(dir, 'recordings')).length, 2 * PLAYERS);
    });
    if (measureOnly) return;

    // More at once than memory is set aside for: some are told to come back, none are lost, and it recovers.
    await withServer({ UPLOADS_HELD_MAX_BYTES: '2000000' }, async ({ dir, log }) => {
        const token = await signUp('Queue Memory');
        const gz = recording(6 * 1024 * 1024, 700000);
        const all = await Promise.all(Array.from({ length: PLAYERS }, () => upload('/xlive/v1/bots/recordings', gz, token)));
        const stored = all.filter(([s]) => s === 200).length, busy = all.filter(([s, b]) => s === 503 && b.error === 'busy').length;
        assert.ok(stored >= 1 && busy >= 1 && stored + busy === PLAYERS, JSON.stringify(all));
        assert.strictEqual(fs.readdirSync(path.join(dir, 'recordings')).length, 2 * stored);
        for (let i = 0; i < 4; ++i) // each one alone fits again: the room is given back
            assert.strictEqual((await upload('/xlive/v1/bots/recordings', gz, token))[0], 200);
        assert.match(log(), /reports refused: 1 \(busy\)/);
    });

    // Diagnostics stop at half of the queue. A recording still fits.
    await withServer({ BOT_DATA_MAX_BYTES: '6000' }, async ({ dir }) => {
        const codes = [];
        for (let i = 0; i < 30 && codes.at(-1) !== 503; ++i)
            codes.push((await upload('/xlive/v1/diagnostics', diagnostic(1000 + i), await signUp('Queue D' + i)))[0]);
        assert.ok(codes.length > 1 && codes.at(-1) === 503 && codes.slice(0, -1).every((c) => c === 200), codes.join());
        const files = fs.readdirSync(path.join(dir, 'diagnostics'));
        const size = files.reduce((n, f) => n + fs.statSync(path.join(dir, 'diagnostics', f)).size, 0);
        assert.ok(files.length === codes.length - 1 && size <= 3000, String(size));
        assert.strictEqual((await upload('/xlive/v1/bots/recordings', recording(100, 10), await signUp('Queue R')))[0], 200);
    });

    // The disk's reserve is never used.
    await withServer({ BOT_DATA_DISK_RESERVE_MB: '1000000000' }, async ({ dir, log }) => {
        const [st, body] = await upload('/xlive/v1/bots/recordings', recording(100, 10), await signUp('Queue Disk'));
        assert.ok(st === 503 && body.error === 'spool_full', JSON.stringify(body));
        assert.deepStrictEqual(fs.readdirSync(path.join(dir, 'recordings')), []);
        assert.match(log(), /reports refused: 1 \(spool_full\)/);
    });
    console.log('report queue test passed');
}

main().catch((e) => {
    console.error(e);
    process.exit(1);
});
