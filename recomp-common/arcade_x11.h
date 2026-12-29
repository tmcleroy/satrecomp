// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of recomp-common: https://github.com/tmcleroy/recomp-common
// For arcade_screen.cpp only: a mode with given timings (Switchres's) put up on one screen of an X11 desktop with XRandR,
// and the desktop put back as it was. Switchres has an XRandR backend of its own, which is not used: a mode the driver
// refuses ends the program there (Xlib's own error handler) or leaves the screen off, and it needs the libraries' -dev
// names. Here every error is caught and the desktop comes back.
//
// libX11 and libXrandr are opened as the program runs, so no port links more for it; their headers are needed to build.
#pragma once

#include <X11/Xlib.h>
#include <X11/extensions/Xrandr.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <dlfcn.h>
#include <string>
#include <type_traits>
#include <unistd.h>
#include <vector>

namespace recomp::sdl::x11 {

// A mode's timings, as an X modeline has them
struct Timings {
    uint64_t clock = 0; // (hertz)
    unsigned width = 0, hBegin = 0, hEnd = 0, hTotal = 0;
    unsigned height = 0, vBegin = 0, vEnd = 0, vTotal = 0;
    bool interlaced = false, doubled = false, hPositive = false, vPositive = false;
};

struct Library {
#define RECOMP_X11(name) decltype(&::name) name = nullptr
    RECOMP_X11(XOpenDisplay);
    RECOMP_X11(XCloseDisplay);
    RECOMP_X11(XSync);
    RECOMP_X11(XGrabServer);
    RECOMP_X11(XUngrabServer);
    RECOMP_X11(XSetErrorHandler);
    RECOMP_X11(XRRQueryExtension);
    RECOMP_X11(XRRQueryVersion);
    RECOMP_X11(XRRGetScreenResourcesCurrent);
    RECOMP_X11(XRRFreeScreenResources);
    RECOMP_X11(XRRGetScreenSizeRange);
    RECOMP_X11(XRRSetScreenSize);
    RECOMP_X11(XRRGetOutputInfo);
    RECOMP_X11(XRRFreeOutputInfo);
    RECOMP_X11(XRRGetCrtcInfo);
    RECOMP_X11(XRRFreeCrtcInfo);
    RECOMP_X11(XRRSetCrtcConfig);
    RECOMP_X11(XRRCreateMode);
    RECOMP_X11(XRRDestroyMode);
    RECOMP_X11(XRRAddOutputMode);
    RECOMP_X11(XRRDeleteOutputMode);
#undef RECOMP_X11
    bool ok = false;

    Library() {
        void *x = dlopen("libX11.so.6", RTLD_NOW | RTLD_LOCAL);
        void *randr = dlopen("libXrandr.so.2", RTLD_NOW | RTLD_LOCAL);
        if (!x || !randr) {
            return;
        }
        ok = true;
        auto find = [&](void *from, const char *name, auto &function) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(dlsym(from, name));
            ok = ok && function;
        };
#define RECOMP_X11(from, name) find(from, #name, name)
        RECOMP_X11(x, XOpenDisplay);
        RECOMP_X11(x, XCloseDisplay);
        RECOMP_X11(x, XSync);
        RECOMP_X11(x, XGrabServer);
        RECOMP_X11(x, XUngrabServer);
        RECOMP_X11(x, XSetErrorHandler);
        RECOMP_X11(randr, XRRQueryExtension);
        RECOMP_X11(randr, XRRQueryVersion);
        RECOMP_X11(randr, XRRGetScreenResourcesCurrent);
        RECOMP_X11(randr, XRRFreeScreenResources);
        RECOMP_X11(randr, XRRGetScreenSizeRange);
        RECOMP_X11(randr, XRRSetScreenSize);
        RECOMP_X11(randr, XRRGetOutputInfo);
        RECOMP_X11(randr, XRRFreeOutputInfo);
        RECOMP_X11(randr, XRRGetCrtcInfo);
        RECOMP_X11(randr, XRRFreeCrtcInfo);
        RECOMP_X11(randr, XRRSetCrtcConfig);
        RECOMP_X11(randr, XRRCreateMode);
        RECOMP_X11(randr, XRRDestroyMode);
        RECOMP_X11(randr, XRRAddOutputMode);
        RECOMP_X11(randr, XRRDeleteOutputMode);
#undef RECOMP_X11
    }
};
inline const Library &Lib() {
    static const Library library;
    return library;
}

// The errors of our own connection, caught while one of these lives; another connection's (SDL's) go where they went
class Catch {
public:
    explicit Catch(Display *display) {
        s_display = display;
        s_error = 0;
        s_before = Lib().XSetErrorHandler(&Catch::Handle);
    }
    ~Catch() {
        Lib().XSync(s_display, False);
        Lib().XSetErrorHandler(s_before);
        s_display = nullptr;
    }
    Catch(const Catch &) = delete;
    Catch &operator=(const Catch &) = delete;
    // The first error since the last call, or 0
    int Take() {
        Lib().XSync(s_display, False);
        const int error = s_error;
        s_error = 0;
        return error;
    }

private:
    static int Handle(Display *display, XErrorEvent *event) {
        if (display == s_display) {
            s_error = s_error ? s_error : event->error_code;
            return 0;
        }
        return s_before ? s_before(display, event) : 0;
    }
    static inline Display *s_display = nullptr;
    static inline int s_error = 0;
    static inline XErrorHandler s_before = nullptr;
};

class ModeSwitch {
public:
    ModeSwitch() = default;
    ModeSwitch(const ModeSwitch &) = delete;
    ModeSwitch &operator=(const ModeSwitch &) = delete;
    ~ModeSwitch() { Close(); }

    // The screen at the desktop's point (x, y), or the first one lit; what it shows now is kept, to put back
    bool Open(int x, int y, std::string &error) {
        Close();
        const Library &lib = Lib();
        if (!lib.ok) {
            error = "libX11 or libXrandr is missing";
            return false;
        }
        m_display = lib.XOpenDisplay(nullptr);
        if (!m_display) {
            error = "the X server could not be reached";
            return false;
        }
        int event = 0, base = 0, major = 0, minor = 0;
        if (!lib.XRRQueryExtension(m_display, &event, &base) || !lib.XRRQueryVersion(m_display, &major, &minor) ||
            major < 1 || (major == 1 && minor < 3)) {
            error = "the X server has no XRandR 1.3";
            Close();
            return false;
        }
        const int screen = DefaultScreen(m_display);
        m_root = RootWindow(m_display, screen);
        m_screenWidth = DisplayWidth(m_display, screen);
        m_screenHeight = DisplayHeight(m_display, screen);
        m_screenWidthMm = DisplayWidthMM(m_display, screen);
        m_screenHeightMm = DisplayHeightMM(m_display, screen);
        Catch caught(m_display);
        XRRScreenResources *all = lib.XRRGetScreenResourcesCurrent(m_display, m_root);
        for (int pass = 0; all && pass < 2 && !m_crtc; pass++) {
            for (int i = 0; i < all->ncrtc && !m_crtc; i++) {
                XRRCrtcInfo *info = lib.XRRGetCrtcInfo(m_display, all, all->crtcs[i]);
                if (!info) {
                    continue;
                }
                const bool here = x >= info->x && y >= info->y && x < info->x + static_cast<int>(info->width) &&
                                  y < info->y + static_cast<int>(info->height);
                if (info->mode && info->noutput > 0 && (here || pass == 1)) {
                    m_crtc = all->crtcs[i];
                    m_mode = info->mode;
                    m_x = info->x;
                    m_y = info->y;
                    m_rotation = info->rotation;
                    m_outputs.assign(info->outputs, info->outputs + info->noutput);
                }
                lib.XRRFreeCrtcInfo(info);
            }
        }
        if (m_crtc) {
            if (XRROutputInfo *output = lib.XRRGetOutputInfo(m_display, all, m_outputs[0])) {
                m_name = output->name;
                lib.XRRFreeOutputInfo(output);
            }
        }
        if (all) {
            lib.XRRFreeScreenResources(all);
        }
        if (!m_crtc) {
            error = "no screen is lit";
        }
        return m_crtc != 0;
    }
    // Its output's name (DP-1, say)
    const std::string &Name() const { return m_name; }
    bool Made() const { return m_made != 0; }

    // The mode made and put up in place of the one before (the desktop's, or the last one made). false and `error`: the
    // desktop's again
    bool Put(const Timings &timings, std::string &error) {
        const Library &lib = Lib();
        if (!m_display || !m_crtc) {
            error = "no screen";
            return false;
        }
        int leastWidth = 0, leastHeight = 0, mostWidth = 0, mostHeight = 0;
        Catch caught(m_display);
        lib.XRRGetScreenSizeRange(m_display, m_root, &leastWidth, &leastHeight, &mostWidth, &mostHeight);
        if (m_x + static_cast<int>(timings.width) > mostWidth || m_y + static_cast<int>(timings.height) > mostHeight) {
            error = "the desktop can't be made as large as the mode";
            return false;
        }
        // (a name of its own each time: the server takes no two modes of one name)
        std::string name = "recomp-" + std::to_string(timings.width) + "x" + std::to_string(timings.height) + "-" +
                           std::to_string(getpid()) + "-" + std::to_string(++m_count);
        XRRModeInfo info{};
        info.width = timings.width;
        info.height = timings.height;
        info.dotClock = static_cast<unsigned long>(timings.clock);
        info.hSyncStart = timings.hBegin;
        info.hSyncEnd = timings.hEnd;
        info.hTotal = timings.hTotal;
        info.vSyncStart = timings.vBegin;
        info.vSyncEnd = timings.vEnd;
        info.vTotal = timings.vTotal;
        info.name = name.data();
        info.nameLength = static_cast<unsigned>(name.size());
        info.modeFlags = (timings.interlaced ? RR_Interlace : 0) | (timings.doubled ? RR_DoubleScan : 0) |
                         (timings.hPositive ? RR_HSyncPositive : RR_HSyncNegative) |
                         (timings.vPositive ? RR_VSyncPositive : RR_VSyncNegative);
        const RRMode made = lib.XRRCreateMode(m_display, m_root, &info);
        if (caught.Take() || !made) {
            error = "the X server would not make the mode";
            return false;
        }
        for (const RROutput output : m_outputs) {
            lib.XRRAddOutputMode(m_display, output, made);
        }
        if (caught.Take()) {
            error = "the driver would not take the mode for " + m_name;
            Forget(made);
            caught.Take();
            return false;
        }
        const RRMode before = m_made;
        const bool up = Show(caught, made, m_x, m_y, RR_Rotate_0, static_cast<int>(timings.width), static_cast<int>(timings.height), false);
        if (!up) {
            error = "the driver would not show the mode on " + m_name;
            Desktop(caught);
        }
        if (before) {
            Forget(before);
        }
        if (!up) {
            Forget(made);
        }
        m_made = up ? made : 0;
        caught.Take();
        return up;
    }

    // The desktop as it was, the mode made taken away, and the connection closed
    void Close() {
        if (m_display) {
            if (m_made) {
                Catch caught(m_display);
                Desktop(caught);
                Forget(m_made);
                caught.Take();
            }
            Lib().XCloseDisplay(m_display);
        }
        m_display = nullptr;
        m_crtc = 0;
        m_mode = m_made = 0;
        m_outputs.clear();
        m_name.clear();
    }

private:
    void Forget(RRMode mode) {
        for (const RROutput output : m_outputs) {
            Lib().XRRDeleteOutputMode(m_display, output, mode);
        }
        Lib().XRRDestroyMode(m_display, mode);
    }
    void Desktop(Catch &caught) {
        if (!Show(caught, m_mode, m_x, m_y, m_rotation, 0, 0, true)) {
            fprintf(stderr, "full screen: the desktop's mode could not be put back on %s\n", m_name.c_str());
        }
    }
    // The CRTC off, the desktop made the size that holds every screen (or as large as it was, `asBefore`), and the CRTC on
    // again in `mode`; all in one go, the other programs held meanwhile
    bool Show(Catch &caught, RRMode mode, int x, int y, Rotation rotation, int width, int height, bool asBefore) {
        const Library &lib = Lib();
        lib.XGrabServer(m_display);
        // (asked for now: the time of the last change, which it is given back with, changes as modes are added)
        XRRScreenResources *all = lib.XRRGetScreenResourcesCurrent(m_display, m_root);
        bool up = false;
        if (all) {
            int desktopWidth = m_screenWidth, desktopHeight = m_screenHeight;
            int widthMm = m_screenWidthMm, heightMm = m_screenHeightMm;
            if (!asBefore) {
                desktopWidth = x + width;
                desktopHeight = y + height;
                for (int i = 0; i < all->ncrtc; i++) {
                    XRRCrtcInfo *other = all->crtcs[i] == m_crtc ? nullptr : lib.XRRGetCrtcInfo(m_display, all, all->crtcs[i]);
                    if (other && other->mode) {
                        desktopWidth = std::max(desktopWidth, other->x + static_cast<int>(other->width));
                        desktopHeight = std::max(desktopHeight, other->y + static_cast<int>(other->height));
                    }
                    if (other) {
                        lib.XRRFreeCrtcInfo(other);
                    }
                }
                int leastWidth = 0, leastHeight = 0, mostWidth = 0, mostHeight = 0;
                lib.XRRGetScreenSizeRange(m_display, m_root, &leastWidth, &leastHeight, &mostWidth, &mostHeight);
                desktopWidth = std::max(desktopWidth, leastWidth);
                desktopHeight = std::max(desktopHeight, leastHeight);
                // (96 dots an inch, whatever the shape)
                widthMm = static_cast<int>(desktopWidth * 25.4 / 96);
                heightMm = static_cast<int>(desktopHeight * 25.4 / 96);
            }
            lib.XRRSetCrtcConfig(m_display, all, m_crtc, CurrentTime, 0, 0, 0, RR_Rotate_0, nullptr, 0);
            lib.XRRSetScreenSize(m_display, m_root, desktopWidth, desktopHeight, widthMm, heightMm);
            caught.Take();
            const int status = lib.XRRSetCrtcConfig(m_display, all, m_crtc, CurrentTime, x, y, mode, rotation, m_outputs.data(),
                                                    static_cast<int>(m_outputs.size()));
            up = !caught.Take() && status == RRSetConfigSuccess;
            lib.XRRFreeScreenResources(all);
        }
        lib.XUngrabServer(m_display);
        lib.XSync(m_display, False);
        return up;
    }

    Display *m_display = nullptr;
    Window m_root = 0;
    int m_screenWidth = 0, m_screenHeight = 0, m_screenWidthMm = 0, m_screenHeightMm = 0;
    // (the screen, and what it showed)
    RRCrtc m_crtc = 0;
    RRMode m_mode = 0;
    int m_x = 0, m_y = 0;
    Rotation m_rotation = RR_Rotate_0;
    std::vector<RROutput> m_outputs;
    std::string m_name;
    RRMode m_made = 0; // (the mode made, up now; 0: none)
    int m_count = 0;
};

} // namespace recomp::sdl::x11

// (Xlib's macros of everyday words)
#undef None
#undef Bool
#undef Status
#undef Always
#undef Success
