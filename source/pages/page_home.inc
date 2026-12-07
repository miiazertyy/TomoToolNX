// page_home.inc — TomoToolNX: Home, the island's first place. Included by
// page_editor.inc inside namespace S2 (it uses the editor's pieces: GoPage,
// SaveNow, FigureTile, IconPill, ActivityCard, the sidebar's width).

// ── Home ─────────────────────────────────────────────────────────────────────
// Home is made of cards you choose, order and size (Customize, or Y): the
// island's banner, the figures, quick actions, the island map, a Mii of the
// day, backups, Phone & PC and the activity log. A half-width card sits beside
// the next half-width one; alone, it takes the whole row. config.ini keeps the
// choice (home_layout: the cards in order, "-" in front of a hidden one, ":h"
// or ":f" its width).
enum HomeW : int { HwHero, HwStats, HwActions, HwMap, HwSpot, HwBackups, HwPhone, HwActivity, HwCount };
struct HomeWDef { const char* id; const char* key; UiIcons::Id icon; bool canHalf, canFull; int hHalf, hFull; };
static const HomeWDef kHomeW[HwCount] = {
    { "hero",      "home.w.hero",      UiIcons::Id::Home,    false, true,   0, 176 },
    { "stats",     "home.w.stats",     UiIcons::Id::Grid,    false, true,   0, 116 },
    { "actions",   "home.w.actions",   UiIcons::Id::Sparkle, false, true,   0,  92 },
    { "map",       "home.w.map",       UiIcons::Id::Map,     true,  true, 272, 330 },
    { "spotlight", "home.w.spotlight", UiIcons::Id::Users,   true,  true, 272, 210 },
    { "backups",   "home.w.backups",   UiIcons::Id::Clock,   true,  true, 226, 176 },
    { "phone",     "home.w.phone",     UiIcons::Id::Phone,   true,  true, 226, 176 },
    { "activity",  "home.w.activity",  UiIcons::Id::List,    true,  true, 226, 200 },
};
struct HomeSlot { int w; bool on, half; };
static std::vector<HomeSlot> sHomeSlots;
static bool sHomeCustom = false;           // the Customize sheet is open

static std::vector<HomeSlot> HomeDefaultSlots() {
    return { { HwHero, true, false }, { HwStats, true, false }, { HwMap, true, true }, { HwSpot, true, true },
             { HwBackups, true, true }, { HwPhone, true, true }, { HwActions, false, false }, { HwActivity, false, true } };
}
static void HomeLoadSlots() {
    static bool sDone = false;
    if (sDone) return;
    sDone = true;
    std::vector<HomeSlot> v;
    bool seen[HwCount] = {};
    const std::string& s = gHomeLayout;
    size_t p = 0;
    while (p < s.size()) {
        size_t e = s.find(',', p);
        if (e == std::string::npos) e = s.size();
        std::string t = s.substr(p, e - p);
        p = e + 1;
        bool on = true, half = false, sized = false;
        if (!t.empty() && t[0] == '-') { on = false; t.erase(0, 1); }
        const size_t c = t.find(':');
        if (c != std::string::npos) { sized = true; half = t.compare(c + 1, std::string::npos, "f") != 0; t.resize(c); }
        for (int i = 0; i < HwCount; i++) {
            if (t != kHomeW[i].id || seen[i]) continue;
            seen[i] = true;
            const HomeWDef& d = kHomeW[i];
            if (!sized) half = d.canHalf;
            if (!d.canHalf) half = false;
            if (!d.canFull) half = true;
            v.push_back({ i, on, half });
        }
    }
    if (v.empty()) { sHomeSlots = HomeDefaultSlots(); return; }
    // cards that came after the layout was saved: at the end, hidden
    for (const HomeSlot& d : HomeDefaultSlots()) if (!seen[d.w]) v.push_back({ d.w, false, d.half });
    sHomeSlots = v;
}
static void HomeSaveSlots() {
    std::string s;
    for (const HomeSlot& h : sHomeSlots) {
        if (!s.empty()) s += ',';
        if (!h.on) s += '-';
        s += kHomeW[h.w].id;
        if (kHomeW[h.w].canHalf && kHomeW[h.w].canFull) s += h.half ? ":h" : ":f";
    }
    gHomeLayout = s;
    SaveConfig();
}

// Further on: the Miis place's pictures, the island as a postcard.
static int MiiFace(int slot);
static SDL_Color MiiHairColor(int slot);
static SDL_Texture* MiiPicture(int slot);
static uint32_t MiiAvatarSeed(int slot, const std::string& name);
static void EnsureMiiSav();
static void MiiSelect(int i);
static Ui::Id MiiRowId(int slot);
static void MiiOpenOverview();
static SDL_Texture* MapPostcard(int* objects);

// Good morning / afternoon / evening / night, by the clock.
static const char* GreetKey() {
    const time_t t = time(nullptr);
    struct tm lt;
    const int h = localtime_r(&t, &lt) ? lt.tm_hour : 12;
    return h >= 5 && h < 12 ? "home.greet.morning" : h >= 12 && h < 18 ? "home.greet.day" : h >= 18 && h < 22 ? "home.greet.evening" : "home.greet.night";
}

// A card that is a button as a whole (the island's banner, the map): the
// highlight is a ring around it.
static void CardNode(Ui::Id id, SDL_Rect r, const std::string& hint, std::function<void()> press, uint16_t flags = 0) {
    Focus::Node n;
    n.id = id; n.r = { r.x - 5, r.y - 5, r.w + 10, r.h + 10 }; n.radius = 25;
    n.flags = (uint16_t)(flags | Focus::Ring);
    n.hint = hint; n.press = std::move(press);
    Focus::Add(std::move(n));
}

// A soft round light: a white radial fade made once (smooth, no rings),
// tinted and laid on at `alpha`.
static SDL_Texture* GlowTexture() {
    static SDL_Texture* sTex = nullptr;
    static bool sTried = false;
    if (sTex || sTried) return sTex;
    sTried = true;
    constexpr int N = 128;
    std::vector<uint32_t> px((size_t)N * N);
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            const float dx = (x + 0.5f) / N * 2.f - 1.f, dy = (y + 0.5f) / N * 2.f - 1.f;
            float a = std::max(0.f, 1.f - sqrtf(dx * dx + dy * dy));
            a = a * a * (3.f - 2.f * a);
            px[(size_t)y * N + x] = ((uint32_t)lroundf(a * 255.f) << 24) | 0x00FFFFFFu;
        }
    sTex = SDL_CreateTexture(gRen, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, N, N);
    if (sTex) {
        SDL_UpdateTexture(sTex, nullptr, px.data(), N * 4);
        SDL_SetTextureBlendMode(sTex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(sTex, SDL_ScaleModeLinear);
    }
    return sTex;
}
static void SoftGlow(float cx, float cy, float r, SDL_Color c, int alpha) {
    SDL_Texture* t = GlowTexture();
    if (!t) { FillDisc(cx, cy, r * 0.6f, Alpha(c, alpha / 3)); return; }
    SDL_SetTextureColorMod(t, c.r, c.g, c.b);
    DrawTexture(t, nullptr, SDL_Rect{ (int)lroundf(cx - r), (int)lroundf(cy - r), (int)lroundf(2.f * r), (int)lroundf(2.f * r) },
                (uint8_t)std::max(0, std::min(255, alpha)));
}

// The sun or the moon, as the clock says.
static void SkyIcon(float cx, float cy, float r, bool night) {
    if (night) {
        FillDisc(cx, cy, r, SDL_Color{ 250, 226, 140, 255 });
        FillDisc(cx + r * 0.45f, cy - r * 0.35f, r * 0.85f, Mix(gTheme.bg, gTheme.panel, 0.87f));
        return;
    }
    const float t = (float)Motion::Now() * 0.4f;
    for (int k = 0; k < 8; k++) {
        const float a = t + k * 0.785398f;
        FillCapsule(cx + cosf(a) * r * 1.35f, cy + sinf(a) * r * 1.35f, cx + cosf(a) * r * 1.7f, cy + sinf(a) * r * 1.7f, 2.2f,
                    SDL_Color{ 255, 196, 70, 230 });
    }
    FillDisc(cx, cy, r, SDL_Color{ 255, 206, 84, 255 });
    FillDisc(cx - r * 0.3f, cy - r * 0.3f, r * 0.35f, SDL_Color{ 255, 236, 170, 200 });
}

// The island's banner: you, your island's name big, who plays it, the saved
// state, and the time.
static void HomeHero(SDL_Rect r) {
    const std::string island = IslandName(), player = PlayerName(), user = UserName();
    const bool unsaved = HasUnsavedChanges();
    const Ui::Id id = Ui::HashStr("home.hero");
    CardNode(id, r, Tx("home.hero.open"), []() { GoPage(OnSwitchMode::Player); });
    W::BeginPress(id, r);
    W::Card(r);
    const SDL_Color cardC = Mix(gTheme.bg, gTheme.panel, 0.87f);
    const double now = Motion::Now();
    // a soft light of the theme's colours across it
    {
        SDL_Rect outer{};
        const bool oc = SDL_RenderIsClipEnabled(gRen) == SDL_TRUE;
        if (oc) SDL_RenderGetClipRect(gRen, &outer);
        SDL_Rect c = XformRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2);
        if (!oc || SDL_IntersectRect(&c, &outer, &c)) {
            SDL_RenderSetClipRect(gRen, &c);
            const float d = Motion::Reduced() ? 0.f : sinf((float)now * 0.35f);
            SoftGlow(r.x + r.w * 0.78f + d * 30.f, (float)r.y - 10.f, r.h * 1.3f, gTheme.gold, 46);
            SoftGlow(r.x + r.w * 0.48f - d * 24.f, (float)(r.y + r.h) + 30.f, r.h * 1.1f, gTheme.accent, 38);
            SoftGlow(r.x + r.w * 0.96f, (float)(r.y + r.h) - 6.f, r.h * 0.7f, gTheme.gold, 34);
            SDL_RenderSetClipRect(gRen, oc ? &outer : nullptr);
        }
    }
    // you, in a frame of the accent
    SDL_Texture* tex = (gUserSel >= 0 && gUserSel < (int)gAvatarTextures.size()) ? gAvatarTextures[gUserSel] : nullptr;
    const int av = std::min(124, r.h - 44), ax = r.x + 26, ay = r.y + (r.h - av) / 2;
    FillRectRounded(ax - 7, ay - 7, av + 14, av + 14, 36, Alpha(gTheme.gold, 34));
    if (tex) {
        DrawTexture(tex, nullptr, SDL_Rect{ ax, ay, av, av });
        MaskCorners(ax, ay, av, av, 30, Mix(cardC, gTheme.gold, 0.12f));
    } else {
        W::IconTile(ax, ay, av, UiIcons::Id::Home, gTheme.gold);
    }
    StrokeRectRounded((float)ax - 4.f, (float)ay - 4.f, (float)av + 8.f, (float)av + 8.f, 34.f, 3.f, Alpha(gTheme.gold, 200));
    // the time, and the day, on the right
    const time_t t = time(nullptr);
    struct tm lt;
    const bool haveTime = localtime_r(&t, &lt) != nullptr;
    int clockW = 0;
    if (haveTime && r.w > 640) {
        char hm[16];
        snprintf(hm, sizeof hm, "%02d:%02d", lt.tm_hour, lt.tm_min);
        // {month}, {month_lc} (its first letter small, for "26 novembre"),
        // {mm} (its number), {d}
        const std::string mon = Tx(("cal.mon." + std::to_string(lt.tm_mon + 1)).c_str());
        std::string monLc = mon;
        if (!monLc.empty() && monLc[0] >= 'A' && monLc[0] <= 'Z') monLc[0] = (char)(monLc[0] - 'A' + 'a');
        char mm[16];
        snprintf(mm, sizeof mm, "%02d", lt.tm_mon + 1);
        std::string date = TokenFill(Tx("home.date"), "{month_lc}", monLc);
        date = TokenFill(TokenFill(TokenFill(date, "{month}", mon), "{mm}", mm), "{d}", std::to_string(lt.tm_mday));
        clockW = std::max(TextW(hm, Font::Xl) + 44, TextW(date, Font::Body)) + 8;
        const int rx = r.x + r.w - 28;
        DrawTextR(hm, rx, r.y + r.h / 2 - 14, gTheme.text, Font::Xl);
        DrawTextR(date, rx, r.y + r.h / 2 + 24, gTheme.dim, Font::Body);
        const bool night = lt.tm_hour >= 19 || lt.tm_hour < 6;
        SkyIcon((float)(rx - TextW(hm, Font::Xl) - 24), (float)(r.y + r.h / 2 - 14), 9.f, night);
    }
    // the words
    const int tx = ax + av + 28, tw = r.x + r.w - 28 - clockW - 24 - tx;
    std::string greet = Tx(GreetKey());
    if (!player.empty()) {
        greet = TokenFill(Tx("home.greet.who"), "{greet}", greet);
        greet = TokenFill(greet, "{name}", player);
    }
    W::Eyebrow(tx, ay + 4, greet, gTheme.faint);
    W::Marquee(Ui::HashStr("home.island"), island.empty() ? Tx("common.noname") : island, tx, ay + 20, tw, gTheme.text, Font::Xl, Focus::Is(id));
    int px = tx;
    const int py = ay + av - 38;
    if (!player.empty()) px += IconPill(px, py, Art::Id::IcoPlayer, player) + 10;
    if (!user.empty() && px + 120 < tx + tw) px += IconPill(px, py, Art::Id::IcoFace, user) + 10;
    const std::string st = Tx(unsaved ? "status.unsaved" : "home.saved");
    W::Pill(px, py + 4, st, unsaved ? Ui::Tone::Warn : Ui::Tone::Good, true);
    if (gUpdateCheck && Updater::GetState() == Updater::State::UpdateAvailable) {
        const std::string up = TokenFill(Tx("home.update"), "{v}", Updater::GetLatestVersion());
        const int ew = TextW(UpperUtf8(greet), Font::Xs);
        W::Pill(std::min(tx + ew + 16, tx + tw - W::PillW(up, true)), ay - 2, up, Ui::Tone::Second, true);
    }
    W::EndPress();
}

// The figures: Miis, textures, backups; each opens its place.
static void HomeStats(SDL_Rect r) {
    const int gap = 18, w = (r.w - 2 * gap) / 3;
    const SDL_Rect r0{ r.x, r.y, w, r.h }, r1{ r.x + w + gap, r.y, w, r.h }, r2{ r.x + 2 * (w + gap), r.y, r.w - 2 * (w + gap), r.h };
    FigureTile(Ui::HashStr("home.miis"), r0, Art::Id::ArtMii, UiIcons::Id::Users, (int)gMiis.size(), "", Tx("home.stat.miis"),
               []() { GoPage(OnSwitchMode::MiiStats); }, Focus::Default);
    FigureTile(Ui::HashStr("home.tex"), r1, Art::Id::ArtAtelier, UiIcons::Id::Image, (int)gEntries.size(), "", Tx("home.stat.textures"),
               []() { GoPage(OnSwitchMode::UGC); });
    FigureTile(Ui::HashStr("home.bk"), r2, Art::Id::IcoBackups, UiIcons::Id::Clock, gHomeBackupCount, " / " + std::to_string(gMaxBackups),
               Tx("home.stat.backups"), []() { GoPage(OnSwitchMode::Backups); });
}

// Quick actions: what is often done from Home, one press each.
static void HomeActions(SDL_Rect r) {
    W::Card(r);
    const bool unsaved = HasUnsavedChanges();
    // Only Save is ever greyed (nothing to save, and a tap says so); the rest
    // always go somewhere. (All Miis with no Miis opens the Miis page, where
    // one can be made.)
    struct Act { const char* key; UiIcons::Id icon; W::Kind kind; bool on; std::function<void()> fn; const char* why = nullptr; };
    const Act acts[] = {
        { unsaved ? "ed.save" : "home.saved", unsaved ? UiIcons::Id::Floppy : UiIcons::Id::Check, unsaved ? W::Kind::Primary : W::Kind::Soft, unsaved,
          []() { SaveNow(); }, "save.nothing" },
        { "home.backup.now", UiIcons::Id::Clock, W::Kind::Neutral, true, []() {
              if (HasUnsavedChanges()) { Sound::Play(Sound::Voice::Info); Ui::ToastShow(Tx("home.backup.need_save"), Ui::Tone::Warn, 3.5f); return; }
              HomeRun(HOME_BACKUP);
          } },
        { "home.act.miis", UiIcons::Id::Grid, W::Kind::Neutral, true, []() { GoPage(OnSwitchMode::MiiStats); if (!gMiis.empty()) MiiOpenOverview(); } },
        { "map.explore", UiIcons::Id::Map, W::Kind::Neutral, true, []() { GoPage(OnSwitchMode::Map); sEdFocusNext = Ui::HashStr("map.canvas"); } },
        { "home.act.qr", UiIcons::Id::Phone, W::Kind::Neutral, true, []() {
              GoPage(OnSwitchMode::Phone);
              if (HttpServer::IsRunning() && HasWifi()) { sQrBig = true; Motion::Forget(Ui::HashStr("phone.qrbig")); }
          } },
    };
    const int n = (int)(sizeof acts / sizeof acts[0]), gap = 12, pad = 18;
    const int bw = (r.w - 2 * pad - (n - 1) * gap) / n, bh = 54;
    for (int i = 0; i < n; i++) {
        const SDL_Rect b{ r.x + pad + i * (bw + gap), r.y + (r.h - bh) / 2, bw, bh };
        W::Button(Ui::IdMix(Ui::HashStr("home.act"), (uint32_t)i), b, Tx(acts[i].key), acts[i].kind, acts[i].fn, acts[i].icon, acts[i].on, 0,
                  acts[i].why ? Tx(acts[i].why) : std::string());
    }
}

// The island map as a postcard: the island and everything built on it, drifting
// slowly under passing clouds. A press opens the Map.
static void HomeMap(SDL_Rect r) {
    const Ui::Id id = Ui::HashStr("home.map");
    CardNode(id, r, Tx("map.explore"), []() { GoPage(OnSwitchMode::Map); sEdFocusNext = Ui::HashStr("map.canvas"); });
    W::BeginPress(id, r);
    W::Card(r);
    const bool f = Focus::Is(id);
    const double now = Motion::Now();
    W::Eyebrow(r.x + 22, r.y + 18, Tx("home.w.map"), gTheme.faint);
    int objects = 0;
    SDL_Texture* pc = MapPostcard(&objects);
    if (objects > 0) {
        const std::string cnt = TokenFill(Tx(objects == 1 ? "home.map.obj1" : "home.map.objs"), "{n}", std::to_string(objects));
        W::Pill(r.x + r.w - 22 - W::PillW(cnt), r.y + 12, cnt, Ui::Tone::Neutral);
    }
    const SDL_Rect m{ r.x + 14, r.y + 46, r.w - 28, r.h - 60 };
    const SDL_Color cardC = Mix(gTheme.bg, gTheme.panel, 0.87f);
    if (!pc) {
        FillRectRounded(m.x, m.y, m.w, m.h, 16, Alpha(gTheme.text, 12));
        if (!Art::Icon(Art::Id::IcoMap, m.x + m.w / 2, m.y + m.h / 2 - 10, 54, gTheme.faint))
            UiIcons::Draw(UiIcons::Id::Map, m.x + m.w / 2, m.y + m.h / 2 - 10, 40, gTheme.faint);
        DrawTextC(Tx("map.loading"), m.x + m.w / 2, m.y + m.h / 2 + 36, gTheme.faint, Font::Body);
        W::EndPress();
        return;
    }
    int pw = 0, ph = 0;
    SDL_QueryTexture(pc, nullptr, nullptr, &pw, &ph);
    // Slowly drifting over the island (a little closer when highlighted).
    const float zoomTo = f ? 1.18f : 1.08f;
    static float sZoom = 1.08f;
    sZoom += (zoomTo - sZoom) * std::min(1.f, Motion::Dt() * 3.f);
    const float zoom = Motion::Reduced() ? 1.f : sZoom;
    const float aspect = (float)m.w / m.h;
    float sw = (float)pw / zoom, sh = sw / aspect;
    if (sh > ph / zoom) { sh = ph / zoom; sw = sh * aspect; }
    const float drift = Motion::Reduced() ? 0.5f : 0.5f + 0.5f * sinf((float)now * 0.09f);
    const float drift2 = Motion::Reduced() ? 0.5f : 0.5f + 0.5f * sinf((float)now * 0.07f + 1.3f);
    const SDL_Rect src{ (int)((pw - sw) * drift), (int)((ph - sh) * drift2), (int)sw, (int)sh };
    DrawTexture(pc, &src, m);
    // Clouds passing over, and their shadows on the island.
    {
        SDL_Rect outer{};
        const bool oc = SDL_RenderIsClipEnabled(gRen) == SDL_TRUE;
        if (oc) SDL_RenderGetClipRect(gRen, &outer);
        SDL_Rect c = XformRect(m.x, m.y, m.w, m.h);
        if (!oc || SDL_IntersectRect(&c, &outer, &c)) {
            SDL_RenderSetClipRect(gRen, &c);
            // a cloud: soft puffs, a flat-ish bottom, its shadow cast below right
            const SDL_Color white{ 255, 255, 255, 255 }, shade{ 10, 20, 30, 255 };
            for (int k = 0; k < 3; k++) {
                const float speed = 9.f + k * 4.f, span = m.w + 300.f;
                const float cx = m.x - 150.f + fmodf((float)now * speed + k * 233.f, span);
                const float cy = m.y + m.h * (0.24f + 0.29f * k);
                const float s = 0.8f + 0.2f * k;
                static const float kPuffs[5][3] = { { 0, 0, 17 }, { 18, -9, 22 }, { 38, -4, 19 }, { 52, 4, 14 }, { 22, 7, 17 } };
                for (const auto& p : kPuffs) SoftGlow(cx + (p[0] + 20.f) * s, cy + (p[1] + 26.f) * s, p[2] * s * 1.5f, shade, 70);
                for (const auto& p : kPuffs) SoftGlow(cx + p[0] * s, cy + p[1] * s, p[2] * s * 1.45f, white, 205);
            }
            // a soft shade along the edges
            FillGradientV(m.x, m.y, m.w, 26, SDL_Color{ 0, 0, 0, 60 }, SDL_Color{ 0, 0, 0, 0 });
            FillGradientV(m.x, m.y + m.h - 34, m.w, 34, SDL_Color{ 0, 0, 0, 0 }, SDL_Color{ 0, 0, 0, 80 });
            SDL_RenderSetClipRect(gRen, oc ? &outer : nullptr);
        }
    }
    MaskCorners(m.x, m.y, m.w, m.h, 16, cardC);
    StrokeRectRounded((float)m.x, (float)m.y, (float)m.w, (float)m.h, 16.f, 1.2f, Alpha(SDL_Color{ 255, 255, 255, 255 }, 40));
    // a compass in the corner, and the island's name
    {
        const float cx = (float)(m.x + m.w - 26), cy = (float)(m.y + 26);
        FillDisc(cx, cy, 16.f, SDL_Color{ 255, 255, 255, 200 });
        const float n1[6] = { cx, cy - 12.f, cx + 4.5f, cy, cx - 4.5f, cy };
        const float s1[6] = { cx, cy + 12.f, cx - 4.5f, cy, cx + 4.5f, cy };
        FillConvex(n1, 3, SDL_Color{ 226, 72, 72, 255 });
        FillConvex(s1, 3, SDL_Color{ 90, 96, 110, 255 });
        FillDisc(cx, cy, 2.f, SDL_Color{ 255, 255, 255, 255 });
    }
    const std::string island = IslandName();
    if (!island.empty()) {
        const int tw = std::min(m.w - 120, TextW(island, Font::Row) + 28);
        FillRectRounded(m.x + 12, m.y + m.h - 12 - 36, tw, 36, 18, SDL_Color{ 255, 255, 255, 225 });
        W::Marquee(Ui::IdMix(id, 1), island, m.x + 26, m.y + m.h - 12 - 18, tw - 28, SDL_Color{ 40, 38, 48, 255 }, Font::Row, f, W::Anchor::Middle);
    }
    if (f) {
        // what A does, on the postcard
        const std::string go = Tx("map.explore");
        const int gw = W::ButtonGlyphW("A") + TextW(go, Font::Body) + 30;
        const int gx = m.x + m.w - 12 - gw, gy = m.y + m.h - 12 - 36;
        FillRectRounded(gx, gy, gw, 36, 18, Alpha(gTheme.panel, 235));
        W::ButtonGlyph("A", gx + 10, gy + 18);
        DrawTextVC(go, gx + 18 + W::ButtonGlyphW("A"), gy + 18, gTheme.text, Font::Body);
    }
    W::EndPress();
}

// A Mii of the day: one of the island's Miis, big, with its name and level.
// Open goes to it; the other button picks someone else.
static int sSpotIdx = -1;
static double sSpotAt = -10;
static void HomeSpotlight(SDL_Rect r) {
    EnsureMiiSav();      // its picture and level are in Mii.sav (read here even before the Miis page)
    W::Card(r);
    W::Eyebrow(r.x + 22, r.y + 18, Tx("home.w.spotlight"), gTheme.faint);
    if (gMiis.empty()) {
        if (!Art::Icon(Art::Id::IcoMiis, r.x + r.w / 2, r.y + r.h / 2 - 12, 52, gTheme.faint))
            UiIcons::Draw(UiIcons::Id::Users, r.x + r.w / 2, r.y + r.h / 2 - 12, 40, gTheme.faint);
        DrawTextC(Tx("home.spot.none"), r.x + r.w / 2, r.y + r.h / 2 + 34, gTheme.dim, Font::Body);
        return;
    }
    if (sSpotIdx < 0 || sSpotIdx >= (int)gMiis.size()) {
        // the same Mii all day
        const time_t t = time(nullptr);
        struct tm lt;
        const uint32_t day = localtime_r(&t, &lt) ? (uint32_t)(lt.tm_year * 400 + lt.tm_yday) : 0u;
        sSpotIdx = (int)((day * 2654435761u >> 7) % (uint32_t)gMiis.size());
        sSpotAt = Motion::Now();
    }
    const auto& m = gMiis[sSpotIdx];
    static const uint32_t H_LV = SaveEditor::Hash("Mii.MiiMisc.SatisfyInfo.Level");
    const int lv = gMiiSav.loaded ? SaveEditor::GetIntAt(gMiiSav, H_LV, m.slot - 1) + 1 : 0;
    const std::string name = m.name.empty() ? std::string("?") : m.name;
    const double now = Motion::Now();
    const float pop = Motion::Reduced() ? 1.f : Motion::Ease(Motion::Curve::Jelly, std::min(1.f, (float)((now - sSpotAt) / 0.5)));
    const bool wide = r.w > 600;
    // a spotlight behind the Mii
    const int avR = wide ? 64 : std::max(34, std::min(56, (r.h - 170) / 2));
    const int acx = wide ? r.x + 40 + avR : r.x + r.w / 2, acy = wide ? r.y + r.h / 2 + 8 : r.y + 42 + avR;
    SoftGlow((float)acx, (float)acy, avR + 46.f, gTheme.gold, 90);
    PushXform(0, 0, 0.8f + 0.2f * pop, (float)acx, (float)acy, std::min(1.f, pop * 1.5f));
    W::Avatar(acx, acy, avR, name, MiiAvatarSeed(m.slot, name), MiiFace(m.slot), MiiHairColor(m.slot), MiiPicture(m.slot));
    PopXform();
    const std::string lvs = Tx("mii.level.short") + " " + std::to_string(lv);
    const int idx = sSpotIdx;
    auto open = [idx]() {
        if (idx < 0 || idx >= (int)gMiis.size()) return;
        GoPage(OnSwitchMode::MiiStats);
        MiiSelect(idx);
        sEdFocusNext = MiiRowId(gMiis[idx].slot);
    };
    auto other = []() {
        const int n = (int)gMiis.size();
        if (n < 2) return;
        static uint32_t r = 0x2545F491u;
        r = (r * 1664525u + 1013904223u) ^ (uint32_t)(Motion::Now() * 1000.0);
        int k = (int)((r >> 8) % (uint32_t)(n - 1));
        if (k >= sSpotIdx) k++;                 // anyone but the one shown
        sSpotIdx = k;
        sSpotAt = Motion::Now();
        Sound::Play(Sound::Voice::Pluck, { 0.6f });
    };
    if (wide) {
        const int tx = acx + avR + 36, tw = r.x + r.w - 24 - tx;
        W::Marquee(Ui::HashStr("home.spot.name"), name, tx, r.y + 62, tw, gTheme.text, Font::Title, true);
        W::Pill(tx, r.y + 104, lvs, Ui::Tone::Accent);
        const int by = r.y + r.h - 22 - 52;
        W::Button(Ui::HashStr("home.spot.open"), { tx, by, std::min(260, tw - 64), 52 }, TokenFill(Tx("home.spot.open"), "{name}", name), W::Kind::Soft, open,
                  UiIcons::Id::Users);
        W::Button(Ui::HashStr("home.spot.other"), { tx + std::min(260, tw - 64) + 12, by, 52, 52 }, std::string(), W::Kind::Neutral, other,
                  UiIcons::Id::RotateRight, gMiis.size() > 1, 0, Tx("home.spot.only"));
    } else {
        // the name, its level, the buttons: kept clear of each other
        const int by = r.y + r.h - 16 - 48, bw = r.w - 44 - 60;
        const int ny = std::min(acy + avR + 24, by - 44);
        W::Marquee(Ui::HashStr("home.spot.name"), name, r.x + r.w / 2, ny, r.w - 40, gTheme.text, Font::Title, true, W::Anchor::Centre);
        DrawTextC(lvs, r.x + r.w / 2, ny + 25, gTheme.faint, Font::Xs);
        W::Button(Ui::HashStr("home.spot.open"), { r.x + 22, by, bw, 48 }, TokenFill(Tx("home.spot.open"), "{name}", name), W::Kind::Soft, open,
                  UiIcons::Id::Users);
        W::Button(Ui::HashStr("home.spot.other"), { r.x + 22 + bw + 12, by, 48, 48 }, std::string(), W::Kind::Neutral, other,
                  UiIcons::Id::RotateRight, gMiis.size() > 1, 0, Tx("home.spot.only"));
    }
}

static void HomeBackups(SDL_Rect a) {
    W::Card(a);
    W::Eyebrow(a.x + 22, a.y + 18, Tx("home.backups.title"), gTheme.faint);
    const std::string last = gHomeLastBackup.empty() ? Tx("home.backups.none")
                                                     : TokenFill(Tx("home.backups.last"), "{date}", gHomeLastBackup);
    W::Marquee(Ui::HashStr("home.lastbk"), last, a.x + 22, a.y + 42, a.w - 44, gTheme.text, Font::Row, true);
    // kept: one pip per place, filled for the backups there are
    if (gMaxBackups <= 12) {
        const float py = (float)(a.y + 82);
        for (int k = 0; k < gMaxBackups; k++) {
            const float px = (float)(a.x + 28 + k * 16);
            if (k < gHomeBackupCount) FillDisc(px, py, 5.f, gTheme.gold);
            else { FillDisc(px, py, 5.f, Alpha(gTheme.text, 60)); FillDisc(px, py, 3.2f, Mix(gTheme.panel, gTheme.bg, 0.3f)); }
        }
        DrawTextVC(TokenFill(TokenFill(Tx("bk.kept"), "{n}", std::to_string(gHomeBackupCount)), "{max}", std::to_string(gMaxBackups)),
                   a.x + 28 + gMaxBackups * 16 + 6, (int)py, gTheme.dim, Font::Xs);
    }
    if (a.h > 200) TextLines(Tx("home.backups.where"), a.x + 22, a.y + 100, a.w - 44, gTheme.faint, Font::Sm, 2);
    const bool wide = a.w > 600;
    const int bw = wide ? 240 : (a.w - 44 - 12) / 2, by = a.y + a.h - 20 - 52;
    const int bx = wide ? a.x + a.w - 22 - 2 * bw - 12 : a.x + 22;
    W::Button(Ui::HashStr("home.backupnow"), { bx, by, bw, 52 }, Tx("home.backup.now"), W::Kind::Primary, []() {
        if (HasUnsavedChanges()) { Sound::Play(Sound::Voice::Info); Ui::ToastShow(Tx("home.backup.need_save"), Ui::Tone::Warn, 3.5f); return; }
        HomeRun(HOME_BACKUP);
    }, UiIcons::Id::Floppy);
    W::Button(Ui::HashStr("home.allbk"), { bx + bw + 12, by, bw, 52 }, Tx("home.backup.all"), W::Kind::Neutral,
              []() { GoPage(OnSwitchMode::Backups); }, UiIcons::Id::Clock);
}

static void HomePhone(SDL_Rect b) {
    W::Card(b);
    W::Eyebrow(b.x + 22, b.y + 18, Tx("tab.phone"), gTheme.faint);
    const bool srv = HttpServer::IsRunning();
    const std::string ps = Tx(srv ? "home.web.on" : "home.web.off");
    W::Pill(b.x + b.w - 22 - W::PillW(ps, true), b.y + 14, ps, srv ? Ui::Tone::Good : Ui::Tone::Neutral, true);
    const bool wide = b.w > 600;
    const int textW = wide ? b.w - 44 - 260 : b.w - 44;
    if (srv && HasWifi()) {
        W::Marquee(Ui::HashStr("home.url"), ServerUrl(), b.x + 22, b.y + 46, textW, gTheme.gold, Font::Title, true);
        TextLines(Tx("home.web.how"), b.x + 22, b.y + 88, textW, gTheme.dim, Font::Sm, 2);
    } else {
        W::Marquee(Ui::HashStr("home.webstate"), Tx(HasWifi() ? "home.web.stopped" : "home.web.nowifi"), b.x + 22, b.y + 46, textW, gTheme.text, Font::Row, true);
        TextLines(Tx(HasWifi() ? "home.web.stopped2" : "home.web.nowifi2"), b.x + 22, b.y + 84, textW, gTheme.dim, Font::Sm, 2);
    }
    const SDL_Rect br = wide ? SDL_Rect{ b.x + b.w - 22 - 240, b.y + b.h - 20 - 52, 240, 52 } : SDL_Rect{ b.x + 22, b.y + b.h - 20 - 52, b.w - 44, 52 };
    W::Button(Ui::HashStr("home.phone"), br, Tx("home.phone.open"), W::Kind::Neutral, []() { GoPage(OnSwitchMode::Phone); }, UiIcons::Id::Phone);
}

static void HomeActivity(SDL_Rect r) {
    const Ui::Id id = Ui::HashStr("home.activity");
    CardNode(id, r, Tx("hint.open"), []() { GoPage(OnSwitchMode::Phone); });
    W::BeginPress(id, r);
    ActivityCard(r, false);
    W::EndPress();
}

// ── Customize Home ───────────────────────────────────────────────────────────
// Every card in a list: on or off, its width, and up or down. Changes show at
// once behind the sheet and are kept as they are made.
static void HomeCustomizeSheet() {
    const Ui::Id id = Ui::HashStr("home.cust");
    const double since = Motion::FirstSeen(id), now = Motion::Now();
    static Focus::Scroll sc;
    if (now - since < 0.0001) {
        Sound::Play(Sound::Voice::Open);
        sc = Focus::Scroll{};
        // the highlight starts on the first card's switch
        if (!sHomeSlots.empty()) Focus::Set(Ui::IdMix(Ui::HashStr("home.cust.on"), (uint32_t)sHomeSlots[0].w));
    }
    auto close = []() { sHomeCustom = false; Sound::Play(Sound::Voice::Release); Motion::Forget(Ui::HashStr("home.cust")); Focus::Set(Ui::HashStr("home.custbtn")); };
    const int w = 780, h = SCREEN_H - 56, x = (SCREEN_W - w) / 2, y = 28;
    Focus::PushLayer(Focus::Layer::Sheet, close, Tx("hint.close"), SDL_Rect{ x, y, w, h });
    DimScreen((int)(140 * std::min(1.f, (float)((now - since) / 0.16))));
    const float e = Motion::Reduced() ? 1.f : Motion::Ease(Motion::Curve::Spring, std::min(1.f, (float)((now - since) / 0.42)));
    PushXform(0, 16.f * (1 - e), 0.97f + 0.03f * e, SCREEN_W / 2.f, SCREEN_H / 2.f, std::min(1.f, e * 1.4f));
    FillRectRounded(x, y + 12, w, h, 30, SDL_Color{ 0, 0, 0, 70 });
    FillRectRounded(x, y, w, h, 30, Mix(gTheme.panel, gTheme.text, 0.03f));
    DrawRectRounded(x, y, w, h, 30, Alpha(gTheme.border, 230));
    W::IconTile(x + 26, y + 22, 52, UiIcons::Id::Pencil, gTheme.gold);
    W::Marquee(Ui::HashStr("home.cust.title"), Tx("home.cust.title"), x + 94, y + 20, w - 260, gTheme.text, Font::Title, true);
    W::Marquee(Ui::HashStr("home.cust.sub"), Tx("home.cust.sub"), x + 94, y + 20 + TextH(Font::Title), w - 200, gTheme.dim, Font::Body, true);
    W::Button(Ui::HashStr("home.cust.close"), { x + w - 26 - 48, y + 24, 48, 48 }, std::string(), W::Kind::Neutral, close, UiIcons::Id::Close, true,
              Focus::OwnSound);
    const SDL_Rect view{ x + 10, y + 92, w - 20, h - 92 - 84 };
    const int rowH = 72, btn = 46;
    Focus::BeginScroll(Ui::HashStr("home.cust.list"), view, sc);
    const int n = (int)sHomeSlots.size();
    for (int i = 0; i < n; i++) {
        const HomeSlot hs = sHomeSlots[i];
        const HomeWDef& d = kHomeW[hs.w];
        const int ry = view.y + 6 + i * rowH - (int)sc.offset;
        // (the width button's place is kept on every row, so the switches line up)
        const int sizeSlot = 124;
        const int sizeW = d.canHalf && d.canFull ? sizeSlot : 0;
        const SDL_Rect row{ view.x + 8, ry, view.w - 16 - (sizeSlot + 10) - 2 * (btn + 8) - 4, rowH - 6 };
        const int wi = hs.w;
        // on / off
        W::RowToggle(Ui::IdMix(Ui::HashStr("home.cust.on"), (uint32_t)wi), row, { Tx(d.key), Tx((std::string(d.key) + ".d").c_str()) }, hs.on,
                     [wi](bool v) { for (auto& s : sHomeSlots) if (s.w == wi) s.on = v; HomeSaveSlots(); });
        if (ry + rowH < view.y || ry > view.y + view.h) continue;
        int bx = row.x + row.w + 10;
        const int by = ry + (rowH - 6 - btn) / 2;
        // its width (it can be set while the card is off too: it is kept)
        if (sizeW) {
            W::Button(Ui::IdMix(Ui::HashStr("home.cust.size"), (uint32_t)wi), { bx, by, sizeW, btn }, Tx(hs.half ? "home.cust.half" : "home.cust.full"),
                      W::Kind::Soft, [wi]() {
                          for (auto& s : sHomeSlots) if (s.w == wi) s.half = !s.half;
                          HomeSaveSlots();
                          Sound::Play(Sound::Voice::Select);
                      }, hs.half ? UiIcons::Id::CardHalf : UiIcons::Id::CardFull, true, Focus::OwnSound);
        }
        bx += sizeSlot + 10;
        // up, down: the highlight goes with the card
        auto move = [wi](int dlt) {
            int k = -1;
            for (int j = 0; j < (int)sHomeSlots.size(); j++) if (sHomeSlots[j].w == wi) k = j;
            const int to = k + dlt;
            if (k < 0 || to < 0 || to >= (int)sHomeSlots.size()) { Sound::Play(Sound::Voice::Seat, { 0.5f, true, 0.6f }); return; }
            std::swap(sHomeSlots[k], sHomeSlots[to]);
            HomeSaveSlots();
            Sound::Play(Sound::Voice::Slide, { dlt < 0 ? 0.7f : 0.3f });
        };
        W::Button(Ui::IdMix(Ui::HashStr("home.cust.up"), (uint32_t)wi), { bx, by, btn, btn }, std::string(), W::Kind::Neutral, [move]() { move(-1); },
                  UiIcons::Id::ChevronUp, i > 0, Focus::OwnSound);
        W::Button(Ui::IdMix(Ui::HashStr("home.cust.down"), (uint32_t)wi), { bx + btn + 8, by, btn, btn }, std::string(), W::Kind::Neutral,
                  [move]() { move(1); }, UiIcons::Id::ChevronDown, i < n - 1, Focus::OwnSound);
    }
    Focus::EndScroll((float)(n * rowH + 12));
    // Back as it was, and Done.
    const int fy = y + h - 22 - 52;
    W::Button(Ui::HashStr("home.cust.reset"), { x + 26, fy, 230, 52 }, Tx("home.cust.reset"), W::Kind::Neutral, []() {
        sHomeSlots = HomeDefaultSlots();
        HomeSaveSlots();
        Sound::Play(Sound::Voice::Undo);
    }, UiIcons::Id::Undo);
    W::Button(Ui::HashStr("home.cust.done"), { x + w - 26 - 230, fy, 230, 52 }, Tx("map.explore.done"), W::Kind::Primary, close, UiIcons::Id::Check,
              true, Focus::OwnSound);
    PopXform();
    Focus::PopLayer();
}

static void PageHome() {
    HomeLoadSlots();
    if (gHomeCacheStale) HomeRefreshCache();
    // The cards in rows: two half-width ones side by side, else one across.
    struct Row { int a, b, h; };
    std::vector<Row> rows;
    int pend = -1;
    auto hOf = [](const HomeSlot& s, bool half) { const HomeWDef& d = kHomeW[s.w]; return half ? d.hHalf : d.hFull; };
    for (int i = 0; i < (int)sHomeSlots.size(); i++) {
        const HomeSlot& s = sHomeSlots[i];
        if (!s.on) continue;
        if (s.half) {
            if (pend < 0) { pend = i; continue; }
            rows.push_back({ pend, i, std::max(hOf(sHomeSlots[pend], true), hOf(s, true)) });
            pend = -1;
        } else {
            if (pend >= 0) { rows.push_back({ pend, -1, hOf(sHomeSlots[pend], false) }); pend = -1; }
            rows.push_back({ i, -1, hOf(s, false) });
        }
    }
    if (pend >= 0) rows.push_back({ pend, -1, hOf(sHomeSlots[pend], false) });
    static Focus::Scroll sc;
    const SDL_Rect view{ sEdX - 14, 16, sEdW + 28, SCREEN_H - 16 - 58 };
    const int gap = 18;
    Focus::BeginScroll(Ui::HashStr("home.list"), view, sc);
    int y = view.y + 18 - (int)sc.offset;
    auto draw = [](int w, SDL_Rect r) {
        switch (w) {
            case HwHero:     HomeHero(r); break;
            case HwStats:    HomeStats(r); break;
            case HwActions:  HomeActions(r); break;
            case HwMap:      HomeMap(r); break;
            case HwSpot:     HomeSpotlight(r); break;
            case HwBackups:  HomeBackups(r); break;
            case HwPhone:    HomePhone(r); break;
            case HwActivity: HomeActivity(r); break;
            default: break;
        }
    };
    for (const Row& row : rows) {
        const int half = (sEdW - gap) / 2;
        const SDL_Rect ra = row.b >= 0 ? SDL_Rect{ sEdX, y, half, row.h } : SDL_Rect{ sEdX, y, sEdW, row.h };
        W::BeginBlock(ra);
        draw(sHomeSlots[row.a].w, ra);
        W::EndBlock();
        if (row.b >= 0) {
            const SDL_Rect rb{ sEdX + half + gap, y, sEdW - half - gap, row.h };
            W::BeginBlock(rb);
            draw(sHomeSlots[row.b].w, rb);
            W::EndBlock();
        }
        y += row.h + gap;
    }
    // Customize: a dashed tile at the end (and Y anywhere on Home).
    {
        const SDL_Rect cr{ sEdX, y, sEdW, rows.empty() ? 150 : 64 };
        const Ui::Id cid = Ui::HashStr("home.custbtn");
        Focus::Node n;
        n.id = cid; n.r = { cr.x - 4, cr.y - 4, cr.w + 8, cr.h + 8 }; n.radius = 22; n.flags = Focus::Ring | (rows.empty() ? Focus::Default : 0);
        n.hint = Tx("home.customize");
        n.press = []() { sHomeCustom = true; Motion::Forget(Ui::HashStr("home.cust")); };
        Focus::Add(std::move(n));
        W::BeginBlock(cr);
        W::BeginPress(cid, cr);
        const bool f = Focus::Is(cid);
        FillRectRounded(cr.x, cr.y, cr.w, cr.h, 18, Alpha(gTheme.gold, f ? 30 : 12));
        DashRectRounded((float)cr.x, (float)cr.y, (float)cr.w, (float)cr.h, 18.f, 1.6f, 8.f, 6.f, Alpha(gTheme.gold, f ? 200 : 110));
        const std::string label = Tx(rows.empty() ? "home.cust.empty" : "home.customize");
        const int lw = TextW(label, Font::Row) + 34;
        UiIcons::Draw(UiIcons::Id::Pencil, cr.x + (cr.w - lw) / 2 + 11, cr.y + cr.h / 2, 22, f ? gTheme.gold : gTheme.dim);
        DrawTextVC(label, cr.x + (cr.w - lw) / 2 + 34, cr.y + cr.h / 2, f ? gTheme.text : gTheme.dim, Font::Row);
        W::EndPress();
        W::EndBlock();
        y += cr.h + 12;
    }
    Focus::EndScroll((float)(y + (int)sc.offset - view.y));
    Focus::Command(Input::Y, Tx("home.customize"), []() { sHomeCustom = true; Motion::Forget(Ui::HashStr("home.cust")); });
    if (sHomeCustom) HomeCustomizeSheet();
}
