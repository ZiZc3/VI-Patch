/* VI-Patch settings page: a small web server inside the payload, so every patch in vipatch.txt (and the other
   settings files in /data/vi-patch) can be switched from a phone or PC browser at http://<PS5 IP>:8790.
   It runs on its own thread and only reads / writes the files; the payload reads vipatch.txt again every time
   GTA VI starts, so changes here apply from the next game start (the live rows stay in the VI-PATCH tab).
   Included by vipatch.c after cfg_set (uses GROUPS, CFG, cfg_set, lg, notify, VERSION). LAN only, no password. */
#include <pthread.h>
#include <arpa/inet.h>

#define WEB_PORT 8790

struct webinfo { const char *name, *cat, *hint; };
static const struct webinfo WEBINFO[] = {
    { "Unlock FPS",  "Frame rate", "60 FPS at 60 Hz, up to 120 FPS at 120 Hz (no pacing to an even 60). Use one FPS setting." },
    { "60 FPS",      "Frame rate", "Removes the 30 FPS cap; with 120 Hz each frame is paced to an even 60." },
    { "40 FPS",      "Frame rate", "Steady 40 FPS. Needs 120 Hz output (the 120 Hz switch); on a 60 Hz TV it gives 20." },
    { "120 Hz",      "Frame rate", "The payload switches the video output to 120 Hz itself (the display must support it)." },
    { "1080p",       "Picture", "Render at 1080p instead of 1440p (steadier frame rate)." },
    { "720p",        "Picture", "Render at 720p instead of 1440p (softer picture, steadiest 60 FPS)." },
    { "PS5 preset on PS5 Pro with PSSR", "Picture", "Base PS5 graphics preset on a Pro, keeps PSSR. Use one preset." },
    { "PS5 preset on PS5 Pro with TAA",  "Picture", "Base PS5 graphics preset on a Pro with TAA: the most FPS. Use one preset." },
    { "Ultrawide 21:9", "Picture", "21:9 squeezed into 16:9 for ultrawide monitors. Turns Third person FOV off." },
    { "Ultrawide 32:9", "Picture", "32:9 squeezed into 16:9 for super ultrawide monitors. Turns Third person FOV off." },
    { "No Vignette",       "Effects", "No dark corners when driving fast or aiming." },
    { "No Dark Edges",     "Effects", "Removes the darkening at the screen edges." },
    { "No depth of field", "Effects", "Turns off depth of field." },
    { "No lens flare",     "Effects", "Removes lens flares from the sun and lights." },
    { "No Motion Blur",    "Effects", "Removes motion blur completely." },
    { "No Bloom",          "Effects", "Removes the bloom glow around lights, the sun and the sky." },
    { "No Camera Shake",   "Effects", "No camera shake from shooting, explosions and fast driving." },
    { "FOV",               "Camera", "Third person field of view from fov.txt (changed live while you play)." },
    { "First person",      "Camera", "R3 + D-pad Right switches first / third person." },
    { "Freecam",           "Camera", "R3 + D-pad Left: fly the camera (settings in freecam.txt)." },
    { "Gyro aim",          "Camera", "Hold L2 and turn the controller to aim (settings in gyro.txt)." },
    { "Unlock hidden settings", "Camera", "Shows the game's hidden settings (first person FOV, head bob, ...). Needed for the VI-PATCH tab rows." },
    { "Weather fix",         "World", "Brings back rain, storms, fog and the seasons, following the story chapters." },
    { "Weather fix Classic", "World", "The first Weather fix (not tied to chapters). Use this OR Weather fix." },
    { "No criminal profile", "World", "Crimes no longer lower your criminal profile (always Professional)." },
    { "Uncensored",          "World", "Australia / New Zealand version: restores the removed items." },
    { "Gore dead bodies",        "Gore", "Shoot off heads, arms and legs of dead bodies too." },
    { "Explosion dismemberment", "Gore", "Every explosion near a person blows limbs off." },
    { "Mandy replaces Lucia", "Characters", "Lucia becomes Mandy. Use one replacement." },
    { "Vicky replaces Lucia", "Characters", "Lucia becomes Vicky (model swap, expect bugs). Use one replacement." },
    { "No clothing",          "Characters", "Hold D-pad Down and press R3 to take clothes off / put them back on." },
    { "Custom radio",     "Other", "Your own music on the Custom station (radio folder or USB:/radio)." },
    { "Skip intro logos", "Other", "Skips the Rockstar logo movie." },
    { "Close game fix",   "Other", "Fixes the hang and CE-108255-1 when closing the game." },
};
static const char *const WEBCATS[] = { "Frame rate", "Picture", "Effects", "Camera", "World", "Gore", "Characters", "Other" };
/* only one of each set: checking one unchecks the others on the page */
static const char *const WEBSETS[][4] = {
    { "Unlock FPS", "60 FPS", "40 FPS", NULL },
    { "1080p", "720p", NULL },
    { "PS5 preset on PS5 Pro with PSSR", "PS5 preset on PS5 Pro with TAA", NULL },
    { "Ultrawide 21:9", "Ultrawide 32:9", NULL },
    { "Weather fix", "Weather fix Classic", NULL },
    { "Mandy replaces Lucia", "Vicky replaces Lucia", NULL },
};
/* other settings files the page can open as text (the payload reads them as before) */
static const char *const WEBFILES[] = { "vipatch.txt", "fov.txt", "freecam.txt", "gyro.txt", "colorfilter.txt", "radiovol.txt" };

static const struct webinfo *web_info(const char *name) {
    for (size_t i = 0; i < sizeof WEBINFO / sizeof WEBINFO[0]; i++) if (!strcmp(WEBINFO[i].name, name)) return &WEBINFO[i];
    return NULL;
}
static int web_set_of(const char *name) {
    for (size_t s = 0; s < sizeof WEBSETS / sizeof WEBSETS[0]; s++)
        for (int k = 0; k < 4 && WEBSETS[s][k]; k++) if (!strcmp(WEBSETS[s][k], name)) return (int)s;
    return -1;
}

/* ---- growing output buffer */
struct wbuf { char *p; size_t n, cap; };
static void wb_add(struct wbuf *b, const char *s, size_t n) {
    if (b->n + n + 1 > b->cap) {
        size_t c = b->cap ? b->cap : 16384; while (c < b->n + n + 1) c *= 2;
        char *q = realloc(b->p, c); if (!q) return;
        b->p = q; b->cap = c;
    }
    memcpy(b->p + b->n, s, n); b->n += n; b->p[b->n] = 0;
}
static void wb_s(struct wbuf *b, const char *s) { wb_add(b, s, strlen(s)); }
static void wb_f(struct wbuf *b, const char *fmt, ...) {
    char t[1024]; va_list ap; va_start(ap, fmt); int n = vsnprintf(t, sizeof t, fmt, ap); va_end(ap);
    if (n > 0) wb_add(b, t, (size_t)n < sizeof t ? (size_t)n : sizeof t - 1);
}
static void wb_esc(struct wbuf *b, const char *s, size_t n) {   /* HTML-escaped text */
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (c == '<') wb_s(b, "&lt;"); else if (c == '>') wb_s(b, "&gt;"); else if (c == '&') wb_s(b, "&amp;");
        else if (c == '"') wb_s(b, "&quot;"); else wb_add(b, &c, 1);
    }
}

/* ---- files */
static char *web_read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "r"); if (!f) { *len = 0; return NULL; }
    size_t cap = 4096, n = 0; char *p = malloc(cap);
    for (size_t r; p && (r = fread(p + n, 1, cap - n - 1, f)) > 0; ) {
        n += r;
        if (n + 1 >= cap) { if (cap >= 4u << 20) break; char *q = realloc(p, cap * 2); if (!q) break; p = q; cap *= 2; }
    }
    fclose(f);
    if (p) p[n] = 0;
    *len = n; return p;
}
/* the values vipatch.txt has now (defaults for the names it does not list), parsed like load_config */
static void web_values(int *v, int n) {
    for (int i = 0; i < n; i++) v[i] = GROUPS[i].def;
    pthread_mutex_lock(&g_cfg_mx);
    size_t len; char *t = web_read_file(CFG, &len);
    pthread_mutex_unlock(&g_cfg_mx);
    if (!t) return;
    for (char *l = t; l && *l; ) {
        char *e = strchr(l, '\n'); if (e) *e = 0;
        char *eq = strchr(l, '=');
        if (*l != '#' && eq) {
            *eq = 0;
            char *k = l, *z = eq - 1;
            while (*k == ' ' || *k == '\t') k++;
            while (z >= k && (*z == ' ' || *z == '\t' || *z == '\r')) *z-- = 0;
            for (int i = 0; i < n; i++) if (!strcasecmp(k, GROUPS[i].name)) { v[i] = atoi(eq + 1) != 0; break; }
        }
        l = e ? e + 1 : NULL;
    }
    free(t);
}

/* ---- form decoding */
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static size_t url_decode(char *s) {              /* in place, '+' = space; returns the new length */
    char *o = s;
    for (char *p = s; *p; p++) {
        if (*p == '+') *o++ = ' ';
        else if (*p == '%' && hexv(p[1]) >= 0 && hexv(p[2]) >= 0) { *o++ = (char)(hexv(p[1]) * 16 + hexv(p[2])); p += 2; }
        else *o++ = *p;
    }
    *o = 0; return (size_t)(o - s);
}
/* value of field `key` in an urlencoded string (decoded copy, malloc'd), NULL = not there */
static char *form_get(const char *body, const char *key) {
    size_t kl = strlen(key);
    for (const char *p = body; p && *p; ) {
        const char *amp = strchr(p, '&'); size_t fl = amp ? (size_t)(amp - p) : strlen(p);
        if (fl > kl && !strncmp(p, key, kl) && p[kl] == '=') {
            char *v = malloc(fl - kl); if (!v) return NULL;
            memcpy(v, p + kl + 1, fl - kl - 1); v[fl - kl - 1] = 0; url_decode(v); return v;
        }
        if (fl == kl && !strncmp(p, key, kl)) { char *v = malloc(1); if (v) *v = 0; return v; }
        p = amp ? amp + 1 : NULL;
    }
    return NULL;
}
static const char *web_file_ok(const char *f) {   /* whitelisted file name -> itself, else NULL */
    if (!f) return NULL;
    for (size_t i = 0; i < sizeof WEBFILES / sizeof WEBFILES[0]; i++) if (!strcmp(WEBFILES[i], f)) return WEBFILES[i];
    return NULL;
}

/* ---- pages */
static const char WEB_HEAD[] =
    "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
    "<title>VI-Patch settings</title><style>"
    ":root{color-scheme:dark}body{margin:0;font:15px/1.4 system-ui,sans-serif;background:#111318;color:#e8e8ec}"
    "header{position:sticky;top:0;background:#1a1d24;padding:12px 16px;border-bottom:1px solid #2c303a;display:flex;gap:12px;align-items:center;flex-wrap:wrap;z-index:1}"
    "header h1{font-size:17px;margin:0;flex:1}a{color:#ff7ab8}main{max-width:760px;margin:0 auto;padding:8px 16px 96px}"
    "h2{font-size:13px;text-transform:uppercase;letter-spacing:.08em;color:#9aa0ad;margin:22px 0 6px}"
    "label.row{display:flex;gap:12px;align-items:flex-start;padding:10px 12px;background:#1a1d24;border:1px solid #262a33;border-radius:8px;margin:6px 0;cursor:pointer}"
    "label.row input{width:22px;height:22px;margin:1px 0 0;flex:none;accent-color:#ff4f9a}.n{font-weight:600}.h{color:#9aa0ad;font-size:13px}"
    ".bar{position:fixed;left:0;right:0;bottom:0;background:#1a1d24;border-top:1px solid #2c303a;padding:10px 16px;display:flex;gap:10px;justify-content:center}"
    "button{font:inherit;font-weight:600;padding:10px 22px;border-radius:8px;border:0;background:#ff4f9a;color:#fff;cursor:pointer}"
    "button.alt{background:#2c303a}.msg{background:#1f3a2a;border:1px solid #2f6b46;padding:10px 12px;border-radius:8px;margin:12px 0}"
    ".err{background:#3a1f24;border-color:#6b2f3a}textarea{width:100%;box-sizing:border-box;min-height:60vh;background:#0b0c10;color:#e8e8ec;"
    "border:1px solid #2c303a;border-radius:8px;padding:10px;font:13px/1.4 ui-monospace,monospace}pre{white-space:pre-wrap;font:12px/1.4 ui-monospace,monospace}"
    "</style></head><body>";

static void web_header(struct wbuf *b) {
    wb_s(b, WEB_HEAD);
    wb_s(b, "<header><h1>VI-Patch " VERSION " settings</h1><a href=\"/\">Patches</a>");
    wb_s(b, "<a href=\"/files\">Files</a><a href=\"/log\">Log</a></header><main>");
}

static void page_main(struct wbuf *b, int saved, int changed) {
    int n = (int)(sizeof GROUPS / sizeof GROUPS[0]), v[64];
    if (n > 64) n = 64;
    web_values(v, n);
    web_header(b);
    if (saved) wb_f(b, "<div class=\"msg\">Saved (%d change%s). They apply the next time GTA VI starts.</div>", changed, changed == 1 ? "" : "s");
    wb_s(b, "<p class=\"h\">On = 1, off = 0 in <code>/data/vi-patch/vipatch.txt</code>. The payload reads it every time GTA VI starts; "
            "the live rows stay in the game's VI-PATCH tab.</p><form method=\"post\" action=\"/save\"><input type=\"hidden\" name=\"all\" value=\"1\">");
    int shown[64] = { 0 };
    for (size_t c = 0; c <= sizeof WEBCATS / sizeof WEBCATS[0]; c++) {
        const char *cat = c < sizeof WEBCATS / sizeof WEBCATS[0] ? WEBCATS[c] : NULL;   /* last pass: names the table does not know */
        int head = 0;
        for (int i = 0; i < n; i++) {
            const struct webinfo *w = web_info(GROUPS[i].name);
            if (shown[i] || (cat ? !w || strcmp(w->cat, cat) : 0)) continue;
            if (!head) { wb_s(b, "<h2>"); wb_s(b, cat ? cat : "More"); wb_s(b, "</h2>"); head = 1; }
            shown[i] = 1;
            int set = web_set_of(GROUPS[i].name);
            wb_f(b, "<label class=\"row\"><input type=\"checkbox\" name=\"g%d\" value=\"1\"%s", i, v[i] ? " checked" : "");
            if (set >= 0) wb_f(b, " data-set=\"%d\"", set);
            wb_s(b, "><span><span class=\"n\">"); wb_esc(b, GROUPS[i].name, strlen(GROUPS[i].name)); wb_s(b, "</span>");
            if (GROUPS[i].def) wb_s(b, " <span class=\"h\">(on by default)</span>");
            if (w) { wb_s(b, "<br><span class=\"h\">"); wb_esc(b, w->hint, strlen(w->hint)); wb_s(b, "</span>"); }
            wb_s(b, "</span></label>");
        }
    }
    wb_s(b, "<div class=\"bar\"><button type=\"submit\">Save</button><button type=\"button\" class=\"alt\" onclick=\"location.reload()\">Reload</button></div></form>"
            "<script>document.querySelectorAll('input[data-set]').forEach(function(c){c.addEventListener('change',function(){"
            "if(!c.checked)return;document.querySelectorAll('input[data-set=\"'+c.dataset.set+'\"]').forEach(function(o){if(o!==c)o.checked=false;});});});</script>"
            "</main></body></html>");
}

static void page_files(struct wbuf *b) {
    web_header(b);
    wb_s(b, "<h2>Settings files</h2><p class=\"h\">The text files in <code>/data/vi-patch</code> the payload reads. "
            "fov.txt is followed live; the others are read when the game (or the payload) starts.</p>");
    for (size_t i = 0; i < sizeof WEBFILES / sizeof WEBFILES[0]; i++)
        wb_f(b, "<label class=\"row\"><a class=\"n\" href=\"/edit?f=%s\">%s</a></label>", WEBFILES[i], WEBFILES[i]);
    wb_s(b, "</main></body></html>");
}

static void page_edit(struct wbuf *b, const char *f, int saved, int err) {
    char path[128]; snprintf(path, sizeof path, DIR_ "/%s", f);
    pthread_mutex_lock(&g_cfg_mx);
    size_t len; char *t = web_read_file(path, &len);
    pthread_mutex_unlock(&g_cfg_mx);
    web_header(b);
    wb_f(b, "<h2>%s</h2>", f);
    if (saved) wb_s(b, "<div class=\"msg\">Saved.</div>");
    if (err) wb_s(b, "<div class=\"msg err\">Could not write the file.</div>");
    if (!t) wb_s(b, "<p class=\"h\">The file does not exist yet (the payload makes it with defaults when it needs it). Saving here creates it.</p>");
    wb_f(b, "<form method=\"post\" action=\"/edit?f=%s\"><textarea name=\"text\" spellcheck=\"false\">", f);
    if (t) wb_esc(b, t, len);
    wb_s(b, "</textarea><div class=\"bar\"><button type=\"submit\">Save</button><a href=\"/files\"><button type=\"button\" class=\"alt\">Back</button></a></div></form></main></body></html>");
    free(t);
}

static void page_log(struct wbuf *b) {
    size_t len; char *t = web_read_file(DIR_ "/payload.log", &len);
    web_header(b);
    wb_s(b, "<h2>payload.log</h2><pre>");
    if (t) wb_esc(b, len > 200000 ? t + len - 200000 : t, len > 200000 ? 200000 : len); else wb_s(b, "(no log yet)");
    wb_s(b, "</pre></main></body></html>");
    free(t);
}

/* ---- HTTP */
static void web_send(int s, const char *p, size_t n) {
    while (n) { ssize_t w = send(s, p, n, MSG_NOSIGNAL); if (w <= 0) return; p += w; n -= (size_t)w; }
}
static void web_reply(int s, const char *status, const char *type, const struct wbuf *b) {
    char h[256];
    int hn = snprintf(h, sizeof h, "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
                      status, type, b ? b->n : 0);
    web_send(s, h, (size_t)hn);
    if (b && b->n) web_send(s, b->p, b->n);
}
static void web_redirect(int s, const char *to) {
    char h[384];
    int hn = snprintf(h, sizeof h, "HTTP/1.1 303 See Other\r\nLocation: %s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", to);
    web_send(s, h, (size_t)hn);
}

static void web_save_patches(int s, const char *body) {
    int n = (int)(sizeof GROUPS / sizeof GROUPS[0]), v[64], changed = 0;
    if (n > 64) n = 64;
    char *all = form_get(body, "all");
    if (!all) { web_redirect(s, "/"); return; }   /* not our form */
    free(all);
    web_values(v, n);
    for (int i = 0; i < n; i++) {
        char key[8]; snprintf(key, sizeof key, "g%d", i);
        char *x = form_get(body, key); int want = x != NULL; free(x);
        if (want == v[i]) continue;
        if (cfg_set(GROUPS[i].name, want)) { lg("Settings page: vipatch.txt NOT written (%s)", GROUPS[i].name); continue; }
        lg("Settings page: %s=%d (next start)", GROUPS[i].name, want); changed++;
    }
    char to[32]; snprintf(to, sizeof to, "/?saved=%d", changed);
    web_redirect(s, to);
}

static void web_save_file(int s, const char *f, const char *body) {
    char *t = form_get(body, "text");
    if (!t) { char to[64]; snprintf(to, sizeof to, "/edit?f=%s", f); web_redirect(s, to); return; }
    char *o = t; for (char *p = t; *p; p++) if (*p != '\r') *o++ = *p;   /* browsers send CRLF; the files use LF */
    *o = 0;
    size_t n = strlen(t);
    if (n && t[n - 1] != '\n') { char *q = realloc(t, n + 2); if (q) { t = q; t[n++] = '\n'; t[n] = 0; } }
    char path[128], tmp[136]; snprintf(path, sizeof path, DIR_ "/%s", f); snprintf(tmp, sizeof tmp, "%s.tmp", path);
    pthread_mutex_lock(&g_cfg_mx);
    FILE *w = fopen(tmp, "w"); int err = !w;
    if (w) { err = fwrite(t, 1, n, w) != n; err |= fclose(w) != 0; if (!err) err = rename(tmp, path) != 0; }
    pthread_mutex_unlock(&g_cfg_mx);
    free(t);
    lg("Settings page: %s %s", f, err ? "NOT written" : "saved");
    char to[80]; snprintf(to, sizeof to, "/edit?f=%s&%s=1", f, err ? "err" : "saved");
    web_redirect(s, to);
}

static void web_handle(int s) {
    static char req[131072];                       /* one request at a time (the server thread is the only user) */
    size_t n = 0; char *hend = NULL;
    while (n < sizeof req - 1) {
        ssize_t r = recv(s, req + n, sizeof req - 1 - n, 0);
        if (r <= 0) return;
        n += (size_t)r; req[n] = 0;
        if ((hend = strstr(req, "\r\n\r\n"))) break;
    }
    if (!hend) return;
    size_t hlen = (size_t)(hend + 4 - req), clen = 0;
    for (char *p = req; p < hend; p++)
        if ((p == req || p[-1] == '\n') && nocase_n(p, "Content-Length:", 15)) clen = strtoul(p + 15, NULL, 10);
    if (clen > sizeof req - 1 - hlen) clen = sizeof req - 1 - hlen;
    while (n < hlen + clen) { ssize_t r = recv(s, req + n, hlen + clen - n, 0); if (r <= 0) break; n += (size_t)r; }
    req[n < hlen + clen ? n : hlen + clen] = 0;
    char *body = req + hlen;

    char method[8] = { 0 }, target[512] = { 0 };
    if (sscanf(req, "%7s %511s", method, target) != 2) return;
    char *query = strchr(target, '?'); if (query) *query++ = 0; else query = "";
    int post = !strcmp(method, "POST");

    struct wbuf b = { 0 };
    if (!strcmp(target, "/") && !post) {
        char *sv = form_get(query, "saved");
        page_main(&b, sv != NULL, sv ? atoi(sv) : 0); free(sv);
        web_reply(s, "200 OK", "text/html; charset=utf-8", &b);
    } else if (!strcmp(target, "/save") && post) {
        web_save_patches(s, body);
    } else if (!strcmp(target, "/files") && !post) {
        page_files(&b); web_reply(s, "200 OK", "text/html; charset=utf-8", &b);
    } else if (!strcmp(target, "/edit")) {
        char *fq = form_get(query, "f"); const char *f = web_file_ok(fq);
        if (!f) web_redirect(s, "/files");
        else if (post) web_save_file(s, f, body);
        else {
            char *sv = form_get(query, "saved"), *er = form_get(query, "err");
            page_edit(&b, f, sv != NULL, er != NULL); free(sv); free(er);
            web_reply(s, "200 OK", "text/html; charset=utf-8", &b);
        }
        free(fq);
    } else if (!strcmp(target, "/log") && !post) {
        page_log(&b); web_reply(s, "200 OK", "text/html; charset=utf-8", &b);
    } else {
        wb_s(&b, "not found"); web_reply(s, "404 Not Found", "text/plain", &b);
    }
    free(b.p);
}

static int web_local_ip(char out[INET_ADDRSTRLEN]) {   /* the address the PS5 uses on the LAN (connect on UDP sends nothing) */
    int u = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a, me; socklen_t ml = sizeof me;
    if (u < 0) return -1;
    memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(53); a.sin_addr.s_addr = htonl(0x01010101);
    int r = connect(u, (struct sockaddr *)&a, sizeof a) || getsockname(u, (struct sockaddr *)&me, &ml) || !me.sin_addr.s_addr;
    close(u);
    return r || !inet_ntop(AF_INET, &me.sin_addr, out, INET_ADDRSTRLEN) ? -1 : 0;
}

static void *web_main(void *arg) {
    (void)arg;
    int s = socket(AF_INET, SOCK_STREAM, 0), one = 1;
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(WEB_PORT); a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (s < 0) { lg("Settings page: no socket"); return NULL; }
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    if (bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 8)) { lg("Settings page: port %d is busy (another payload?)", WEB_PORT); close(s); return NULL; }
    char ip[INET_ADDRSTRLEN];
    if (web_local_ip(ip)) strcpy(ip, "<PS5 IP>");
    lg("Settings page: http://%s:%d", ip, WEB_PORT);
    notify("settings page at http://%s:%d", ip, WEB_PORT);
    for (;;) {
        int c = accept(s, NULL, NULL);
        if (c < 0) { usleep(100000); continue; }
        struct timeval tv = { 5, 0 };
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
        setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
        web_handle(c);
        close(c);
    }
    return NULL;
}
static void web_start(void) {
    pthread_t t; pthread_attr_t at;
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&t, &at, web_main, NULL)) lg("Settings page: thread not started");
    pthread_attr_destroy(&at);
}
