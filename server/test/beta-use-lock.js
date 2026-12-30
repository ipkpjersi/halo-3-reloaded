// Preloaded only in the Windows smoke server. Simulate a sharing violation on
// the first replacement, then require the old file to survive until the retry.
'use strict';
const assert = require('assert');
const fs = require('fs');
const path = require('path');
const file = path.join(process.env.DATA_DIR, 'beta-use.json');
const marker = path.join(process.env.DATA_DIR, 'beta-lock-tested');
const rename = fs.renameSync;
let previous;

fs.renameSync = (from, to) => {
    if (to !== file || fs.existsSync(marker))
        return rename(from, to);
    if (!previous) {
        if (!fs.existsSync(file))
            return rename(from, to);
        previous = fs.readFileSync(file);
        throw Object.assign(new Error('beta-use.json is in use'), { code: 'EPERM' });
    }
    assert.deepStrictEqual(fs.readFileSync(file), previous);
    rename(from, to);
    fs.writeFileSync(marker, '');
};
