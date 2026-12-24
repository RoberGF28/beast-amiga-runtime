// Windows front end: finds the game, shows the picture, plays the sound, reads the controls.
#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <thread>
#include "amiga.h"
#include "pictures.h"
#include "remaster.h"

namespace fs = std::filesystem;

// The part of the Amiga's picture that can be seen: lines VIEW_Y to VIEW_Y + FULL_H, of which the
// game uses the 200 from GAME_Y on. They fill a 16:9 picture.
static const int VIEW_X = 258, VIEW_W = 640, VIEW_Y = 36, FULL_H = 264, GAME_Y = 44, GAME_H = 200;

static std::vector<uint8_t> readFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
static bool writeFile(const fs::path& p, const std::vector<uint8_t>& d) {
    std::ofstream f(p, std::ios::binary);
    f.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
    return f.good();
}

// beast.lha next to the exe, or else the first archive there.
static fs::path findGame(const fs::path& dir) {
    if (fs::exists(dir / "beast.lha")) return dir / "beast.lha";
    std::vector<fs::path> all;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(dir, ec)) {
        std::string x = e.path().extension().string();
        for (char& c : x) c = char(tolower(uint8_t(c)));
        if (x == ".lha" || x == ".lzh") all.push_back(e.path());
    }
    std::sort(all.begin(), all.end());
    return all.empty() ? fs::path() : all[0];
}

static int fail(const std::string& text) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Shadow of the Beast", text.c_str(), nullptr);
    return 1;
}

int main(int argc, char** argv) {
    fs::path game;
    // --test N out.bmp [--state file]: run up to frame N, save the window's picture, quit. With a
    // state, start from it and press fire for a moment.
    int testFrames = 0;
    fs::path testShot, testState;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--test") && i + 2 < argc) { testFrames = atoi(argv[i + 1]); testShot = fs::u8path(argv[i + 2]); i += 2; }
        else if (!strcmp(argv[i], "--state") && i + 1 < argc) testState = fs::u8path(argv[++i]);
        else game = fs::u8path(argv[i]);
    }
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER)) return fail(SDL_GetError());
    char* base = SDL_GetBasePath();
    fs::path dir = base ? fs::u8path(base) : fs::path(".");
    SDL_free(base);

    if (game.empty()) game = findGame(dir);
    if (game.empty()) return fail("Put your Shadow of the Beast WHDLoad archive (.lha) next to beast.exe, or drag it onto beast.exe.");
    auto m = std::make_unique<Amiga>();
    {
        std::vector<LhaFile> files;
        std::string err;
        if (!readLha(readFile(game), files, err) || !m->load(std::move(files), err))
            return fail("Could not load " + game.filename().u8string() + ":\n" + (err.empty() ? "the archive is empty" : err));
    }

    if (!testState.empty() && !m->loadState(readFile(testState))) return fail("Could not load the test state");
    const uint32_t testStart = m->frame;

    SDL_Rect usable{0, 0, 1920, 1080};
    SDL_GetDisplayUsableBounds(0, &usable);
    int scale = std::max(2, std::min({5, usable.w / 320, (usable.h - 40) / 180}));
    SDL_Window* win = SDL_CreateWindow("Shadow of the Beast", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 320 * scale, 180 * scale,
                                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) return fail(SDL_GetError());
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, 0);
    if (!ren) return fail(SDL_GetError());
    // The intro's pictures in high resolution; one whose file is missing is drawn like the game.
    Pictures pictures;
    for (int i = 0; i < Pictures::COUNT; i++) pictures.load(i, readFile(dir / Pictures::FILES[i]));
    // The first zone's new graphics. Decoding them takes a moment, which the intro covers.
    auto remaster = std::make_unique<Remaster>();
    auto scene = std::make_unique<Scene>();
    std::atomic<bool> packed{false};
    std::thread unpack([&] { remaster->load(readFile(dir / "zone1.pack")); packed = true; });
    if (testFrames) unpack.join();
    m->scene = scene.get();
    bool zoneShown = false, redrawn = true;                    // F10 changes between the new graphics and the original ones
    SDL_Texture* zone = nullptr;
    SDL_Texture* hd = nullptr;
    int hdOf = -1, hdW = 0, hdH = 0;
    SDL_Texture* words = nullptr;           // the text over a picture
    int wordsW = 0, wordsH = 0, wordsTop = 0, wordsOf = -1, wordsFor = 0;
    bool written = false;
    std::vector<uint32_t> wordsPx;
    SDL_Texture* big = nullptr;             // the Amiga's screen enlarged by a whole number
    int bigW = 0, bigH = 0, viewY = GAME_Y, viewH = GAME_H;
    std::vector<uint32_t> fine;

    SDL_AudioSpec want{}, have{};
    want.freq = Amiga::SOUND_HZ; want.format = AUDIO_F32SYS; want.channels = 2; want.samples = 512;
    SDL_AudioDeviceID audio = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (audio) SDL_PauseAudioDevice(audio, 0);
    SDL_GameController* pad = nullptr;

    const fs::path stateFile = dir / "beast.state";
    const Uint64 freq = SDL_GetPerformanceFrequency();
    Uint64 last = SDL_GetPerformanceCounter();
    double due = 0;
    bool full = false, running = true, told = false, shoot = false, fresh = true;
    int shots = 0;

    auto setFull = [&](bool on) {
        full = on;
        SDL_SetWindowFullscreen(win, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
        SDL_ShowCursor(on ? SDL_DISABLE : SDL_ENABLE);
    };
    auto saveBmp = [&](const fs::path& p) {                 // what the window shows
        int w, h;
        SDL_GetRendererOutputSize(ren, &w, &h);
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
        if (!s) return;
        SDL_RenderReadPixels(ren, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        SDL_SaveBMP(s, p.u8string().c_str());
        SDL_FreeSurface(s);
    };
    int push = 0, passed = 0;               // frames to hold the fire button for Enter; frames skipped so far
    auto still = [&] {                      // a picture, not the game's kind of screen
        const auto& l = scene->line[GAME_Y + 100];
        return !l.on || (l.con0 & 0xFF00) != 0x6600;
    };
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            else if (e.type == SDL_CONTROLLERDEVICEADDED && !pad) pad = SDL_GameControllerOpen(e.cdevice.which);
            else if (e.type == SDL_CONTROLLERDEVICEREMOVED && pad && !SDL_GameControllerGetAttached(pad)) { SDL_GameControllerClose(pad); pad = nullptr; }
            else if ((e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_CONTROLLERBUTTONUP) && e.cbutton.button == SDL_CONTROLLER_BUTTON_START)
                m->key(0x19, e.type == SDL_CONTROLLERBUTTONDOWN);
            else if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) && !e.key.repeat) {
                bool down = e.type == SDL_KEYDOWN;
                switch (e.key.keysym.sym) {
                    case SDLK_p: m->key(0x19, down); break;
                    case SDLK_ESCAPE: m->key(0x45, down); break;
                    case SDLK_F6: if (down) { std::vector<uint8_t> s; m->saveState(s); if (!writeFile(stateFile, s)) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Shadow of the Beast", "Could not write beast.state", win); } break;
                    case SDLK_F7: if (down && fs::exists(stateFile)) { if (m->loadState(readFile(stateFile))) { told = false; pictures.inGame(); if (packed) remaster->forget(); if (audio) SDL_ClearQueuedAudio(audio); } } break;
                    case SDLK_F9:           // a numbered state: the memory with all graphics of this zone
                        if (down) {
                            fs::path p;
                            int i = 0;
                            do p = dir / ("zone_" + std::to_string(++i) + ".state"); while (fs::exists(p));
                            std::vector<uint8_t> s;
                            m->saveState(s);
                            if (!writeFile(p, s)) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Shadow of the Beast", "Could not write the state", win);
                        }
                        break;
                    case SDLK_F8: if (down) { m->reset(); told = false; pictures.restart(); } break;
                    case SDLK_F10: if (down) { redrawn = !redrawn; fresh = true; } break;
                    case SDLK_F11: if (down) setFull(!full); break;
                    case SDLK_RETURN: case SDLK_KP_ENTER:
                        if (!down || e.key.repeat) break;
                        if (e.key.keysym.mod & KMOD_ALT) { setFull(!full); break; }
                        // The next picture; over the names before a game, the game. Not a key of the game itself.
                        if (!still()) { if (packed && remaster->title) push = 12; }
                        else if (!pictures.skipping()) { pictures.skip(); passed = 0; }
                        break;
                    case SDLK_F12: if (down) shoot = true; break;
                }
            }
        }

        const Uint8* k = SDL_GetKeyboardState(nullptr);
        auto btn = [&](SDL_GameControllerButton b) { return pad && SDL_GameControllerGetButton(pad, b); };
        int ax = pad ? SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX) : 0, ay = pad ? SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY) : 0;
        bool u = k[SDL_SCANCODE_UP] || btn(SDL_CONTROLLER_BUTTON_DPAD_UP) || ay < -14000;
        bool d = k[SDL_SCANCODE_DOWN] || btn(SDL_CONTROLLER_BUTTON_DPAD_DOWN) || ay > 14000;
        bool l = k[SDL_SCANCODE_LEFT] || btn(SDL_CONTROLLER_BUTTON_DPAD_LEFT) || ax < -14000;
        bool r = k[SDL_SCANCODE_RIGHT] || btn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || ax > 14000;
        bool f = k[SDL_SCANCODE_SPACE] || k[SDL_SCANCODE_LCTRL] || k[SDL_SCANCODE_RCTRL] || btn(SDL_CONTROLLER_BUTTON_A) ||
                 btn(SDL_CONTROLLER_BUTTON_B) || btn(SDL_CONTROLLER_BUTTON_X) || btn(SDL_CONTROLLER_BUTTON_Y);
        if (u && d) u = d = false;      // a real joystick cannot do this
        if (l && r) l = r = false;
        if (!testState.empty() && m->frame - testStart < 30) f = true;
        m->joy = uint8_t(u | d << 1 | l << 2 | r << 3 | f << 4);
        bool fast = k[SDL_SCANCODE_TAB] || btn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);

        if (pictures.skipping()) {
            // As fast as it goes, a slice at a time, until there is something else to see.
            const Uint64 now = SDL_GetPerformanceCounter(), end = now + freq * 12 / 1000;
            while (pictures.skipping() && !m->halted && SDL_GetPerformanceCounter() < end) {
                if (++passed > 6000) { pictures.stay(); break; }
                m->joy = pictures.wantsFire() && passed / 6 % 2 ? 16 : 0;
                m->drawing = !m->waiting();
                m->runFrame();
                if (m->drawing) {
                    if (packed) remaster->follow(*m, *scene);
                    pictures.update(&m->fb[size_t(VIEW_Y) * Amiga::W + VIEW_X], Amiga::W, !still());
                }
                scene->blits.clear();
                m->sound.clear();
            }
            m->drawing = true;
            m->joy = 0;
            last = SDL_GetPerformanceCounter();
            due = 0;
            fresh = true;
            if (audio) SDL_ClearQueuedAudio(audio);
        }
        if (push > 0) m->joy |= 16;

        // Run as many Amiga frames (49.92 a second) as real time asks for.
        Uint64 now = SDL_GetPerformanceCounter();
        due += double(now - last) / double(freq) * Amiga::FRAME_HZ;
        last = now;
        int n = int(due);
        due -= n;
        n = fast ? 4 : std::min(n, 4);
        if (m->waiting()) {
            // Skip through the wait: no drawing, no sound, and a pause after every slice so the
            // window stays responsive.
            m->drawing = false;
            const Uint64 end = now + freq * 12 / 1000;
            while (m->waiting() && SDL_GetPerformanceCounter() < end) m->runFrame();
            m->drawing = true;
            m->sound.clear();
            scene->blits.clear();
            due = 0;
        } else for (int i = 0; i < n && !m->halted && !m->waiting(); i++) {
            m->runFrame();
            if (push > 0) push--;
            if (packed) remaster->follow(*m, *scene); else scene->blits.clear();
            pictures.update(&m->fb[size_t(VIEW_Y) * Amiga::W + VIEW_X], Amiga::W, !still());
            fresh = true;
        }
        if (fast) due = 0;

        if (audio && !m->sound.empty()) {
            // Keep at most about 100 ms queued, so the sound stays in step with the picture.
            if (SDL_GetQueuedAudioSize(audio) < Amiga::SOUND_HZ / 10 * 2 * sizeof(float))
                SDL_QueueAudio(audio, m->sound.data(), Uint32(m->sound.size() * sizeof(float)));
        }
        m->sound.clear();

        // Show more lines while something is drawn outside the game's 200; a line of one colour is border.
        bool lit = false;
        int from = viewY, to = viewY + viewH;
        for (int y = VIEW_Y; y < VIEW_Y + FULL_H; y++) {
            const uint32_t* p = &m->fb[size_t(y) * Amiga::W + VIEW_X];
            for (int x = 0; x < VIEW_W; x++) {
                if (p[x] & 0xFFFFFF) lit = true;
                if (p[x] != p[0]) { from = std::min(from, y); to = std::max(to, y + 1); break; }
            }
        }
        if (!lit) { from = GAME_Y; to = GAME_Y + GAME_H; }       // a new screen starts afresh
        if (from != viewY || to - from != viewH) { viewY = from; viewH = to - from; fresh = true; }

        int ow, oh;
        SDL_GetRendererOutputSize(ren, &ow, &oh);
        SDL_Rect dst{0, 0, std::min(ow, oh * 16 / 9), 0};
        dst.h = std::min(oh, (dst.w * 9 + 8) / 16);
        dst.x = (ow - dst.w) / 2; dst.y = (oh - dst.h) / 2;
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        if (pictures.shown >= 0) {
            // As high as the screen; one that is not 16:9 is black all round.
            if (!hd || hdOf != pictures.shown || hdH != dst.h) {
                if (hd) SDL_DestroyTexture(hd);
                hdOf = pictures.shown; hdH = dst.h;
                const std::vector<uint32_t> p = pictures.scaled(hdOf, hdH, hdW);
                hd = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, hdW, hdH);
                if (hd) SDL_UpdateTexture(hd, nullptr, p.data(), hdW * 4);
            }
            const Uint8 c = Uint8(std::clamp(pictures.light, 0.f, 1.f) * 255 + .5f);
            SDL_Rect at{dst.x + (dst.w - hdW) / 2, dst.y, hdW, hdH};
            if (hd) { SDL_SetTextureColorMod(hd, c, c, c); SDL_RenderCopy(ren, hd, nullptr, &at); }
            int rows = wordsH;
            if (pictures.textChanged || wordsW != hdW || wordsOf != hdOf || wordsFor != hdH) {
                written = pictures.text(hdW, hdH, wordsPx, wordsTop, rows);
                int tw = 0, th = 0;
                if (words) SDL_QueryTexture(words, nullptr, nullptr, &tw, &th);
                if (written && (tw != hdW || th != rows)) {
                    if (words) SDL_DestroyTexture(words);
                    words = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, hdW, rows);
                    if (words) SDL_SetTextureBlendMode(words, SDL_BLENDMODE_BLEND);
                }
                wordsW = hdW; wordsOf = hdOf; wordsFor = hdH;
                if (written) { wordsH = rows; if (words) SDL_UpdateTexture(words, nullptr, wordsPx.data(), hdW * 4); }
            }
            if (written && words) {
                SDL_Rect to{at.x, at.y + wordsTop, wordsW, wordsH};
                SDL_SetTextureColorMod(words, c, c, c);
                SDL_RenderCopy(ren, words, nullptr, &to);
            }
            fresh = true;
        } else if (pictures.veil > 0 && redrawn && packed && remaster->ready() && (zoneShown = fresh ? remaster->draw(*m, *scene) : zoneShown)) {
            if (!zone) zone = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, remaster->width(), remaster->height());
            if (zone && fresh) SDL_UpdateTexture(zone, nullptr, remaster->out.data(), remaster->width() * 4);
            fresh = false;
            const Uint8 c = Uint8(pictures.veil * 255 + .5f);
            if (zone) { SDL_SetTextureColorMod(zone, c, c, c); SDL_RenderCopy(ren, zone, nullptr, &dst); }
        } else if (pictures.veil > 0) {
            const int zoom = std::clamp((dst.h + viewH - 1) / viewH, 2, 6), bw = VIEW_W / 2 * zoom, bh = viewH * zoom;
            if (!big || bw != bigW || bh != bigH) {
                if (big) SDL_DestroyTexture(big);
                big = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, bw, bh);
                bigW = bw; bigH = bh;
                fresh = true;
            }
            if (big && fresh) {
                // Plain pixels: whole multiples here, and the exact 16:9 size when the texture is drawn.
                fine.resize(size_t(bw) * bh);
                for (int y = 0; y < bh; y++) {
                    uint32_t* o = &fine[size_t(y) * bw];
                    if (y % zoom) { memcpy(o, o - bw, size_t(bw) * 4); continue; }
                    const uint32_t* p = &m->fb[size_t(viewY + y / zoom) * Amiga::W + VIEW_X];
                    for (int x = 0; x < bw; x++) o[x] = p[x * 2 / zoom];
                }
                SDL_UpdateTexture(big, nullptr, fine.data(), bw * 4);
                fresh = false;
            }
            const Uint8 c = Uint8(pictures.veil * 255 + .5f);
            if (big) { SDL_SetTextureColorMod(big, c, c, c); SDL_RenderCopy(ren, big, nullptr, &dst); }
        }
        if (shoot) {
            shoot = false;
            fs::path p;
            do p = dir / ("screenshot_" + std::to_string(++shots) + ".bmp"); while (fs::exists(p));
            saveBmp(p);
        }
        if (testFrames && int(m->frame) >= testFrames) { saveBmp(testShot); running = false; }
        SDL_RenderPresent(ren);
        if (!n) SDL_Delay(1);

        if (m->halted && !told) {
            told = true;
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Shadow of the Beast", (m->message + "\n\nF8 restarts, F7 loads your save.").c_str(), win);
        }
    }
    if (unpack.joinable()) unpack.join();
    if (pad) SDL_GameControllerClose(pad);
    SDL_Quit();
    return 0;
}
