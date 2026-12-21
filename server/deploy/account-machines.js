#!/usr/bin/env node
// List the machines an account is linked to, remove any of them, or delete the account's saves. Players remove
// machines themselves in the launcher, but only ones linked after their own: this is for the rest. It changes nothing
// while the server is running, because the server writes these files itself.
//
// usage: sudo systemctl stop halo3-server
//        sudo -u halo3 node account-machines.js /opt/halo3-server/data "<gamertag or xuid>" [remove <id> | delete-saves]
//        sudo systemctl start halo3-server
'use strict';
const fs = require('fs');
const path = require('path');

const [dataDir, who, command, id, ...extra] = process.argv.slice(2);
if (!dataDir || !who || extra.length || !(command === undefined || (command === 'remove' && id) ||
    (command === 'delete-saves' && id === undefined))) {
    console.error('usage: node account-machines.js <data dir> "<gamertag or xuid>" [remove <id> | delete-saves]');
    process.exit(2);
}
if (command && serverRunning()) {
    console.error('The server is running. Stop it first. Nothing changed.');
    process.exit(1);
}
const file = path.join(dataDir, 'accounts.json');
const accounts = JSON.parse(fs.readFileSync(file, 'utf8'));
const account = accounts.find((a) => a.xuid === who.toUpperCase()) ||
    accounts.find((a) => a.gamertag.toLowerCase() === who.toLowerCase());
if (!account) {
    console.error(`No account called "${who}".`);
    process.exit(1);
}

function serverRunning() {
    try {
        process.kill(+fs.readFileSync(path.join(dataDir, 'server.pid'), 'utf8'), 0); // 0: only asks if it is there
        return true;
    } catch (e) {
        return e.code === 'EPERM'; // there, but another user's; otherwise no file, or no such process
    }
}

if (command === 'remove') {
    const devices = account.devices || [];
    if (id === 'first') {
        if (!devices.length) {
            console.error('That is the only machine: nobody could sign in to the account again. Nothing changed.');
            process.exit(1);
        }
        // the next machine takes its place, so the account always has a first one
        account.tokenHash = devices[0].tokenHash;
        account.platform = devices[0].platform;
    } else if (!devices.some((d) => d.id === id)) {
        console.error(`No machine "${id}". Nothing changed.`);
        process.exit(1);
    }
    account.devices = id === 'first' ? devices.slice(1) : devices.filter((d) => d.id !== id);
    fs.copyFileSync(file, `${file}.before-remove-${Date.now()}`);
    const tmp = `${file}.machines.tmp`; // not the server's own
    fs.writeFileSync(tmp, JSON.stringify(accounts, null, 1), { mode: 0o600 });
    fs.renameSync(tmp, file);
    console.log(`Removed ${id}.`);
} else if (command === 'delete-saves') {
    fs.rmSync(path.join(dataDir, 'saves', account.xuid), { recursive: true, force: true });
    console.log('Saves deleted. The machines keep their own copies.');
}
console.log(`${account.xuid} "${account.gamertag}"`);
for (const d of [{ id: 'first', platform: account.platform }, ...(account.devices || [])])
    console.log(`  ${d.id}  ${d.platform || 'unknown'}`);
