// Private offline match queue. Only the game service writes stats. The operator's
// worker exchanges jobs over SSH, never via the public Xbox Live endpoints.
'use strict';
const fs = require('fs');
const path = require('path');
const crypto = require('crypto');

const DAY = 86400000;
const maps = [300, 310, 320, 330, 350, 360, 380, 390];
const dayOf = (ms) => Math.floor(ms / DAY);
const dir = process.env.BOT_LEAGUE_DIR || path.join(process.env.DATA_DIR || path.join(__dirname, 'data'), 'bot-league');

function botId(number) {
    if (!Number.isInteger(number) || number < 1 || number > 1000)
        throw Error('Invalid bot number');
    const suffix = number <= 150 ? 0x8000 + number : 0x8100 + number - 151;
    return '0009B0700000' + suffix.toString(16).toUpperCase();
}

// A stable shuffle per UTC date, so restarts cannot change who was due to play.
// Five full passes, then five progressively smaller ones. Rotate who gets the
// extra games daily. A six-player game may straddle two passes.
function plan(day) {
    let state = crypto.createHash('sha256').update('bot fixtures ' + day).digest().readUInt32LE() || 1;
    function roll(n) {
        state ^= state << 13;
        state ^= state >>> 17;
        state ^= state << 5;
        return (state >>> 0) % n;
    }
    function shuffle(a) {
        for (let i = a.length - 1; i > 0; --i) {
            const j = roll(i + 1);
            [a[i], a[j]] = [a[j], a[i]];
        }
        return a;
    }
    const pool = shuffle(Array.from({ length: 1000 }, (_, i) => i + 1));
    const seats = [];
    for (const n of [1000, 1000, 1000, 1000, 1000, 834, 666, 498, 336, 166]) {
        const round = shuffle(pool.slice(0, n));
        const partial = seats.length % 6;
        if (partial) {
            const tail = seats.slice(-partial);
            for (let i = 0; i < 6 - partial; ++i)
                if (tail.includes(round[i])) {
                    const j = round.findIndex((x, k) => k >= 6 && !tail.includes(x));
                    [round[i], round[j]] = [round[j], round[i]];
                }
        }
        seats.push(...round);
    }
    const jobs = [];
    for (let i = 0; i < seats.length; i += 6)
        jobs.push({ id: day + '-' + (i / 6), players: seats.slice(i, i + 6), map: maps[roll(maps.length)],
            seed: roll(0x7ffffffe) + 1, due: day * DAY + Math.floor(i * (DAY - 3600000) / seats.length) });
    return jobs;
}

let today, jobs;
function scheduled(day) {
    if (day !== today) {
        jobs = plan(day);
        today = day;
    }
    return jobs;
}

function validate(result, now) {
    if (!result || typeof result.id !== 'string' || !/^\d{5}-\d{1,4}$/.test(result.id))
        throw Error('Invalid fixture');
    const [day, index] = result.id.split('-').map(Number);
    if (day > dayOf(now) || day < dayOf(now) - 1)
        throw Error('Expired fixture');
    const job = scheduled(day)[index];
    if (!job || job.id !== result.id || job.due > now || result.map !== job.map || result.seed !== job.seed ||
        !Array.isArray(result.players) || result.players.length !== 6 ||
        !job.players.every((p, i) => p === result.players[i]))
        throw Error('Result does not match a scheduled game');
    const scores = result.scores;
    if (!Array.isArray(scores) || scores.length !== 6 ||
        !scores.every(s => Number.isInteger(s) && s >= -200 && s <= 30) ||
        !Number.isInteger(result.ticks) || result.ticks < 300 || result.ticks > 30 * 3600 ||
        (Math.max(...scores) < 25 && result.ticks < 30 * 8 * 60 - 30) || Math.max(...scores) < 1)
        throw Error('Incomplete Slayer result');
    return job;
}

function exchange(result, now = Date.now(), folder = dir) {
    // No games until the installed service has verified its playlist.
    const ready = fs.statSync(path.join(folder, 'ready'), { throwIfNoEntry: false });
    if (!ready || now - ready.mtimeMs > 60000)
        return { offline: true };
    const files = new Set(fs.readdirSync(folder));
    if (result) {
        const job = validate(result, now);
        if (!files.has(job.id + '.done') && !files.has(job.id + '.pending')) {
            // A finished game can be waiting on SSH across midnight. validate()
            // accepts yesterday's fixture, with its original id and receipts.
            const tmp = path.join(folder, job.id + '.tmp-' + process.pid);
            fs.writeFileSync(tmp, JSON.stringify(result), { mode: 0o600 });
            fs.renameSync(tmp, path.join(folder, job.id + '.pending'));
            files.add(job.id + '.pending');
        }
    }
    return nextJob(now, id => files.has(id + '.done') || files.has(id + '.pending'));
}

function nextJob(now, taken) {
    const day = dayOf(now);
    // Stop issuing games in the last 15 minutes (the runner's hard timeout).
    // No yesterday jobs are launched when a worker returns after downtime.
    const midnight = (day + 1) * DAY;
    if (now >= midnight - 900000)
        return { wait: Math.ceil((midnight - now) / 1000) };
    const next = scheduled(day).find(j => !taken(j.id));
    if (!next || next.due > now)
        return { wait: Math.ceil(((next ? next.due : (day + 1) * DAY) - now) / 1000) };
    return { job: next };
}

if (require.main === module) {
    if (process.argv[2] !== 'exchange') throw Error('Usage: bot-league.js exchange');
    process.stdout.write(JSON.stringify(exchange(JSON.parse(fs.readFileSync(0, 'utf8')))) + '\n');
}

// Same playlist rules as multiplayer_game_hopper.cpp. The league uses the
// installed Lone Wolves table, FFA standings, normal game quality and weights.
function level(rules, mu, sigma, won) {
    const score = (mu - rules.multiplier * sigma) * 8.3333;
    let skill = 1;
    rules.thresholds.forEach((t, i) => { if (score >= t) skill = i + 2; });
    rules.wins.forEach((n, i) => { if (n > 0 && won >= n) skill = Math.max(skill, i + 1); });
    return skill;
}

function weight(table, step, value) {
    const i = Math.min(table.length - 1, Math.floor(value / step));
    return i === table.length - 1 ? table[i] :
        table[i] + Math.trunc((value % step) * (table[i + 1] - table[i]) / step);
}

function rate(players, rules, rateCounted) {
    const c = 2 * rules.beta ** 2;
    let quality = 100;
    for (const p of players)
        for (const q of players) {
            if (p === q) continue;
            const v = c + p.sigma ** 2 + q.sigma ** 2;
            quality = Math.min(quality, Math.floor(100 * Math.sqrt(c / v) * Math.exp(-0.5 * (p.mu - q.mu) ** 2 / v)));
        }
    const clamp = x => Math.max(1, Math.min(100, Math.trunc(x)));
    const qualityWeight = clamp(weight(rules.quality, 25, clamp(quality)));
    for (const p of players) {
        const skill = level(rules, p.mu, p.sigma, p.won);
        const base = clamp(clamp(weight(rules.games, 50, p.played)) * clamp(weight(rules.skill, 10, skill)) / 100);
        p.weight = clamp(base * qualityWeight / 100);
    }
    if (!rateCounted(players, rules) || players.some(p => !Number.isFinite(p.newMu) ||
        !Number.isFinite(p.newSigma) || p.newSigma <= 0))
        throw Error('Invalid bot rating');
}

// Receipts live with the same atomic stats.json write as all six players.
// A retry, including a crash after that write, cannot award the fixture twice.
function apply(result, now, { stats, matches, rules, rateCounted }, archived = false) {
    const playedAt = archived ? result.finishedAt : now;
    if (!Number.isSafeInteger(playedAt) || playedAt > now)
        throw Error('Invalid completion time');
    const job = validate(result, playedAt);
    const ids = job.players.map(botId);
    const records = ids.map(id => stats.get(id) || {});
    const done = records.filter(r => r.botLeague?.includes(job.id) || r.botLeagueBank?.includes(job.id)).length;
    if (done === 6) return 'duplicate';
    if (done) throw Error('Inconsistent bot receipts');
    const prior = [];
    for (const m of matches.values()) {
        for (const id of ids) {
            const rec = m.stats.get(id);
            if (!rec || rec.leagueClosed) continue;
            // Leave time for quitters, host migration, late writes and idle corrections.
            if (rec.closed ? now - rec.closed < 600000 : now - (m.opened || m.touched) < 3600000)
                return 'busy';
            prior.push(rec);
        }
    }
    const view = 0xffff0009;
    const players = records.map((r, i) => ({
        team: i, place: result.scores[i], mu: r[view]?.[63] ?? 3, sigma: r[view]?.[64] ?? 1,
        played: r[11]?.[2] || 0, won: r[11]?.[3] || 0
    }));
    rate(players, rules, rateCounted);
    const seconds = Math.floor(playedAt / 1000);
    const updates = players.map((p, i) => {
        const old = records[i], global = { ...old[1] }, playlist = { ...old[11] };
        const win = players.filter(q => q.place > p.place).length < 3 ? 1 : 0;
        const skill = level(rules, p.newMu, p.newSigma, p.won + win);
        global[4] = (global[4] || 0) + win;
        global[6] = Math.min(global[6] || seconds, seconds);
        global[7] = Math.max(global[7] || 1, skill);
        global[8] = Math.max(global[8] || 0, seconds);
        global[9] = (global[9] || 0) + 1;
        global[10] = (global[10] || 0) + 1;
        global[11] = (global[11] || 0) + win;
        playlist[1] = (playlist[1] || 0) + 1;
        playlist[2] = p.played + 1;
        playlist[3] = p.won + win;
        playlist[4] = skill;
        playlist[5] = (playlist[5] ?? p.won) + win;
        // Only a finite pre-launch archive may be replayed after the two-day live window.
        const receipts = archived ? { botLeagueBank: [...(old.botLeagueBank || []), job.id] } :
            { botLeague: [...(old.botLeague || []).filter(id => parseInt(id, 10) >= dayOf(now) - 1), job.id] };
        return { ...old, 1: global, 11: playlist, [view]: { 63: p.newMu, 64: p.newSigma },
            ...receipts };
    });
    for (const rec of prior) rec.leagueClosed = true;
    ids.forEach((id, i) => stats.set(id, updates[i]));
    return 'counted';
}

function archiveFiles(folder) {
    return fs.readdirSync(folder).filter(n => /^\d{5}-\d{1,4}\.json$/.test(n))
        .sort((a, b) => a.localeCompare(b, 'en', { numeric: true }));
}

function archivedGame(folder, name) {
    const file = path.join(folder, name);
    if (fs.statSync(file).size > 1024) throw Error('Oversized saved result');
    const result = JSON.parse(fs.readFileSync(file, 'utf8'));
    if (result.id + '.json' !== name) throw Error('Wrong saved fixture');
    return result;
}

// An optional read-only snapshot of the original bots. Only the offline
// scorer uses this. Keep each bot's server values for comparison in the UI.
function originalProfiles({ asOf, profiles }, now = Date.now()) {
    if (!Number.isSafeInteger(asOf) || asOf < 1 || asOf > now + 60000 ||
        !profiles || Object.keys(profiles).length !== 150)
        throw Error('Incomplete or invalid server snapshot');
    const stats = new Map();
    for (let n = 1; n <= 150; ++n) {
        const id = botId(n);
        const row = profiles[id];
        const global = row?.[1], playlist = row?.[11], rating = row?.[0xffff0009];
        if (!global || !playlist || !rating || Object.keys(row).length !== 3 ||
            ![4, 5, 6, 7, 8, 9, 10, 11].every(k => Number.isSafeInteger(global[k])) ||
            ![1, 2, 3, 4, 5].every(k => Number.isSafeInteger(playlist[k]) && playlist[k] >= 0) ||
            playlist[3] > playlist[2] || playlist[4] < 1 || playlist[4] > 50 ||
            !Number.isFinite(rating[63]) || !Number.isFinite(rating[64]) || rating[64] <= 0)
            throw Error('Invalid bot profile ' + n);
        stats.set(id, { ...row, botLeagueBank: [], botLeagueOrigin: { asOf, ...row } });
    }
    return stats;
}

// Start again from the server values rather than adding a baseline to
// already-rated rows. All six ratings depend on everyone else's starting
// skill, so even the new bots need their results replayed in order.
function refreshBank(context, root, folder, now) {
    const file = path.join(root, 'standings', 'online.json');
    if (!fs.existsSync(file)) return false;
    const snapshot = JSON.parse(fs.readFileSync(file, 'utf8'));
    const last = context.stats.get(botId(1))?.botLeagueOrigin?.asOf;
    if (last && snapshot.asOf <= last) return false;
    const stats = originalProfiles(snapshot, now);
    const replay = { ...context, stats, matches: new Map() };
    for (const name of archiveFiles(folder))
        apply(archivedGame(folder, name), now, replay, true);
    for (const [id, row] of context.stats) {
        const receipts = new Set(stats.get(id)?.botLeagueBank);
        if ((row.botLeagueBank || []).some(game => !receipts.has(game)))
            throw Error('A previously scored game is missing from the archive');
    }
    context.stats.clear();
    for (const [id, row] of stats) context.stats.set(id, row);
    return true;
}

// Only the offline scorer may wait here. A Windows reader can briefly block
// replacement of stats.json between two games finishing together. Retry the
// file writes with the already calculated ratings, never the game itself.
function retryLocalWrite(write) {
    for (let attempt = 0; ; ++attempt) {
        try {
            return write();
        } catch (e) {
            if (process.platform !== 'win32' || attempt >= 12 || !['EPERM', 'EBUSY', 'EACCES'].includes(e.code))
                throw e;
            const delay = Math.min(10 * 2 ** attempt, 500);
            Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, delay);
        }
    }
}

// The Windows worker keeps each original result. The local standings are
// provisional. Only game results travel to the service, never local totals.
function bank(context, root, result, now = Date.now()) {
    const folder = path.join(root, 'results');
    fs.mkdirSync(folder, { recursive: true });
    const refreshed = refreshBank(context, root, folder, now);
    if (result) {
        if (!Number.isSafeInteger(result.finishedAt) || result.finishedAt > now)
            throw Error('Invalid completion time');
        const job = validate(result, result.finishedAt);
        const file = path.join(folder, job.id + '.json');
        if (fs.existsSync(file)) {
            const existing = JSON.parse(fs.readFileSync(file, 'utf8'));
            if (JSON.stringify(existing) !== JSON.stringify(result))
                throw Error('Conflicting saved scoreboards');
        } else {
            const tmp = file + '.tmp';
            retryLocalWrite(() => fs.writeFileSync(tmp, JSON.stringify(result), { mode: 0o600, flush: true }));
            retryLocalWrite(() => fs.renameSync(tmp, file));
        }
        if (apply(result, now, context, true) === 'busy')
            throw Error('Unexpected active match in local standings');
    }
    if (refreshed || result) retryLocalWrite(() => context.flush());
    const files = new Set(fs.readdirSync(folder));
    return nextJob(now, id => files.has(id + '.json'));
}

// Import a private, closed archive in fixture order before new jobs are
// served. Work in small batches and leave the original scoreboards intact.
function archiveReader(folder) {
    const files = archiveFiles(folder);
    let index = 0;
    return function advance(context, now, queue) {
        const completed = [];
        while (index + completed.length < files.length && completed.length < 32) {
            const name = files[index + completed.length];
            const result = archivedGame(folder, name);
            if (apply(result, now, context, true) === 'busy') break;
            completed.push(result);
        }
        if (completed.length) {
            context.flush();
            for (const r of completed)
                if (parseInt(r.id, 10) >= dayOf(now) - 1)
                    fs.writeFileSync(path.join(queue, r.id + '.done'), JSON.stringify(r), { mode: 0o600 });
            index += completed.length;
        }
        return index === files.length;
    };
}

function poll(context, now = Date.now(), folder = dir) {
    const ready = path.join(folder, 'ready');
    const completed = [];
    for (const name of fs.readdirSync(folder).sort()) {
        const m = /^(\d{5})-(\d{1,4})\.(done|pending)$/.exec(name);
        if (!m) continue;
        const file = path.join(folder, name);
        if (Number(m[1]) < dayOf(now) - 1) {
            if (m[3] === 'done') fs.unlinkSync(file);
            else fs.renameSync(file, file + '.expired');
            continue;
        }
        if (m[3] !== 'pending') continue;
        let result;
        try {
            if (fs.statSync(file).size > 1024) throw Error('Oversized result');
            result = JSON.parse(fs.readFileSync(file, 'utf8'));
            if (result.id + '.pending' !== name) throw Error('Wrong fixture id');
            validate(result, now);
        } catch (e) {
            fs.renameSync(file, file + '.invalid');
            context.log('Rejected bot-only result', name, e.message);
            continue;
        }
        if (apply(result, now, context) !== 'busy')
            completed.push(file);
        if (completed.length >= 8) break;
    }
    if (completed.length) {
        context.flush();
        for (const file of completed) fs.renameSync(file, file.replace(/\.pending$/, '.done'));
    }
    fs.writeFileSync(ready, String(now), { mode: 0o600 });
}

function start(context) {
    fs.mkdirSync(dir, { recursive: true, mode: 0o700 });
    const archive = process.env.BOT_LEAGUE_ARCHIVE;
    if (archive) fs.rmSync(path.join(dir, 'ready'), { force: true });
    let advance = archive && archiveReader(archive);
    const tick = () => {
        try {
            if (advance && !advance(context, Date.now(), dir)) return;
            advance = null;
            poll(context);
        }
        catch (e) { context.log('Bot league paused:', e.message); }
    };
    tick();
    setInterval(tick, 10000).unref();
}

module.exports = { plan, botId, exchange, apply, poll, start, bank, archiveReader, originalProfiles };
