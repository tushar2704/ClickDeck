#pragma once

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace clickdeck::kernellite {

inline constexpr size_t kMaxEnvVars = 24;
inline constexpr size_t kMaxArgs = 12;

struct EnvVar {
    char key[20];
    char val[64];
    bool used;
};

class EnvTable {
public:
    EnvTable() {
        set("PATH", "/bin:/apps");
        set("HOME", "/");
        set("?", "0");
    }

    bool set(const char* key, const char* val) {
        if (!key || !key[0]) return false;
        for (auto& e : vars_) {
            if (e.used && strcmp(e.key, key) == 0) {
                strncpy(e.val, val ? val : "", sizeof(e.val) - 1);
                e.val[sizeof(e.val) - 1] = '\0';
                return true;
            }
        }
        for (auto& e : vars_) {
            if (!e.used) {
                e.used = true;
                strncpy(e.key, key, sizeof(e.key) - 1);
                e.key[sizeof(e.key) - 1] = '\0';
                strncpy(e.val, val ? val : "", sizeof(e.val) - 1);
                e.val[sizeof(e.val) - 1] = '\0';
                return true;
            }
        }
        return false;
    }

    const char* get(const char* key) const {
        if (!key) return "";
        for (const auto& e : vars_) {
            if (e.used && strcmp(e.key, key) == 0) return e.val;
        }
        return "";
    }

    bool unset(const char* key) {
        if (!key) return false;
        for (auto& e : vars_) {
            if (e.used && strcmp(e.key, key) == 0) {
                e.used = false;
                return true;
            }
        }
        return false;
    }

    template <typename Fn>
    void forEach(Fn&& fn) const {
        for (const auto& e : vars_) {
            if (e.used) fn(e.key, e.val);
        }
    }

private:
    EnvVar vars_[kMaxEnvVars]{};
};

// Expands $VAR and ${VAR} references into out.
inline void expandEnvVars(const char* in, const EnvTable& env, char* out, size_t outCap) {
    if (!in || !out || outCap == 0) return;
    size_t j = 0;
    for (size_t i = 0; in[i] && j + 1 < outCap;) {
        if (in[i] == '$') {
            ++i;
            char kbuf[24]{};
            size_t kl = 0;
            if (in[i] == '{') {
                ++i;
                while (in[i] && in[i] != '}' && kl + 1 < sizeof(kbuf)) kbuf[kl++] = in[i++];
                if (in[i] == '}') ++i;
            } else if (in[i] == '?') {
                kbuf[kl++] = '?';
                ++i;
            } else {
                while (in[i] && (isalnum(static_cast<unsigned char>(in[i])) || in[i] == '_') && kl + 1 < sizeof(kbuf)) {
                    kbuf[kl++] = in[i++];
                }
            }
            kbuf[kl] = '\0';
            const char* v = kl > 0 ? env.get(kbuf) : "$";
            for (size_t k = 0; v[k] && j + 1 < outCap; ++k) out[j++] = v[k];
        } else {
            out[j++] = in[i++];
        }
    }
    out[j] = '\0';
}

// Tokenizes a command line respecting single & double quotes. Modifies `buf` in place.
inline size_t tokenizeArgs(char* buf, char* argv[], size_t maxArgs) {
    if (!buf || !argv || maxArgs == 0) return 0;
    size_t argc = 0;
    char* p = buf;
    while (*p && argc < maxArgs) {
        while (*p && isspace(static_cast<unsigned char>(*p))) ++p;
        if (!*p || *p == '#') break;
        char quote = 0;
        if (*p == '"' || *p == '\'') quote = *p++;
        argv[argc++] = p;
        char* dst = p;
        while (*p) {
            if (quote) {
                if (*p == quote) { ++p; break; }
                *dst++ = *p++;
            } else {
                if (isspace(static_cast<unsigned char>(*p))) { ++p; break; }
                *dst++ = *p++;
            }
        }
        *dst = '\0';
    }
    return argc;
}

// Canonicalizes relative/absolute VFS paths (resolves `.` and `..`).
inline bool canonicalizePath(const char* cwd, const char* input, char* out, size_t outCap) {
    if (!input || !out || outCap < 2) return false;
    char combined[192]{};
    if (input[0] == '/') {
        snprintf(combined, sizeof(combined), "%s", input);
    } else {
        snprintf(combined, sizeof(combined), "%s/%s", (cwd && cwd[0]) ? cwd : "/", input);
    }

    const char* segs[16]{};
    size_t depth = 0;
    char* p = combined;
    while (*p) {
        while (*p == '/') ++p;
        if (!*p) break;
        char* seg = p;
        while (*p && *p != '/') ++p;
        if (*p == '/') *p++ = '\0';
        if (strcmp(seg, ".") == 0) continue;
        if (strcmp(seg, "..") == 0) {
            if (depth > 0) --depth;
        } else if (depth < 16) {
            segs[depth++] = seg;
        }
    }

    if (depth == 0) {
        snprintf(out, outCap, "/");
        return true;
    }
    size_t pos = 0;
    for (size_t i = 0; i < depth; ++i) {
        int n = snprintf(out + pos, outCap - pos, "/%s", segs[i]);
        if (n < 0 || pos + static_cast<size_t>(n) >= outCap) return false;
        pos += static_cast<size_t>(n);
    }
    return true;
}

}  // namespace clickdeck::kernellite
