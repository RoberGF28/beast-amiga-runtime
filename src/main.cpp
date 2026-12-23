// Windows front end: finds the game, shows the picture, plays the sound, reads the controls.
#include <SDL.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include "amiga.h"
#include "presents.h"
#include "skip.h"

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
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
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
    SDL_Texture* tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, Amiga::W, Amiga::LINES);
    if (!tex) return fail(SDL_GetError());

    // The high-resolution opening picture; without the file the original one is shown.
    Presents presents;
    presents.load(readFile(dir / "presents.jpg"));
    SDL_Texture* hd = nullptr;
    int hdW = 0, hdH = 0;
    Skip skip;
    SDL_Texture* big = nullptr;             // the picture enlarged by whole numbers, before it is fitted to 16:9
    int bigW = 0, bigH = 0, viewY = GAME_Y, viewH = GAME_H;

    SDL_AudioSpec want{}, have{};
    want.freq = Amiga::SOUND_HZ; want.format = AUDIO_F32SYS; want.channels = 2; want.samples = 512;
    SDL_AudioDeviceID audio = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (audio) SDL_PauseAudioDevice(audio, 0);
    SDL_GameController* pad = nullptr;

    const fs::path stateFile = dir / "beast.state";
    const Uint64 freq = SDL_GetPerformanceFrequency();
    Uint64 last = SDL_GetPerformanceCounter();
    double due = 0;
    bool full = false, running = true, told = false, shoot = false;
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
    auto look = [&](int frames) {                           // at a frame that was drawn
        const uint32_t* top = &m->fb[size_t(VIEW_Y) * Amiga::W + VIEW_X];
        presents.update(top, Amiga::W);
        skip.update(top, Amiga::W, presents.blend > 0, frames);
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
                    case SDLK_F7: if (down && fs::exists(stateFile)) { if (m->loadState(readFile(stateFile))) { told = false; skip.inGame(); if (audio) SDL_ClearQueuedAudio(audio); } } break;
                    case SDLK_F8: if (down) { m->reset(); told = false; skip.restart(); } break;
                    case SDLK_F11: if (down) setFull(!full); break;
                    case SDLK_RETURN: if (down && (e.key.keysym.mod & KMOD_ALT)) setFull(!full); break;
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
            due = 0;
        } else if (skip.hidden) {
            // A picture that is left out: the same, but look now and then whether it is over.
            const Uint64 end = now + freq * 12 / 1000;
            while (skip.hidden && !m->halted && !m->waiting() && SDL_GetPerformanceCounter() < end) {
                for (int i = 1; i <= Skip::CHECK; i++) {
                    m->joy = skip.fire() ? 16 : 0;
                    m->drawing = i == Skip::CHECK;
                    m->runFrame();
                }
                look(Skip::CHECK);
            }
            m->sound.clear();
            due = 0;
        } else for (int i = 0; i < n && !m->halted && !m->waiting() && !skip.hidden; i++) { m->runFrame(); look(1); }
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
        if (lit && !skip.blank()) { viewY = from; viewH = to - from; }
        else { viewY = GAME_Y; viewH = GAME_H; }            // a new screen starts afresh

        SDL_UpdateTexture(tex, nullptr, m->fb.data(), Amiga::W * 4);
        int ow, oh;
        SDL_GetRendererOutputSize(ren, &ow, &oh);
        SDL_Rect src{VIEW_X, viewY, VIEW_W, viewH}, dst{0, 0, std::min(ow, oh * 16 / 9), 0};
        dst.h = std::min(oh, (dst.w * 9 + 8) / 16);
        dst.x = (ow - dst.w) / 2; dst.y = (oh - dst.h) / 2;
        // Enlarge by whole numbers first and only then to the exact size, so that all pixels come
        // out equally wide and still sharp.
        const int bw = VIEW_W * ((dst.w + VIEW_W - 1) / VIEW_W), bh = viewH * ((dst.h + viewH - 1) / viewH);
        if (bw != bigW || bh != bigH) {
            if (big) SDL_DestroyTexture(big);
            big = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, bw, bh);
            if (big) SDL_SetTextureScaleMode(big, SDL_ScaleModeLinear);
            bigW = bw; bigH = bh;
        }
        const bool enlarged = big && !SDL_SetRenderTarget(ren, big);
        if (enlarged) { SDL_RenderCopy(ren, tex, &src, nullptr); SDL_SetRenderTarget(ren, nullptr); }
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        if (!skip.blank()) { if (enlarged) SDL_RenderCopy(ren, big, nullptr, &dst); else SDL_RenderCopy(ren, tex, &src, &dst); }
        if (presents.blend > 0 && !skip.blank()) {
            // In its own proportions: it is black all round, so the ring can stay a circle.
            const int h = std::max(1, dst.h), w = std::max(1, h * Presents::W / Presents::H);
            if (!hd || w != hdW || h != hdH) {
                if (hd) SDL_DestroyTexture(hd);
                hd = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
                if (hd) { SDL_UpdateTexture(hd, nullptr, presents.scaled(w, h).data(), w * 4); SDL_SetTextureBlendMode(hd, SDL_BLENDMODE_BLEND); }
                hdW = w; hdH = h;
            }
            // Take the original away as the new picture comes, also at the sides that it does not cover.
            const Uint8 c = Uint8(presents.light * 255 + .5f), a = Uint8(presents.blend * 255 + .5f);
            if (hd) {
                SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(ren, 0, 0, 0, a);
                SDL_RenderFillRect(ren, &dst);
                SDL_SetTextureColorMod(hd, c, c, c);
                SDL_SetTextureAlphaMod(hd, a);
                SDL_Rect at{dst.x + (dst.w - w) / 2, dst.y, w, h};
                SDL_RenderCopy(ren, hd, nullptr, &at);
            }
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
    if (pad) SDL_GameControllerClose(pad);
    SDL_Quit();
    return 0;
}
