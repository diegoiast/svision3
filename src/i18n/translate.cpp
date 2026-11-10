// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "i18n/translate.hpp"
#include "i18n/builtin.hpp"
#include "i18n/catalog.hpp"

#include <cctype>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <vector>

namespace i18n {
namespace {

std::mutex catalog_mutex;
std::shared_ptr<const Catalog> active_catalog;
std::vector<std::shared_ptr<const Catalog>> app_catalogs;
std::string active_language;
bool language_selected = false;

// Strips the territory, encoding and modifier from a locale-style code:
// "fr_FR.UTF-8" and "fr_CA" both become "fr".
auto normalize_language(std::string_view lang) -> std::string {
    auto end = lang.find_first_of("._@");
    if (end != std::string_view::npos) {
        lang = lang.substr(0, end);
    }

    std::string code;
    code.reserve(lang.size());
    for (auto c : lang) {
        code.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return code;
}

auto is_disabled_language(std::string_view code) -> bool {
    return code.empty() || code == "c" || code == "posix";
}

} // namespace

void set_language(std::string_view lang) {
    auto code = normalize_language(lang);
    if (is_disabled_language(code)) {
        code.clear();
    }

    std::shared_ptr<const Catalog> next;
    if (!code.empty()) {
        auto data = builtin::get(code);
        if (!data.empty()) {
            auto catalog = std::make_shared<Catalog>();
            if (catalog->load_string(data)) {
                next = std::move(catalog);
            }
        }
    }

    std::lock_guard lock(catalog_mutex);
    active_catalog = std::move(next);
    active_language = std::move(code);
    language_selected = true;
}

void init() {
    {
        std::lock_guard lock(catalog_mutex);
        if (language_selected) {
            return;
        }
    }

    for (auto const *name : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
        auto value = std::getenv(name);
        if (value != nullptr && *value != '\0') {
            set_language(value);
            return;
        }
    }

    set_language({});
}

auto current_language() -> std::string {
    std::lock_guard lock(catalog_mutex);
    return active_language;
}

void add_catalog(std::shared_ptr<const Catalog> catalog) {
    if (!catalog) {
        return;
    }
    std::lock_guard lock(catalog_mutex);
    app_catalogs.push_back(std::move(catalog));
}

auto load_catalog(std::string const &path) -> bool {
    auto catalog = std::make_shared<Catalog>();
    if (!catalog->load(path)) {
        return false;
    }
    add_catalog(std::move(catalog));
    return true;
}

auto tr(std::string_view msgid, std::string_view context) -> std::string {
    std::shared_ptr<const Catalog> builtin_catalog;
    std::vector<std::shared_ptr<const Catalog>> apps;
    std::string language;
    {
        std::lock_guard lock(catalog_mutex);
        builtin_catalog = active_catalog;
        apps = app_catalogs;
        language = active_language;
    }

    // Only catalogs for the selected language apply, so switching language at
    // runtime never leaks translations from a previously registered catalog.
    // Newest application catalog wins, so an app can override an earlier one.
    for (auto it = apps.rbegin(); it != apps.rend(); ++it) {
        auto const &catalog = *it;
        if (!catalog) {
            continue;
        }
        auto catalog_language = normalize_language(catalog->language());
        if (!catalog_language.empty() && catalog_language != language) {
            continue;
        }
        auto translated = catalog->lookup(msgid, context);
        if (translated != msgid) {
            return std::string(translated);
        }
    }

    if (builtin_catalog) {
        return std::string(builtin_catalog->lookup(msgid, context));
    }
    return std::string(msgid);
}

} // namespace i18n
