#ifndef GLASSNX_ADDRESS_H
#define GLASSNX_ADDRESS_H
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>
/* Explicit ? search avoids sending mistyped or private URLs to a search engine. */
static inline bool glassnx_address_url(const char *input, char *out, size_t cap)
{
    static const char search[] = "https://lite.duckduckgo.com/lite/?q=";
    static const char hex[] = "0123456789ABCDEF";
    if (!out || !cap) return false;
    out[0] = 0;
    if (!input) return false;
    while (*input == ' ') ++input;
    size_t len = strlen(input);
    while (len && input[len-1] == ' ') --len;
    if (!len) return false;
    for (size_t i = 0; i < len; ++i)
        if ((unsigned char)input[i] < 32 || (unsigned char)input[i] == 127) return false;
    if (*input == '?') {
        ++input; --len;
        while (len && *input == ' ') { ++input; --len; }
        if (!len || cap < sizeof(search)) return false;
        size_t pos = sizeof(search)-1;
        memcpy(out, search, pos);
        for (size_t i = 0; i < len; ++i) {
            unsigned char c = (unsigned char)input[i];
            bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
            if (cap - pos <= (plain ? 1u : 3u)) { out[0] = 0; return false; }
            if (plain) out[pos++] = (char)c;
            else { out[pos++] = '%'; out[pos++] = hex[c >> 4]; out[pos++] = hex[c & 15]; }
        }
        out[pos] = 0;
        return true;
    }
    bool explicit_https = len >= 8 && strncasecmp(input, "https://", 8) == 0;
    if (!explicit_https && strstr(input, "://")) return false;
    size_t start = explicit_https ? 8 : 0;
    size_t end = start;
    while (end < len && input[end] != '/' && input[end] != '?' && input[end] != '#') ++end;
    if (end == start) return false;
    for (size_t i = start; i < len; ++i)
        if (input[i] == ' ' || input[i] == '\\' || (i < end && input[i] == '@')) return false;
    /* A bare authority may contain a numeric port or bracketed IPv6. */
    size_t colon = start;
    if (input[start] == '[') {
        while (colon < end && input[colon] != ']') ++colon;
        if (colon == end || colon == start+1) return false;
        ++colon;
    } else {
        while (colon < end && input[colon] != ':') ++colon;
    }
    if (colon < end) {
        if (colon == start || input[colon++] != ':' || colon == end) return false;
        for (; colon < end; ++colon) if (input[colon] < '0' || input[colon] > '9') return false;
    }
    /* Bound the complete URL to the keyboard/launcher contract. */
    if (len-start >= 492 || cap < 9 || len-start > cap-9) return false;
    memcpy(out, "https://", 8);
    memcpy(out+8, input+start, len-start);
    out[8+len-start] = 0;
    return true;
}
#endif
