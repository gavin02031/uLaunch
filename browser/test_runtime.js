// Exercise the definitions actually installed in the pinned browser source.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const source = fs.readFileSync(process.argv[2], 'utf8');
function section(start, end) {
    const first = source.indexOf(start);
    const last = source.indexOf(end, first);
    assert(first >= 0 && last > first);
    return source.slice(first, last);
}
const api = {Uint8Array, toStr: String, hasOwn: Object.hasOwn};
api.global = api;
vm.runInNewContext(section('function TextEncoder()', 'function TextDecoder(') +
    section('function URLSearchParams(init)', 'var URL_RE ='), api);
const encoder = new api.TextEncoder();
for (const value of ['', 'abc', 'café', '日本語', '🍎a', '\ud800a\udfff']) {
    for (let size = 0; size <= 16; ++size) {
        const actual = new Uint8Array(size).fill(0xcc);
        const reference = actual.slice();
        const result = encoder.encodeInto(value, actual);
        assert.deepEqual({...result}, new TextEncoder().encodeInto(value, reference));
        assert.deepEqual(actual, reference);
    }
}
const original = new api.URLSearchParams('q=a&q=b');
const clone = new api.URLSearchParams(original);
clone.set('q', 'new');
assert.equal(original.toString(), 'q=a&q=b');
assert.equal(original.has('q','new'), false);
original.delete('q','b');
assert.equal(original.toString(), 'q=a');
