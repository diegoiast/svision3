// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include <memory>
#include <string>
#include <string_view>

namespace i18n {

class Catalog;

// Selects the language used by tr(). Accepts locale-style codes such as
// "fr_FR.UTF-8"; an empty, "C" or "POSIX" language disables translation.
// Application catalogs added with add_catalog() are kept, so an app can
// translate languages the library itself does not ship.
void set_language(std::string_view lang);

// Selects the language from LC_ALL, LC_MESSAGES or LANG. Does nothing when a
// language was already selected explicitly.
void init();

// Returns the normalized language selected by set_language()/init(), or an
// empty string when translation is disabled.
auto current_language() -> std::string;

// Registers an application-owned catalog. Application catalogs take precedence
// over the library catalog, and stay registered across set_language() calls.
// Call this after the language is known and before creating widgets.
void add_catalog(std::shared_ptr<const Catalog> catalog);

// Loads a .po file and registers it as an application catalog. Returns false
// when the file cannot be read or parsed.
auto load_catalog(std::string const &path) -> bool;

// Translates a message id using the selected language, falling back to the
// message id itself. Application catalogs are searched before the library
// catalog. The optional context disambiguates identical message ids used in
// different places (e.g. "Open" as a verb versus an adjective).
auto tr(std::string_view msgid, std::string_view context = {}) -> std::string;

} // namespace i18n

// Marks a user-visible string for translation. The optional second argument
// supplies a context for the message id.
#define _(msgid, ...) ::i18n::tr(msgid __VA_OPT__(, ) __VA_ARGS__)
