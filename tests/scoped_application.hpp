// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include "svision3/application.hpp"
#include "svision3/platform.hpp"
#include <cstdlib>
#include <string>

inline auto set_test_env(char const *name, char const *value) -> void {
#if defined(_WIN32)
    _putenv_s(name, value ? value : "");
#else
    if (value) {
        setenv(name, value, 1);
    } else {
        unsetenv(name);
    }
#endif
}

// The test runner installs only a DummyPlatformApplication, no Application.
// This creates a real Application on the dummy backend for one test, then
// puts the runner's platform back (~Application clears it).
struct ScopedApplication {
    svision3::PlatformApplication *previous_platform = svision3::detail::current_platform();
    std::string previous_backend =
        std::getenv("SVISION_BACKEND") ? std::getenv("SVISION_BACKEND") : "";
    bool had_backend = std::getenv("SVISION_BACKEND") != nullptr;
    svision3::Application *app = nullptr;

    ScopedApplication() {
        set_test_env("SVISION_BACKEND", "dummy");
        app = new svision3::Application();
    }
    ~ScopedApplication() {
        delete app;
        svision3::detail::set_current_platform(previous_platform);
        set_test_env("SVISION_BACKEND", had_backend ? previous_backend.c_str() : nullptr);
    }
    ScopedApplication(ScopedApplication const &) = delete;
    auto operator=(ScopedApplication const &) -> ScopedApplication & = delete;
};
