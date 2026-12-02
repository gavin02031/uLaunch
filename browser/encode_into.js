// NetSurf QuickJS runtime extension, GPL-2.0-only.
TextEncoder.prototype.encodeInto = function (source, dest) {
    if (!(dest instanceof Uint8Array)) throw new TypeError('Expected a Uint8Array');
    source = String(source);
    var read = 0, written = 0;
    while (read < source.length) {
        var cp = source.codePointAt(read);
        if (cp >= 0xd800 && cp <= 0xdfff) cp = 0xfffd;
        var length = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
        if (length > dest.length - written) break;
        if (length === 1) dest[written] = cp;
        else {
            var bits = cp;
            for (var i = length - 1; i > 0; --i) {
                dest[written + i] = 0x80 | (bits & 63);
                bits >>>= 6;
            }
            dest[written] = (length === 2 ? 0xc0 : length === 3 ? 0xe0 : 0xf0) | bits;
        }
        written += length;
        read += cp >= 0x10000 ? 2 : 1;
    }
    return {read: read, written: written};
};
