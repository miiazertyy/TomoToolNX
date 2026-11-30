// buddy.inc — TomoToolNX: the app's mark (Brand, at the end) and the logo out
// for a walk. Included by shell.inc inside namespace S2.
//
// A tap on the logo and it hops down to the bottom of the screen and lives
// there like a Tomodachi Life Mii (or a shimeji): it strolls and runs, sits,
// hums and dances, trips over, daydreams about something it wants (a thought
// bubble: a tap gives it to it), dozes off when nothing happens for a while
// (a snot bubble and Zzz; a tap wakes it) and talks in speech bubbles about
// what you are doing: the page you open, a save, changes waiting, the time of
// day. A tap pokes it. A finger picks it up: it dangles and swings, and when
// let go it falls, or flies when thrown, bounces off the screen's edges and
// lands, dizzy after a hard fall. A tap on the place it left sends it home.

// Further on in this file's includer.
static std::string IslandName();
static std::string PlayerName();
static OnSwitchMode EdActive();
static bool IsNight();

namespace Pet {
enum St { Home, Out, Walk, Back, Held, Fall };
St st = Home;
SDL_Rect home{ 18, 20, 86, 54 };       // where Brand drew the logo last
double homeSeen = -1, arrived = -10;   // when Brand last drew it; when it came back
double drawnAt = -10, outAt = -10;     // when it was last drawn out here; when it left

constexpr float kW = 86.f, kH = 54.f;          // the logo
constexpr float kLeg = 12.f;                   // its legs
constexpr float kFloor = SCREEN_H - 4.f;       // where its feet are
constexpr float kGravity = 2300.f;             // px/s²

uint32_t rng = 0x9E3779B9u;
float Rand() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.f; }
int RandI(int n) { return n <= 1 ? 0 : std::min(n - 1, (int)(Rand() * n)); }
float Clamp01(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }

// ── Where it is ──────────────────────────────────────────────────────────────
float x = 0, y = 0, dir = 1;               // its feet (bottom middle); which way it faces
float vx = 0, vy = 0, ang = 0, spin = 0;   // flying: speed, its turn (degrees) and turning speed
float fx = 0, fy = 0, tx = 0, ty = 0;      // a jump: from, to
double t0 = 0;
float stride = 0;                          // how far it has walked (its legs' swing)
float legsK = 0;                           // its legs out (0 tucked in at home .. 1)
bool landHardPending = false;              // a hard fall that bounced once: dizzy when it lands
// A dialog, sheet or list is open: it stays out of the way (faded, taps go
// through it to the buttons it may stand over).
bool behind = false;
float shownAlpha = 1.f;

// ── The name beside the logo slides into its place while it is away ────────
// The word slides as one, springy, its letters giving a little between them,
// while a hop runs through it letter by letter (from the end that leads: the
// first letter on the way in, the last on the way back).
double nameAt = -10;
bool nameOut = false;
constexpr float kNameGive = 0.007f, kNameHop = 0.034f, kNameDur = 0.55f, kNameDelay = 0.12f;
void NameTo(bool out) { if (nameOut == out) return; nameOut = out; nameAt = Motion::Now(); }
// How far letter i of n has gone into the logo's place (0 beside it, 1 in
// it; it overshoots a little), and how high it is on its way.
float NameLetter(int i, int n, float& hop) {
    hop = 0.f;
    if (Motion::Reduced()) return nameOut ? 1.f : 0.f;
    const int order = nameOut ? i : n - 1 - i;
    const float t = (float)(Motion::Now() - nameAt) - (nameOut ? kNameDelay : 0.f);
    const float hu = (t - order * kNameHop) / 0.3f;
    if (hu > 0.f && hu < 1.f) hop = sinf(hu * 3.14159265f) * 6.f;
    const float u = (t - order * kNameGive) / kNameDur;
    if (u <= 0.f) return nameOut ? 0.f : 1.f;
    if (u >= 1.f) return nameOut ? 1.f : 0.f;
    const float e = Motion::Ease(Motion::Curve::BackOut, u);
    return nameOut ? e : 1.f - e;
}
// The line under the name: in one piece, just behind the word.
float NameSub(int n) {
    if (Motion::Reduced()) return nameOut ? 1.f : 0.f;
    const float t = (float)(Motion::Now() - nameAt) - (nameOut ? kNameDelay + 0.06f : 0.04f);
    const float u = t / kNameDur;
    (void)n;
    if (u <= 0.f) return nameOut ? 0.f : 1.f;
    if (u >= 1.f) return nameOut ? 1.f : 0.f;
    const float e = Motion::Ease(Motion::Curve::BackOut, u);
    return nameOut ? e : 1.f - e;
}
bool NameMoving(int n) {
    return !Motion::Reduced() && Motion::Now() - nameAt < kNameDelay + std::max(n * kNameHop + 0.3f, n * kNameGive + kNameDur) + 0.1f;
}

// ── What it does ─────────────────────────────────────────────────────────────
enum Act { AWalk, AIdle, ALook, ASit, AHop, ASleep, ASing, AThink, AWave, ARun, AYawn, ATrip, ADance, AJoy, ASulk, ADizzy };
int act = AIdle;
double actAt = 0, actEnd = 0, landed = -10;
double lastInput = 0;                      // a button or a touch anywhere: it falls asleep without
double nextChat = 0, lastPokeAt = -10, unsavedSince = -1, lastNag = -100;
int pokes = 0;
float mood = 0.3f;                         // -1 grumpy .. 1 very happy
bool wasUnsaved = false;
uint32_t lastPlace = 0xFFFFFFFFu;          // the page it last saw (to talk about a new one)
double placeTalkAt = -10;                  // when it says something about the page just opened

// Held by a finger
bool pressing = false;                     // a finger came down on it and has not lifted
double pressAt = 0;
float pressX = 0, pressY = 0;
float grabX = 0, grabY = 0;                // where the finger holds it, from the body's middle
float swing = 0, swingV = 0;               // dangling: angle (degrees) and its speed
float fingerX = 0, fingerY = 0, lastFingerX = 0;
double heldAt = -10;

// ── What it says ─────────────────────────────────────────────────────────────
enum Kind { KNone, KSpeech, KThought, KEmote };
enum Sign { SNone, SHeart, SBang, SQuestion, SAnger, SNotes, SDots, SSweat };
struct Say {
    int kind = KNone;
    std::string text;
    const char* item = nullptr;            // a thought's picture (romfs:/items)
    int sign = SNone;                      // an emote balloon's sign
    double at = -10, until = -10;
    int typed = 0;                         // characters out so far (one blip a pair)
} say;
SDL_Rect bubbleR{ 0, 0, 0, 0 };            // the bubble on screen (a tap on a thought gives the wish)

// Signs over its head, apart from a bubble: anger, a sweat drop, "!"...
int headSign = SNone;
double headSignAt = -10, headSignUntil = -10;
void HeadSign(int s, float dur) { headSign = s; headSignAt = Motion::Now(); headSignUntil = headSignAt + dur; }

// The things it can want (romfs:/items, the game's hobby items).
const char* const kWishes[] = { "ItemBaseballBall", "ItemDSLRCamera", "ItemDVD", "ItemGuitar", "ItemLaptop", "ItemSetBubble",
                                "ItemSetKnitting", "ItemSetMaracas", "ItemSetPainting", "ItemSoccerBall", "ItemToySword" };
const char* gotItem = nullptr;             // what it was given (shown over it, a moment)
double gotAt = -10;

// ── Little things flying about ───────────────────────────────────────────────
enum PK { PHeart, PNote, PZ, PDust, PSpark, PSweat };
struct Part { int k; float x, y, vx, vy, size, rot; double born; float life; SDL_Color c; };
std::vector<Part> parts;
void Emit(int k, float px, float py, float pvx, float pvy, float size, float life, SDL_Color c = SDL_Color{ 255, 255, 255, 255 }) {
    if (parts.size() > 80) parts.erase(parts.begin());
    parts.push_back({ k, px, py, pvx, pvy, size, (Rand() - 0.5f) * 30.f, Motion::Now(), life, c });
}

// ── Lines ────────────────────────────────────────────────────────────────────
// buddy.<group>.<1..n> in the language files.
struct Group { const char* name; int n; };
const Group kGroups[] = {
    { "hi", 4 }, { "idle", 7 }, { "poke", 5 }, { "annoyed", 3 }, { "grab", 4 }, { "throw", 2 }, { "land", 3 }, { "ouch", 3 },
    { "wake", 3 }, { "napped", 2 }, { "unsaved", 2 }, { "saved", 2 }, { "wish", 2 }, { "thanks", 3 }, { "nowish", 1 },
    { "trip", 2 }, { "sing", 2 }, { "miis", 2 },
};
int GroupSize(const char* g) {
    for (const Group& k : kGroups) if (!strcmp(k.name, g)) return k.n;
    return 1;
}
std::string Fill(std::string s) {
    // (the names only when asked for: reading them may read a save)
    if (s.find("{player}") != std::string::npos) s = TokenFill(s, "{player}", PlayerName());
    if (s.find("{island}") != std::string::npos) s = TokenFill(s, "{island}", IslandName());
    if (s.find("{n}") != std::string::npos) s = TokenFill(s, "{n}", std::to_string(gMiis.size()));
    return s;
}
// A line of the group, one whose names are known (no "Hi, !").
std::string Line(const char* group) {
    const int n = GroupSize(group);
    const int first = RandI(n);
    for (int k = 0; k < n; k++) {
        const std::string key = std::string("buddy.") + group + "." + std::to_string((first + k) % n + 1);
        const std::string raw = Tx(key.c_str());
        if (raw == key) continue;
        if ((raw.find("{player}") != std::string::npos && PlayerName().empty()) ||
            (raw.find("{island}") != std::string::npos && IslandName().empty()) ||
            (raw.find("{n}") != std::string::npos && gMiis.empty()))
            continue;
        return Fill(raw);
    }
    return std::string();
}
// The bubble's text out at 30 characters a second; then it stays `hold`.
size_t Utf8Count(const std::string& s) { size_t n = 0; for (unsigned char c : s) if ((c & 0xC0) != 0x80) n++; return n; }
void Talk(const std::string& text, float hold = 2.4f) {
    if (text.empty()) return;
    const double now = Motion::Now();
    say.kind = KSpeech; say.text = text; say.item = nullptr; say.sign = SNone;
    say.at = now; say.typed = 0;
    say.until = now + 0.12 + Utf8Count(text) / 30.0 + hold;
    Sound::Play(Sound::Voice::Info, { 0.6f, false, 0.45f });
}
void TalkLine(const char* group, float hold = 2.4f) { Talk(Line(group), hold); }
void Emote(int sign, float hold = 1.4f) {
    const double now = Motion::Now();
    say.kind = KEmote; say.text.clear(); say.item = nullptr; say.sign = sign;
    say.at = now; say.until = now + hold; say.typed = 0;
}
void Hush() { if (say.kind != KNone) say.until = std::min(say.until, Motion::Now() + 0.01); }
bool Saying() { return say.kind != KNone && Motion::Now() < say.until; }

// ── Moving ───────────────────────────────────────────────────────────────────
// The body's box around its feet (standing).
SDL_Rect Rect() { return SDL_Rect{ (int)(x - kW / 2), (int)(y - kLeg - kH), (int)kW, (int)(kH + kLeg) }; }
// What a finger can take it by (a little bigger than it, easy to catch).
SDL_Rect HitRect() {
    if (st == Held || st == Fall) {
        const float mid = y - kLeg - kH / 2.f;
        return SDL_Rect{ (int)(x - kW / 2 - 12), (int)(mid - kH / 2 - 12), (int)kW + 24, (int)(kH + kLeg + 20) };
    }
    const SDL_Rect r = Rect();
    return SDL_Rect{ r.x - 10, r.y - 10, r.w + 20, r.h + 16 };
}
bool Inside(SDL_Rect r, float px, float py) { return px >= r.x && py >= r.y && px < r.x + r.w && py < r.y + r.h; }
bool OnFloor() { return st == Walk; }
bool Asleep() { return st == Walk && act == ASleep; }

void Jump(float toX, float toY, St next) { fx = x; fy = y; tx = toX; ty = toY; t0 = Motion::Now(); st = next; }

// What it does next, on the floor. `forced` >= 0: that.
void Pick(double now, int forced = -1) {
    int a = forced;
    if (a < 0) {
        // A Mii's day: mostly about, sometimes sitting, singing, daydreaming;
        // sleepy at night; grumpy when it has been handled roughly.
        struct W { int act; float w; };
        const bool night = IsNight();
        const W table[] = {
            { AWalk, 34 }, { AIdle, 12 }, { ALook, 8 }, { ASit, 8 }, { AHop, 5 }, { ARun, 6 }, { ASing, 6 + 6 * std::max(0.f, mood) },
            { ADance, 3 + 5 * std::max(0.f, mood) }, { AThink, 7 }, { AWave, 4 }, { AYawn, night ? 6.f : 2.f }, { ATrip, 2 },
            { ASleep, night ? 6.f : 0.6f }, { ASulk, mood < -0.3f ? 10.f : 0.f },
        };
        float total = 0;
        for (const W& w : table) total += w.w;
        float r = Rand() * total;
        a = AWalk;
        for (const W& w : table) { if (r < w.w) { a = w.act; break; } r -= w.w; }
    }
    act = a;
    actAt = now;
    switch (a) {
        case AWalk:  actEnd = now + 2.5 + Rand() * 3.5; if (Rand() < 0.35f) dir = -dir; break;
        case ARun:   actEnd = now + 1.2 + Rand() * 1.0; if (Rand() < 0.5f) dir = -dir; break;
        case AIdle:  actEnd = now + 1.2 + Rand() * 1.5; break;
        case ALook:  actEnd = now + 1.6 + Rand() * 0.8; break;
        case ASit:   actEnd = now + 3.0 + Rand() * 3.0; break;
        case AHop:   actEnd = now + 0.55; Sound::Play(Sound::Voice::Up, { 0.6f, false, 0.4f }); break;
        case ASing:  actEnd = now + 4.0 + Rand() * 2.0; if (Rand() < 0.5f) TalkLine("sing", 1.6f); break;
        case ADance: actEnd = now + 3.0 + Rand() * 1.5; break;
        case AWave:  actEnd = now + 1.6; break;
        case AYawn:  actEnd = now + 1.8; break;
        case ATrip:  actEnd = now + 2.2; break;
        case ASulk:  actEnd = now + 3.0; HeadSign(SDots, 2.6f); break;
        case ADizzy: actEnd = now + 2.0; break;
        case AJoy:   actEnd = now + 2.4; break;
        case AThink: {
            actEnd = now + 7.0;
            say.kind = KThought; say.text = Line("wish"); say.item = kWishes[RandI((int)(sizeof kWishes / sizeof kWishes[0]))];
            say.sign = SNone; say.at = now; say.until = actEnd; say.typed = 0;
            Sound::Play(Sound::Voice::Info, { 0.3f, false, 0.5f });
            break;
        }
        case ASleep: actEnd = now + 25.0 + Rand() * 20.0; Hush(); Sound::Play(Sound::Voice::Release, { 0.3f, false, 0.4f }); break;
    }
}

void LeaveHome() {
    x = home.x + home.w / 2.f; y = (float)(home.y + home.h);
    dir = 1;
    Jump(std::max(70.f, std::min(SCREEN_W - 70.f, x + 160.f + Rand() * 300.f)), kFloor, Out);
    outAt = Motion::Now();
    lastInput = outAt;
    ang = 0; spin = 0; legsK = 0;
    NameTo(true);
    Sound::Play(Sound::Voice::Open);
}
void GoHome() {
    pressing = false;
    Hush();
    headSign = SNone;
    ang = 0;
    Jump(home.x + home.w / 2.f, (float)(home.y + home.h), Back);
    NameTo(false);
    Sound::Play(Sound::Voice::Whoosh);
}

void Wake(bool startled) {
    if (!Asleep()) return;
    const double now = Motion::Now();
    if (startled) {
        Pick(now, AHop);
        HeadSign(SBang, 1.0f);
        TalkLine("wake");
        Sound::Play(Sound::Voice::Up, { 0.9f, true, 0.6f });
        mood -= 0.05f;
    } else {
        // up by itself (or someone is back): a yawn, and sometimes a word
        Pick(now, AYawn);
        if (now - lastInput < 2.0 || Rand() < 0.4f) TalkLine("napped");
    }
}

void Poke() {
    const double now = Motion::Now();
    lastInput = now;
    if (Asleep()) { Wake(true); return; }
    if (act == AThink && say.kind == KThought && Saying()) return;   // (the wish is given by the bubble or a tap on it: see Input)
    pokes = now - lastPokeAt < 4.0 ? pokes + 1 : 1;
    lastPokeAt = now;
    if (pokes >= 5) {
        HeadSign(SAnger, 2.2f);
        TalkLine("annoyed");
        Pick(now, ASulk);
        mood = std::max(-1.f, mood - 0.25f);
        Sound::Play(Sound::Voice::Err, { 0.5f, false, 0.5f });
        pokes = 0;
        return;
    }
    Pick(now, AHop);
    if (Rand() < 0.45f) Emote(Rand() < 0.5f ? SHeart : SBang, 1.1f);
    else TalkLine("poke", 1.6f);
    mood = std::min(1.f, mood + 0.04f);
    Sound::Play(Sound::Voice::Tap, { 0.7f + 0.1f * pokes, false, 0.7f });
}

void Give() {
    // It gets what it wanted: joy, hearts, the thing held up a moment.
    const double now = Motion::Now();
    gotItem = say.item;
    gotAt = now;
    Hush();
    Pick(now, AJoy);
    TalkLine("thanks", 2.0f);
    mood = std::min(1.f, mood + 0.35f);
    for (int i = 0; i < 7; i++) Emit(PHeart, x + (Rand() - 0.5f) * 50.f, y - kLeg - kH * 0.7f, (Rand() - 0.5f) * 90.f, -90.f - Rand() * 80.f, 9.f + Rand() * 6.f, 1.4f);
    Sound::Play(Sound::Voice::Receive);
    Sound::Play(Sound::Voice::Done, { 0.5f, false, 0.7f, 120.f });
}

void PickUp(float fxp, float fyp) {
    const double now = Motion::Now();
    if (Asleep()) { HeadSign(SBang, 0.9f); Sound::Play(Sound::Voice::Up, { 0.9f, true, 0.6f }); }
    st = Held;
    heldAt = now;
    // Held where the finger is, relative to its middle.
    const float cx = x, cy = y - kLeg - kH / 2.f;
    grabX = std::max(-kW / 2.f + 8.f, std::min(kW / 2.f - 8.f, fxp - cx));
    grabY = std::max(-kH / 2.f + 4.f, std::min(kH / 2.f - 4.f, fyp - cy));
    fingerX = lastFingerX = fxp; fingerY = fyp;
    swing = 0; swingV = 0; ang = 0;
    act = AIdle;
    pressing = false;
    TalkLine("grab", 1.6f);
    Sound::Play(Sound::Voice::Grab);
}

void Release(float fvx, float fvy) {
    st = Fall;
    // A fling: the finger's speed, kept sane.
    vx = std::max(-2200.f, std::min(2200.f, fvx));
    vy = std::max(-2400.f, std::min(1800.f, fvy));
    spin = vx * 0.35f + swingV * 0.4f;
    ang = swing;
    const float speed = sqrtf(vx * vx + vy * vy);
    if (speed > 900.f) { TalkLine("throw", 1.2f); Sound::Play(Sound::Voice::Whoosh, { 0.5f, false, 0.8f }); }
    else Sound::Play(Sound::Voice::Release);
}

void Land(float impact) {
    const double now = Motion::Now();
    st = Walk;
    y = kFloor;
    vy = 0; vx = 0; spin = 0; ang = 0;
    landed = now;
    for (int i = 0; i < 6; i++)
        Emit(PDust, x + (Rand() - 0.5f) * 60.f, kFloor - 4.f, (Rand() - 0.5f) * 120.f, -20.f - Rand() * 30.f, 6.f + Rand() * 6.f, 0.55f);
    if (impact > 1500.f) {
        Pick(now, ADizzy);
        TalkLine("ouch");
        mood = std::max(-1.f, mood - 0.2f);
        Sound::Play(Sound::Voice::Land, { 0.5f, true });
        Sound::Play(Sound::Voice::Err, { 0.3f, false, 0.4f, 90.f });
    } else {
        Pick(now, AIdle);
        if (impact > 500.f || Rand() < 0.5f) TalkLine("land", 1.6f);
        Sound::Play(Sound::Voice::Land, { 0.5f, false, 0.8f });
    }
}

// ── Before the page reads the frame: its taps and its finger ─────────────────
void Input() {
    if (!Art::Has(Art::Id::Logo)) return;
    const double now = Motion::Now();
    const Input::Frame& in = Input::Last();
    if (in.down || in.pressed || in.touching) lastInput = now;
    if (behind && st != Held) { pressing = false; return; }       // (a dialog is open: its buttons first)
    const bool homeShown = homeSeen >= 0 && now - homeSeen < 0.2;
    if (st == Home) {
        if (homeShown && Input::TakeTap(home)) LeaveHome();
        return;
    }
    if (now - drawnAt > 0.2) { pressing = false; if (st == Held) Release(0, 0); return; }   // a screen it is not on
    if (st == Out || st == Back) return;
    // Its old place: back home (unless it is in the hand).
    if (st != Held && homeShown && !pressing && Input::TakeTap(home)) { GoHome(); return; }
    // A wish: a tap on the thought gives it.
    if (say.kind == KThought && Saying() && bubbleR.w > 0 && Input::TakeTap(bubbleR)) { Give(); return; }
    // A tap on what it says: it stops talking.
    if (say.kind == KSpeech && Saying() && bubbleR.w > 0 && Input::TakeTap(bubbleR)) { Hush(); return; }
    if (st == Held) {
        if (in.touching) { fingerX = in.x; fingerY = in.y; }
        else Release(in.released ? in.vx : 0.f, in.released ? in.vy : 0.f);
        Input::HideTouch();
        return;
    }
    if (!pressing && in.pressed && Inside(HitRect(), in.x, in.y)) {
        pressing = true; pressAt = now; pressX = in.x; pressY = in.y;
    }
    if (pressing) {
        if (in.released || !in.touching) {
            pressing = false;
            if (in.tap || (now - pressAt < 0.5 && hypotf(in.x - pressX, in.y - pressY) < 14.f)) {
                if (say.kind == KThought && Saying()) Give(); else Poke();
            }
        } else if (in.dragging || hypotf(in.x - pressX, in.y - pressY) > 10.f || now - pressAt > 0.3) {
            PickUp(pressX, pressY);
            fingerX = in.x; fingerY = in.y;
        }
        Input::HideTouch();
    }
}

// ── Each frame ───────────────────────────────────────────────────────────────
void Think(double now) {
    // Talks about what happens: a new page, a save, changes left waiting.
    if (!OnFloor() || Asleep()) return;
    const bool unsaved = HasUnsavedChanges();
    if (wasUnsaved && !unsaved && act != AThink) {
        TalkLine("saved");
        Pick(now, AJoy);
        for (int i = 0; i < 4; i++) Emit(PSpark, x + (Rand() - 0.5f) * 70.f, y - kLeg - kH * (0.3f + 0.6f * Rand()), 0, -30.f, 8.f, 0.9f,
                                         SDL_Color{ 255, 236, 140, 255 });
        nextChat = now + 12;
    }
    wasUnsaved = unsaved;
    if (unsaved) { if (unsavedSince < 0) unsavedSince = now; } else unsavedSince = -1;
    if (unsaved && now - unsavedSince > 150 && now - lastNag > 200 && !Saying()) {
        lastNag = now;
        TalkLine("unsaved", 3.f);
        HeadSign(SSweat, 2.5f);
        return;
    }
    // a page opened: now and then, a word about it once it is there
    const uint32_t place = sShown == Page::Editor ? 0x100u + (uint32_t)EdActive() : (uint32_t)sShown;
    if (place != lastPlace) {
        lastPlace = place;
        placeTalkAt = now - outAt > 3 && Rand() < 0.5f ? now + 0.9 : -10;
    }
    if (placeTalkAt > 0 && now >= placeTalkAt && !Saying() && act != AThink) {
        const char* key = nullptr;
        if (sShown == Page::Editor) {
            switch (EdActive()) {
                case OnSwitchMode::MiiStats: key = "miis"; break;
                case OnSwitchMode::UGC:      key = "buddy.page.textures"; break;
                case OnSwitchMode::Player:   key = "buddy.page.player"; break;
                case OnSwitchMode::Map:      key = "buddy.page.map"; break;
                case OnSwitchMode::Backups:  key = "buddy.page.backups"; break;
                case OnSwitchMode::Phone:    key = "buddy.page.phone"; break;
                case OnSwitchMode::Settings: key = "buddy.page.settings"; break;
                default:                     key = "buddy.page.home"; break;
            }
        } else if (sShown == Page::Settings) key = "buddy.page.settings";
        else if (sShown == Page::Start) key = "buddy.page.start";
        if (key) {
            if (!strcmp(key, "miis")) TalkLine("miis");
            else {
                const std::string s = Tx(key);
                if (s != key && (s.find("{player}") == std::string::npos || !PlayerName().empty())) Talk(Fill(s));
            }
            nextChat = now + 14 + Rand() * 10;
        }
        placeTalkAt = -10;
        return;
    }
    // now and then, something to say
    if (now >= nextChat && !Saying() && act != AThink && act != ASleep) {
        nextChat = now + 16 + Rand() * 18;
        if (Rand() < 0.65f) {
            if (Rand() < 0.25f) {
                const time_t t = time(nullptr);
                struct tm lt;
                const int h = localtime_r(&t, &lt) ? lt.tm_hour : 12;
                Talk(Tx(h >= 5 && h < 12 ? "buddy.time.morning" : h < 18 && h >= 12 ? "buddy.time.day" : h >= 18 && h < 22 ? "buddy.time.evening" : "buddy.time.night"));
            } else {
                TalkLine("idle");
            }
        } else if (Rand() < 0.5f) {
            Emote(mood > 0.2f ? (Rand() < 0.5f ? SHeart : SNotes) : SDots, 1.5f);
        }
    }
}

void Update(double now, float dt) {
    // its legs: out when it is away from home
    legsK = std::min(1.f, legsK + dt * 5.f);
    switch (st) {
        case Out:
        case Back: {
            const float dur = st == Out ? 0.75f : 0.85f;
            const float u = Clamp01((float)((now - t0) / dur));
            const float e = Motion::Ease(Motion::Curve::EaseOut, u);
            x = fx + (tx - fx) * e;
            y = fy + (ty - fy) * u;
            if (st == Back) legsK = std::max(0.f, 1.f - u * 1.6f);
            if (u >= 1.f) {
                if (st == Out) {
                    st = Walk; landed = now; ang = 0;
                    Pick(now, AIdle);
                    Sound::Play(Sound::Voice::Seat, { 0.6f });
                    for (int i = 0; i < 5; i++)
                        Emit(PDust, x + (Rand() - 0.5f) * 50.f, kFloor - 4.f, (Rand() - 0.5f) * 110.f, -15.f - Rand() * 25.f, 6.f + Rand() * 5.f, 0.5f);
                    if (Rand() < 0.5f) TalkLine("hi"); else {
                        const time_t t = time(nullptr);
                        struct tm lt;
                        const int h = localtime_r(&t, &lt) ? lt.tm_hour : 12;
                        Talk(Tx(h >= 5 && h < 12 ? "buddy.time.morning" : h < 18 && h >= 12 ? "buddy.time.day" : h >= 18 && h < 22 ? "buddy.time.evening" : "buddy.time.night"));
                    }
                    nextChat = now + 12 + Rand() * 8;
                    wasUnsaved = HasUnsavedChanges();
                } else {
                    st = Home; arrived = now; legsK = 0;
                    parts.clear();
                    say = Say();
                    headSign = SNone;
                    Sound::Play(Sound::Voice::Select);
                }
            }
            break;
        }
        case Held: {
            // The body hangs from the finger and swings: a pendulum pushed by
            // how fast the finger moves sideways.
            const float fvx = dt > 0 ? (fingerX - lastFingerX) / dt : 0.f;
            lastFingerX = fingerX;
            const float target = std::max(-50.f, std::min(50.f, -fvx * 0.05f));
            swingV += ((target - swing) * 60.f - swingV * 7.f) * dt;
            swing += swingV * dt;
            // the middle under the grab point, turned by the swing
            const float r = swing * 3.14159265f / 180.f;
            const float cx = fingerX - (grabX * cosf(r) - grabY * sinf(r));
            const float cy = fingerY - (grabX * sinf(r) + grabY * cosf(r));
            x = cx; y = cy + kLeg + kH / 2.f;
            ang = swing;
            if (fabsf(fvx) > 40.f) dir = fvx > 0 ? 1.f : -1.f;
            break;
        }
        case Fall: {
            vy += kGravity * dt;
            x += vx * dt; y += vy * dt;
            ang += spin * dt;
            spin *= 1.f - std::min(1.f, dt * 0.8f);
            // the screen's edges: a bounce
            const float half = kW / 2.f;
            if (x < half) { x = half; vx = fabsf(vx) * 0.55f; spin = -spin * 0.6f; Sound::Play(Sound::Voice::Tap, { 0.2f, true, 0.6f }); }
            if (x > SCREEN_W - half) { x = SCREEN_W - half; vx = -fabsf(vx) * 0.55f; spin = -spin * 0.6f; Sound::Play(Sound::Voice::Tap, { 0.2f, true, 0.6f }); }
            if (y < kH + kLeg && vy < 0) { y = kH + kLeg; vy = fabsf(vy) * 0.3f; }
            if (y >= kFloor) {
                const float impact = vy;
                if (impact > 900.f && fabsf(ang) < 400.f) {
                    // one bounce, then down for good
                    y = kFloor; vy = -impact * 0.32f; vx *= 0.6f; spin *= 0.4f;
                    Sound::Play(Sound::Voice::Land, { 0.4f, false, 0.6f });
                    for (int i = 0; i < 4; i++) Emit(PDust, x + (Rand() - 0.5f) * 50.f, kFloor - 4.f, (Rand() - 0.5f) * 140.f, -20.f, 7.f, 0.5f);
                    if (impact > 1500.f) landHardPending = true;
                } else {
                    Land(landHardPending ? 1600.f : impact);
                    landHardPending = false;
                }
            }
            break;
        }
        case Walk: {
            if (now >= actEnd) {
                switch (act) {
                    case AThink: TalkLine("nowish", 1.8f); HeadSign(SSweat, 1.6f); mood = std::max(-1.f, mood - 0.1f); break;
                    case ASleep: Wake(false); break;
                    case ATrip:  HeadSign(SSweat, 1.4f); TalkLine("trip", 1.6f); break;
                    default: break;
                }
                if (act != ASleep && now >= actEnd) Pick(now);
            }
            // Nobody about for a while: a nap (and up again when they come back).
            if (act != ASleep && now - lastInput > 45.0 && act != AThink) Pick(now, ASleep);
            if (act == ASleep && now - lastInput < 1.5 && now - actAt > 3.0) Wake(false);
            const float spd = act == ARun ? 170.f : act == AWalk ? 62.f : act == ASing ? 26.f : 0.f;
            if (spd > 0.f) {
                x += dir * spd * dt;
                stride += spd * dt;
                const float lo = 60.f, hi = SCREEN_W - 60.f;
                if (x < lo) { x = lo; dir = 1; if (act == ARun) Pick(now, AIdle); }
                if (x > hi) { x = hi; dir = -1; if (act == ARun) Pick(now, AIdle); }
                if (act == ARun && fmod(now, 0.16) < dt)
                    Emit(PDust, x - dir * 26.f, kFloor - 3.f, -dir * 40.f, -10.f, 5.f + Rand() * 3.f, 0.4f);
            }
            if (act == ALook) dir = sinf((float)(now - actAt) * 4.f) > 0 ? 1.f : -1.f;
            if (act == ASleep && fmod(now - actAt, 1.3) < dt && now - actAt > 1.0)
                Emit(PZ, x + dir * 22.f, y - kLeg - kH * 0.75f, dir * 14.f, -26.f, 14.f, 2.2f);
            if ((act == ASing || act == ADance) && fmod(now - actAt, 0.7) < dt)
                Emit(PNote, x + (Rand() - 0.5f) * 40.f, y - kLeg - kH, (Rand() - 0.5f) * 30.f, -45.f, 10.f, 1.6f,
                     Rand() < 0.5f ? SDL_Color{ 255, 120, 170, 255 } : SDL_Color{ 120, 150, 255, 255 });
            if (act == AJoy && fmod(now - actAt, 0.35) < dt)
                Emit(PHeart, x + (Rand() - 0.5f) * 50.f, y - kLeg - kH * 0.8f, (Rand() - 0.5f) * 40.f, -70.f, 8.f + Rand() * 4.f, 1.2f);
            Think(now);
            break;
        }
        default: break;
    }
    // the bits flying about
    for (Part& p : parts) {
        const float age = (float)(now - p.born);
        p.x += p.vx * dt; p.y += p.vy * dt;
        if (p.k == PDust) { p.vx *= 1.f - std::min(1.f, dt * 3.f); p.vy *= 1.f - std::min(1.f, dt * 3.f); }
        if (p.k == PZ || p.k == PNote || p.k == PHeart) p.x += sinf(age * 4.f + p.rot) * 12.f * dt;
    }
    parts.erase(std::remove_if(parts.begin(), parts.end(), [now](const Part& p) { return now - p.born > p.life; }), parts.end());
    if (say.kind != KNone && now > say.until + 0.25) say = Say();
}

// ── Drawing ──────────────────────────────────────────────────────────────────
const SDL_Color kSkin{ 243, 196, 160, 255 }, kSkinLine{ 196, 140, 104, 255 }, kShoe{ 58, 44, 40, 255 }, kInk{ 52, 48, 58, 255 };

void Heart(float cx, float cy, float s, SDL_Color c) {
    // two lobes and a point
    FillDisc(cx - s * 0.5f, cy - s * 0.15f, s * 0.55f, c);
    FillDisc(cx + s * 0.5f, cy - s * 0.15f, s * 0.55f, c);
    const float t[6] = { cx - s * 1.02f, cy + s * 0.02f, cx + s * 1.02f, cy + s * 0.02f, cx, cy + s * 1.1f };
    FillConvex(t, 3, c);
}
void Note(float cx, float cy, float s, SDL_Color c) {
    FillDisc(cx, cy, s * 0.45f, c);
    FillCapsule(cx + s * 0.38f, cy, cx + s * 0.38f, cy - s * 1.3f, s * 0.18f, c);
    FillCapsule(cx + s * 0.38f, cy - s * 1.3f, cx + s * 0.85f, cy - s * 0.95f, s * 0.2f, c);
}
void Spark(float cx, float cy, float s, SDL_Color c) {
    const float d[16] = { cx, cy - s, cx + s * 0.22f, cy - s * 0.22f, cx + s, cy, cx + s * 0.22f, cy + s * 0.22f,
                          cx, cy + s, cx - s * 0.22f, cy + s * 0.22f, cx - s, cy, cx - s * 0.22f, cy - s * 0.22f };
    FillConvex(d, 8, c);   // (a concave star drawn as a fan from its middle: fine for a small spark)
}
void Drop(float cx, float cy, float s, SDL_Color c) {
    FillDisc(cx, cy + s * 0.35f, s * 0.6f, c);
    const float t[6] = { cx, cy - s * 0.9f, cx + s * 0.55f, cy + s * 0.2f, cx - s * 0.55f, cy + s * 0.2f };
    FillConvex(t, 3, c);
    FillDisc(cx - s * 0.2f, cy + s * 0.25f, s * 0.16f, SDL_Color{ 255, 255, 255, (Uint8)(c.a * 0.8f) });
}
void Anger(float cx, float cy, float s, SDL_Color c) {
    // the four bent strokes of the anger mark
    for (int q = 0; q < 4; q++) {
        const float a0 = q * 90.f + 15.f;
        const float ox = cx + cosf((q * 90.f + 45.f) * 3.14159265f / 180.f) * s * 0.55f;
        const float oy = cy + sinf((q * 90.f + 45.f) * 3.14159265f / 180.f) * s * 0.55f;
        StrokeArc(ox, oy, s * 0.42f, s * 0.22f, a0 + 135.f, a0 + 225.f, c, c);
    }
}
void Star(float cx, float cy, float s, SDL_Color c) {
    float p[10];
    for (int i = 0; i < 5; i++) {
        const float a = (-90.f + i * 72.f) * 3.14159265f / 180.f;
        p[i * 2] = cx + cosf(a) * s; p[i * 2 + 1] = cy + sinf(a) * s;
    }
    // a pentagon and five points
    FillConvex(p, 5, c);
    for (int i = 0; i < 5; i++) {
        const float a = (-90.f + i * 72.f) * 3.14159265f / 180.f, b0 = a - 0.63f, b1 = a + 0.63f;
        const float t[6] = { cx + cosf(a) * s * 1.9f, cy + sinf(a) * s * 1.9f, cx + cosf(b0) * s * 0.8f, cy + sinf(b0) * s * 0.8f,
                             cx + cosf(b1) * s * 0.8f, cy + sinf(b1) * s * 0.8f };
        FillConvex(t, 3, c);
    }
}

void DrawLeg(float hx, float hy, float fx2, float fy2, float k, bool flipShoe) {
    if (k <= 0.01f) return;
    const float ex = hx + (fx2 - hx) * k, ey = hy + (fy2 - hy) * k;
    FillCapsule(hx, hy, ex, ey, 6.6f, kSkinLine);
    FillCapsule(hx, hy, ex, ey, 4.6f, kSkin);
    // the shoe, pointing the way it faces
    const float sw = 11.f * k, sh = 6.f * k;
    const float off = flipShoe ? -2.5f : 2.5f;
    FillRectRounded((int)(ex - sw / 2 + off), (int)(ey - sh / 2), (int)sw, (int)sh, (int)(sh / 2), kShoe);
    FillRectRounded((int)(ex - sw / 2 + off + 2), (int)(ey - sh / 2 + 1), (int)(sw * 0.45f), (int)std::max(1.f, sh * 0.35f), 1,
                    SDL_Color{ 255, 255, 255, 60 });
}

void DrawBubble(double now, float headX, float headY) {
    bubbleR = SDL_Rect{ 0, 0, 0, 0 };
    if (say.kind == KNone) return;
    const float age = (float)(now - say.at), left = (float)(say.until - now);
    if (left < -0.2f) return;
    // in with a wobble, out with a little shrink
    float s = Motion::Reduced() ? 1.f : 0.55f + 0.45f * Motion::Ease(Motion::Curve::Jelly, Clamp01(age / 0.36f));
    float a = Clamp01(age / 0.08f);
    if (left < 0.f) { const float k = Clamp01(-left / 0.2f); s *= 1.f - 0.25f * k; a *= 1.f - k; }
    if (a <= 0.01f) return;
    const SDL_Color white{ 255, 255, 255, 255 }, edge{ 60, 56, 70, 255 };
    if (say.kind == KSpeech) {
        const int maxW = 320;
        const std::vector<std::string> lines = Ui::WrapLines(say.text, Font::Row, maxW, 3);
        int tw = 0;
        for (const auto& l : lines) tw = std::max(tw, TextW(l, Font::Row));
        const int lh = TextH(Font::Row), w = tw + 36, h = (int)lines.size() * lh + 22;
        float bx = std::max(12.f, std::min(SCREEN_W - 12.f - w, headX - w / 2.f));
        float by = headY - 16.f - h;
        if (by < 8.f) by = 8.f;
        const float tipX = std::max(bx + 22.f, std::min(bx + w - 22.f, headX));
        bubbleR = SDL_Rect{ (int)bx, (int)by, w, h };
        PushXform(0, 0, s, tipX, headY - 4.f, a);
        FillRectRounded((int)bx + 2, (int)by + 5, w, h, 18, SDL_Color{ 0, 0, 0, 50 });
        // the tail: from the bubble's bottom toward its head
        const float tl[6] = { tipX - 11.f, by + h - 2.f, tipX + 11.f, by + h - 2.f, tipX + (headX - tipX) * 0.3f, headY - 4.f };
        const float tlo[6] = { tipX - 13.f, by + h - 2.f, tipX + 13.f, by + h - 2.f, tipX + (headX - tipX) * 0.3f, headY - 1.5f };
        FillConvex(tlo, 3, Alpha(edge, 70));
        FillRectRounded((int)bx - 1, (int)by - 1, w + 2, h + 2, 19, Alpha(edge, 70));
        FillRectRounded((int)bx, (int)by, w, h, 18, white);
        FillConvex(tl, 3, white);
        // the words come out one by one, with a little voice
        size_t shown = (size_t)std::max(0.f, (age - 0.12f) * 30.f);
        size_t count = 0, typedNow = 0;
        int ly = (int)by + 11;
        for (const auto& l : lines) {
            std::string part;
            for (size_t i = 0; i < l.size(); i++) {
                const unsigned char c = (unsigned char)l[i];
                if ((c & 0xC0) != 0x80) { if (count >= shown) break; count++; if (c != ' ') typedNow++; }
                part += l[i];
            }
            DrawText(part, (int)bx + 18, ly, kInk, Font::Row);
            ly += lh;
            if (count >= shown) break;
        }
        if ((int)typedNow > say.typed) {
            if (typedNow / 2 > (size_t)say.typed / 2 && left > 0.f) Sound::Play(Sound::Voice::Tick, { 0.25f + 0.5f * Rand(), false, 0.32f });
            say.typed = (int)typedNow;
        }
        PopXform();
    } else if (say.kind == KThought) {
        const int w = 104, h = 92;
        float bx = std::max(12.f, std::min(SCREEN_W - 12.f - w, headX + dir * 20.f - w / 2.f));
        float by = std::max(8.f, headY - 52.f - h);
        bubbleR = SDL_Rect{ (int)bx - 6, (int)by - 6, w + 12, h + 12 };
        PushXform(0, 0, s, bx + w / 2.f, by + h, a);
        const SDL_Color rim{ 200, 210, 235, 255 };
        // the little circles up from its head
        const float c0x = headX + dir * 8.f, c0y = headY - 8.f;
        const float c2x = bx + w / 2.f, c2y = by + h - 2.f;
        for (int k = 0; k < 3; k++) {
            const float u = (k + 1) / 4.f;
            const float r = 4.f + k * 3.f;
            FillDisc(c0x + (c2x - c0x) * u, c0y + (c2y - c0y) * u, r + 1.5f, rim);
            FillDisc(c0x + (c2x - c0x) * u, c0y + (c2y - c0y) * u, r, white);
        }
        // the cloud: a soft box with bumps all round
        const float bumps[][3] = { { 0.12f, 0.18f, 22 }, { 0.38f, 0.06f, 25 }, { 0.66f, 0.07f, 24 }, { 0.88f, 0.22f, 21 }, { 0.93f, 0.6f, 20 },
                                   { 0.75f, 0.9f, 22 }, { 0.45f, 0.95f, 23 }, { 0.16f, 0.85f, 21 }, { 0.06f, 0.5f, 20 } };
        for (const auto& b : bumps) FillDisc(bx + b[0] * w, by + b[1] * h, b[2] + 2.f, rim);
        FillRectRounded((int)bx + 4, (int)by + 8, w - 8, h - 16, 22, rim);
        for (const auto& b : bumps) FillDisc(bx + b[0] * w, by + b[1] * h, b[2], white);
        FillRectRounded((int)bx + 6, (int)by + 10, w - 12, h - 20, 20, white);
        // what it wants, bobbing
        int pw = 0, ph = 0;
        if (SDL_Texture* pic = say.item ? Art::ItemPicture(say.item, &pw, &ph) : nullptr) {
            const float bob = sinf((float)now * 3.f) * 2.5f;
            Art::DrawFit(pic, SDL_Rect{ (int)(bx + w / 2.f - 30.f), (int)(by + h / 2.f - 30.f + bob), 60, 60 });
        }
        PopXform();
        // what it thinks, small, under the cloud's middle
        if (!say.text.empty() && age > 0.4f) {
            const float ta = Clamp01((age - 0.4f) / 0.3f) * a;
            const int tw = TextW(say.text, Font::Xs) + 20;
            const float tx2 = std::max(8.f, std::min(SCREEN_W - 8.f - tw, bx + w / 2.f - tw / 2.f));
            FillRectRounded((int)tx2, (int)(by - 26.f), tw, 24, 12, SDL_Color{ 255, 255, 255, (Uint8)(235 * ta) });
            DrawTextVC(say.text, (int)tx2 + 10, (int)(by - 14.f), Alpha(kInk, (int)(255 * ta)), Font::Xs);
        }
    } else if (say.kind == KEmote) {
        const float r = 22.f;
        const float cx = std::max(r + 8.f, std::min(SCREEN_W - r - 8.f, headX + dir * 26.f)), cy = std::max(r + 8.f, headY - 26.f - r);
        bubbleR = SDL_Rect{ (int)(cx - r), (int)(cy - r), (int)(2 * r), (int)(2 * r) };
        PushXform(0, 0, s, cx, cy + r, a);
        const float tl[6] = { cx - 8.f, cy + r - 6.f, cx + 6.f, cy + r - 4.f, headX + dir * 6.f, headY - 6.f };
        FillDisc(cx, cy, r + 1.5f, Alpha(edge, 70));
        FillDisc(cx, cy, r, white);
        FillConvex(tl, 3, white);
        const float p = Motion::Reduced() ? 1.f : 1.f + 0.08f * sinf((float)now * 8.f);
        switch (say.sign) {
            case SHeart:    Heart(cx, cy - 2.f, 9.f * p, SDL_Color{ 255, 92, 140, 255 }); break;
            case SBang:     DrawTextInkC("!", (int)cx, (int)cy, SDL_Color{ 255, 140, 40, 255 }, Font::Title); break;
            case SQuestion: DrawTextInkC("?", (int)cx, (int)cy, SDL_Color{ 70, 130, 255, 255 }, Font::Title); break;
            case SAnger:    Anger(cx, cy, 11.f * p, SDL_Color{ 235, 60, 60, 255 }); break;
            case SNotes:    Note(cx - 5.f, cy + 6.f, 10.f, SDL_Color{ 150, 90, 230, 255 }); break;
            case SDots:
                for (int k = 0; k < 3; k++) {
                    const float on = Clamp01(age * 3.f - k * 0.6f);
                    FillDisc(cx - 9.f + k * 9.f, cy, 3.2f, SDL_Color{ 110, 108, 125, (Uint8)(255 * on) });
                }
                break;
            default: break;
        }
        PopXform();
    }
}

void Draw() {
    behind = Focus::LayerOpen();
    if (st == Home || !Art::Has(Art::Id::Logo)) return;
    SDL_Texture* tex = Art::Get(Art::Id::Logo);
    if (!tex) return;
    const double now = Motion::Now();
    const float dt = std::min(0.05f, Motion::Dt());
    Update(now, dt);
    if (st == Home) return;
    drawnAt = now;
    shownAlpha += ((behind && st != Held ? 0.35f : 1.f) - shownAlpha) * std::min(1.f, dt * 10.f);
    if (!behind) Input::Shield(HitRect());
    PushXform(0, 0, 1.f, 0, 0, shownAlpha);

    // ── its pose ──
    float sx = 1.f, sy = 1.f, lift = 0.f, rot = 0.f, bodyDrop = 0.f;
    float legSwing = 0.f;                     // walking: the legs' swing (−1..1)
    bool sitting = false, dangling = false;
    const float t = (float)now, at = (float)(now - actAt);
    if (st == Out || st == Back) {
        const float dur = st == Out ? 0.75f : 0.85f;
        const float u = Clamp01((float)((now - t0) / dur));
        lift = (st == Out ? 150.f : 210.f) * 4.f * u * (1.f - u);
        sy = 1.f + 0.12f * (1.f - fabsf(1.f - 2.f * u));
        sx = 1.f / sy;
        if (st == Back) rot = 360.f * Motion::Ease(Motion::Curve::Swift, u) * (dir > 0 ? 1.f : -1.f);
        dangling = true;
    } else if (st == Held) {
        rot = ang;
        dangling = true;
        // a kick of the legs when it is picked up
        legSwing = sinf((float)(now - heldAt) * 22.f) * std::max(0.f, 1.f - (float)(now - heldAt) / 1.2f);
    } else if (st == Fall) {
        rot = ang;
        dangling = true;
        legSwing = sinf(t * 18.f);
    } else {
        switch (act) {
            case AWalk:
            case ARun: {
                // (it leans the way it goes: the sign is never mirrored, its words stay readable)
                const float f = act == ARun ? 0.16f : 0.11f;
                legSwing = sinf(stride * f);
                lift = fabsf(sinf(stride * f)) * (act == ARun ? 5.f : 3.5f);
                rot = sinf(stride * f) * (act == ARun ? 3.f : 4.f) + dir * (act == ARun ? 7.f : 2.5f);
                break;
            }
            case ASing: legSwing = sinf(stride * 0.11f) * 0.6f; rot = sinf(t * 3.f) * 6.f; break;
            case ADance: {
                const float b = sinf(at * 7.f);
                rot = b * 10.f;
                lift = fabsf(b) * 9.f;
                legSwing = b;
                if (fmod(at, 0.9f) < dt) dir = -dir;
                break;
            }
            case ALook: break;
            case ASit: case ASulk: sitting = true; sy = 0.92f; sx = 1.04f; rot = act == ASulk ? -dir * 6.f : 0.f; break;
            case AHop: { const float u = Clamp01(at / 0.55f); lift = 44.f * 4.f * u * (1.f - u); sy = 1.f + 0.1f * sinf(u * 3.14159f); break; }
            case AJoy: { const float u = fmodf(at, 0.6f) / 0.6f; lift = 30.f * 4.f * u * (1.f - u); rot = sinf(at * 10.f) * 6.f; legSwing = sinf(at * 20.f); break; }
            case AWave: rot = sinf(at * 12.f) * 9.f * std::max(0.f, 1.f - at / 1.6f); break;
            case AYawn: { const float u = Clamp01(at / 1.2f); sy = 1.f + 0.14f * sinf(u * 3.14159f); sx = 1.f - 0.06f * sinf(u * 3.14159f); break; }
            case AThink: rot = sinf(t * 1.5f) * 2.f; break;
            case ADizzy: rot = sinf(at * 6.f) * 8.f; sitting = at < 1.2f; break;
            case ATrip: {
                // trips forward, lies a moment, gets up
                if (at < 0.35f) { legSwing = sinf(at * 30.f); rot = dir * 90.f * Motion::Ease(Motion::Curve::CubicIn, at / 0.35f); }
                else if (at < 1.4f) { rot = dir * 90.f; if (at - dt < 0.35f) { Sound::Play(Sound::Voice::Land, { 0.4f, false, 0.7f });
                    for (int i = 0; i < 5; i++) Emit(PDust, x + dir * 30.f + (Rand() - 0.5f) * 30.f, kFloor - 4.f, (Rand() - 0.5f) * 100.f, -20.f, 6.f, 0.5f); } }
                else rot = dir * 90.f * (1.f - Motion::Ease(Motion::Curve::Spring, Clamp01((at - 1.4f) / 0.5f)));
                if (at > 1.9f && at - dt <= 1.9f) Sound::Play(Sound::Voice::Up, { 0.5f, false, 0.5f });
                break;
            }
            case ASleep: {
                sitting = true;
                const float b = sinf(t * 1.6f);
                sy = 0.9f + 0.025f * b; sx = 1.05f - 0.015f * b;
                rot = dir * (10.f + 2.f * b);
                bodyDrop = 2.f;
                break;
            }
            default: break;
        }
        // Landing: squashed a moment; breathing when still.
        const float lu = (float)((now - landed) / 0.3);
        if (lu >= 0 && lu < 1) { const float k = (1.f - lu) * 0.25f; sy *= 1.f - k; sx *= 1.f + k; }
        if (act == AIdle || act == ALook || act == AThink || act == ASit) { const float b = sinf(t * 3.f) * 0.02f; sy *= 1.f + b; }
    }
    if (Motion::Reduced()) legSwing *= 0.3f;

    // ── where the body is ──
    const float legLen = kLeg * legsK;
    float bx, by;                            // the body's middle
    if (st == Held || st == Fall) { bx = x; by = y - kLeg - kH / 2.f; }
    else { bx = x; by = y - (sitting ? 4.f : legLen) - kH * sy / 2.f - lift + bodyDrop; }
    const float w = kW * sx, h = kH * sy;
    // Its turn is about its feet on the floor, about its middle in the air.
    float pivX = bx, pivY = by + h / 2.f;
    if (st == Held || st == Fall || st == Back || (st == Out)) { pivX = bx; pivY = by; }
    const float rr = rot * 3.14159265f / 180.f, cr = cosf(rr), sr = sinf(rr);
    auto turn = [&](float lx, float ly, float& ox, float& oy) {     // a point of the body (from its middle) on screen
        const float px = bx + lx * sx - pivX, py = by + ly * sy - pivY;
        ox = pivX + px * cr - py * sr; oy = pivY + px * sr + py * cr;
    };

    // ── its shadow on the floor, smaller the higher it is ──
    {
        const float above = std::max(0.f, kFloor - (by + h / 2.f + legLen));
        const float sh = std::max(0.3f, 1.f - above / 260.f);
        const float floorY = st == Back ? std::min(kFloor, y) : kFloor;
        FillRectRounded((int)(bx - 32 * sh), (int)(floorY - 5), (int)(64 * sh), 10, 5, SDL_Color{ 0, 0, 0, (Uint8)(72 * sh) });
    }

    // ── legs (behind the body) ──
    if (legsK > 0.01f) {
        for (int side = -1; side <= 1; side += 2) {
            float hx, hy;
            turn(side * 15.f, kH / 2.f - 4.f, hx, hy);
            float fx2, fy2;
            const float sw = legSwing * (side < 0 ? 1.f : -1.f);
            if (sitting) {
                // out in front, a little bent
                fx2 = hx + dir * (kLeg + 2.f) + side * 2.f; fy2 = std::min(kFloor - 3.f, hy + 4.f);
            } else if (dangling) {
                const float la = rr + sw * 0.6f;
                fx2 = hx - sinf(la) * legLen; fy2 = hy + cosf(la) * legLen;
            } else {
                fx2 = hx + sw * 6.f * dir; fy2 = hy + legLen - std::max(0.f, sw * dir) * 3.f;
            }
            DrawLeg(hx, hy, fx2, fy2, 1.f, dir < 0);
        }
    }

    // ── the body: the logo ──
    {
        const SDL_FRect r{ bx - w / 2.f, by - h / 2.f, w, h };
        const SDL_FPoint pivot{ pivX - r.x, pivY - r.y };
        SDL_SetTextureAlphaMod(tex, (Uint8)lroundf(255.f * shownAlpha));
        SDL_RenderCopyExF(gRen, tex, nullptr, &r, rot, &pivot, SDL_FLIP_NONE);
    }

    // ── its head: where signs and bubbles start ──
    float headX, headY;
    turn(dir * 6.f, -kH / 2.f, headX, headY);

    // asleep: a snot bubble at its nose (the sign's right edge), growing and shrinking
    if (st == Walk && act == ASleep) {
        float nx, ny;
        turn(dir * (kW / 2.f - 10.f), 2.f, nx, ny);
        const float g = 0.5f + 0.5f * sinf(t * 1.6f);
        const float br = 4.f + 9.f * g;
        FillDisc(nx + dir * br * 0.7f, ny, br + 1.f, SDL_Color{ 150, 200, 240, 140 });
        FillDisc(nx + dir * br * 0.7f, ny, br, SDL_Color{ 205, 236, 255, 170 });
        FillDisc(nx + dir * br * 0.4f, ny - br * 0.4f, br * 0.25f, SDL_Color{ 255, 255, 255, 220 });
    }
    // dizzy: stars going round its head
    if (st == Walk && act == ADizzy) {
        for (int k = 0; k < 3; k++) {
            const float a = t * 5.f + k * 2.094f;
            Star(headX + cosf(a) * 26.f, headY - 6.f + sinf(a) * 7.f, 4.5f, SDL_Color{ 255, 216, 70, 255 });
        }
    }
    // what it was given, held up over it a moment
    if (gotItem && now - gotAt < 2.4) {
        int pw = 0, ph = 0;
        if (SDL_Texture* pic = Art::ItemPicture(gotItem, &pw, &ph)) {
            const float u = Clamp01((float)(now - gotAt) / 0.4f), out = Clamp01((float)(now - gotAt - 2.0) / 0.4f);
            const float s2 = Motion::Ease(Motion::Curve::Jelly, u) * (1.f - out);
            const float cy = headY - 34.f - 8.f * sinf(t * 4.f);
            for (int k = 0; k < 4; k++) {
                const float a = t * 2.f + k * 1.57f;
                Spark(headX + cosf(a) * 34.f, cy + sinf(a) * 18.f, 5.f * s2, SDL_Color{ 255, 236, 140, (Uint8)(255 * (1.f - out)) });
            }
            PushXform(0, 0, std::max(0.01f, s2), headX, cy, 1.f - out);
            Art::DrawFit(pic, SDL_Rect{ (int)headX - 24, (int)cy - 24, 48, 48 });
            PopXform();
        }
    }
    // a sign over its head
    if (headSign != SNone && now < headSignUntil) {
        const float u = Clamp01((float)(now - headSignAt) / 0.25f), out = Clamp01((float)(now - (headSignUntil - 0.25)) / 0.25f);
        const float s2 = Motion::Ease(Motion::Curve::Jelly, u) * (1.f - 0.4f * out);
        const uint8_t al = (uint8_t)(255 * (1.f - out));
        const float sx2 = headX + dir * 30.f, sy2 = headY - 8.f;
        PushXform(0, 0, std::max(0.01f, s2), sx2, sy2, 1.f);
        switch (headSign) {
            case SAnger: Anger(sx2, sy2, 10.f * (1.f + 0.1f * sinf(t * 10.f)), SDL_Color{ 235, 60, 60, al }); break;
            case SSweat: Drop(sx2, sy2 + 6.f * Clamp01((float)(now - headSignAt) / 1.5f), 7.f, SDL_Color{ 110, 180, 255, al }); break;
            case SBang:  DrawTextInkC("!", (int)sx2, (int)sy2 - 4, SDL_Color{ 255, 150, 40, al }, Font::Title); break;
            case SDots:
                for (int k = 0; k < 3; k++) {
                    const float on = Clamp01((float)(now - headSignAt) * 2.5f - k * 0.5f);
                    FillDisc(sx2 - 8.f + k * 8.f, sy2, 2.8f, SDL_Color{ 130, 128, 140, (Uint8)(al * on) });
                }
                break;
            default: break;
        }
        PopXform();
    }

    // ── the bits flying about ──
    for (const Part& p : parts) {
        const float age = (float)(now - p.born), u = Clamp01(age / p.life);
        const float fade = u < 0.7f ? 1.f : 1.f - (u - 0.7f) / 0.3f;
        const float grow = Clamp01(age / 0.2f);
        switch (p.k) {
            case PHeart: Heart(p.x, p.y, p.size * 0.5f * grow, SDL_Color{ 255, 92, 140, (Uint8)(230 * fade) }); break;
            case PNote:  Note(p.x, p.y, p.size * grow, Alpha(p.c, (int)(230 * fade))); break;
            case PZ: {
                const float s2 = 0.6f + 0.6f * u;
                PushXform(0, 0, s2, p.x, p.y, fade);
                DrawTextInkC("Z", (int)p.x, (int)p.y, SDL_Color{ 120, 150, 230, 255 }, Font::Title);
                PopXform();
                break;
            }
            case PDust:  FillDisc(p.x, p.y, p.size * (0.6f + u), SDL_Color{ 235, 230, 222, (Uint8)(150 * (1.f - u)) }); break;
            case PSpark: Spark(p.x, p.y, p.size * (1.f - u * 0.5f), Alpha(p.c, (int)(255 * fade))); break;
            default: break;
        }
    }

    // ── what it says ──
    DrawBubble(now, headX, headY);
    PopXform();
}
}  // namespace Pet

// ── The app's mark ───────────────────────────────────────────────────────────
// fold (the island's sidebar folding, 0..1): the words fade and the logo
// shrinks to the folded column's middle (foldCx). textRight: where the words
// must stop (0: anywhere).
static void Brand(int x, int y, const std::string& sub, float fold = 0.f, int foldCx = 0, int textRight = 0) {
    int tx = x + 56;
    const float wk = std::max(0.f, 1.f - fold * 2.5f);          // the words, fading first
    const bool logo = Art::Has(Art::Id::Logo);
    if (logo) {
        // open: 86 x 54 at (x - 6, y - 6); folded: 70 x 44 in the column's middle
        const float lw = 86.f - 16.f * fold, lh = 54.f - 10.f * fold;
        const float lx = (x - 6) + ((foldCx - 35) - (x - 6)) * fold, ly = (y - 6) + 2.f * fold;
        const SDL_Rect lr{ (int)lroundf(lx), (int)lroundf(ly), (int)lroundf(lw), (int)lroundf(lh) };
        const float ks = lw / 86.f;
        Pet::home = lr;
        Pet::homeSeen = Motion::Now();
        if (Pet::st == Pet::Home) {
            // A soft shadow under the logo so it sits on any theme; back from
            // a walk, a happy little bounce.
            const float bt = (float)((Motion::Now() - Pet::arrived) / 0.6);
            const float k = bt >= 0 && bt < 1 && !Motion::Reduced() ? sinf(bt * 3.14159f * 3.f) * (1.f - bt) * 0.12f : 0.f;
            FillRectRounded(lr.x + (int)(12 * ks), lr.y + (int)(12 * ks), (int)(66 * ks), (int)(36 * ks), (int)(18 * ks), SDL_Color{ 0, 0, 0, 40 });
            PushXform(0, 0, 1.f + k, lr.x + 43.f * ks, lr.y + 54.f * ks, 1.f);
            Art::Draw(Art::Id::Logo, lr);
            PopXform();
        }
        tx = x + 86;
    } else {
        const int bx = (int)lroundf(x + ((foldCx - 21) - x) * fold);
        FillRectRounded(bx, y, 42, 42, 13, gTheme.gold);
        UiIcons::Draw(UiIcons::Id::Users, bx + 21, y + 21, 24, ColorLuma(gTheme.gold) > 150 ? SDL_Color{ 14, 14, 22, 255 } : SDL_Color{ 250, 250, 255, 255 });
    }
    if (wk <= 0.01f) return;
    SDL_Rect outer{};
    const bool clipped = SDL_RenderIsClipEnabled(gRen) == SDL_TRUE;
    if (clipped) SDL_RenderGetClipRect(gRen, &outer);
    // The words beside the logo, or (while it is out) slid into its place.
    static const char kName[] = "TomoToolNX";
    const int nameN = (int)sizeof kName - 1;
    const int awayX = x, homeTx = tx;
    const int shift = logo ? homeTx - awayX : 0;
    // (room on the left for the slide's little overshoot)
    const int clipLeft = logo ? std::max(0, std::min(homeTx, awayX) - 16) : tx;
    if (textRight > clipLeft) {
        // (a little more room on the right while it moves: the overshoot, under the fold button)
        const int extra = logo && Pet::NameMoving(nameN) ? 12 : 0;
        const SDL_Rect clip{ clipLeft, y - 20, textRight - clipLeft + extra, 72 };
        SDL_RenderSetClipRect(gRen, &clip);
    }
    const SDL_Color ink = Alpha(gTheme.text, (int)(gTheme.text.a * wk));
    if (logo && Pet::NameMoving(nameN)) {
        // each letter on its own way, with a hop (and a little stretch)
        for (int i = 0; i < nameN; i++) {
            float hop = 0.f;
            const float k = Pet::NameLetter(i, nameN, hop);
            const std::string prefix(kName, (size_t)i), ch(1, kName[i]);
            const int lx = homeTx - (int)lroundf(shift * k) + TextW(prefix, Font::Row);
            const float cw = (float)TextW(ch, Font::Row);
            PushXform(0, -hop, 1.f + hop * 0.012f, lx + cw / 2.f, (float)(y + TextH(Font::Row)), 1.f);
            DrawText(ch, lx, y - 1, ink, Font::Row);
            PopXform();
        }
    } else {
        const float k = logo ? (Pet::nameOut ? 1.f : 0.f) : 0.f;
        DrawText(kName, homeTx - (int)lroundf(shift * k), y - 1, ink, Font::Row);
    }
    {
        const float k = logo ? Pet::NameSub(nameN) : 0.f;
        DrawText(sub, homeTx - (int)lroundf(shift * k), y + 23, Alpha(gTheme.faint, (int)(gTheme.faint.a * wk)), Font::Xs);
    }
    if (textRight > clipLeft) SDL_RenderSetClipRect(gRen, clipped ? &outer : nullptr);
}
