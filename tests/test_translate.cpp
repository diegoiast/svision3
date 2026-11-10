// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include <catch2/catch_test_macros.hpp>

#include "i18n/catalog.hpp"
#include "i18n/translate.hpp"

#include <memory>
#include <string>

namespace {

auto make_catalog(std::string const &po) -> std::shared_ptr<i18n::Catalog> {
    auto catalog = std::make_shared<i18n::Catalog>();
    catalog->load_string(po);
    return catalog;
}

} // namespace

TEST_CASE("current_language normalizes locale codes", "[i18n][translate]") {
    i18n::set_language("fr_FR.UTF-8");
    REQUIRE(i18n::current_language() == "fr");

    i18n::set_language("C");
    REQUIRE(i18n::current_language().empty());
    REQUIRE(i18n::tr("Save") == "Save");

    i18n::set_language("POSIX");
    REQUIRE(i18n::current_language().empty());

    i18n::set_language("");
    REQUIRE(i18n::current_language().empty());
}

TEST_CASE("app catalog translates a language the library does not ship", "[i18n][translate]") {
    auto catalog = make_catalog(R"po(
msgid ""
msgstr ""
"Language: xx\n"

msgid "test.translate.app-only"
msgstr "app-only"
)po");
    REQUIRE_FALSE(catalog->empty());

    i18n::set_language("xx");
    REQUIRE(i18n::current_language() == "xx");
    REQUIRE(i18n::tr("test.translate.app-only") == "test.translate.app-only");

    i18n::add_catalog(catalog);
    REQUIRE(i18n::tr("test.translate.app-only") == "app-only");

    // App catalogs survive a language switch, so an app can keep supplying a
    // language the library has no catalog for.
    i18n::set_language("fr");
    REQUIRE(i18n::tr("test.translate.app-only") == "test.translate.app-only");
    i18n::set_language("xx");
    REQUIRE(i18n::tr("test.translate.app-only") == "app-only");
}

TEST_CASE("app catalog overrides the library catalog", "[i18n][translate]") {
    auto catalog = make_catalog(R"po(
msgid ""
msgstr ""
"Language: fr\n"

msgid "Save"
msgstr "Sauvegarder (application)"
)po");

    i18n::set_language("fr");
    // The library catalog translates "Save" itself; the app catalog must win.
    REQUIRE(i18n::tr("Save") == "Enregistrer");

    i18n::add_catalog(catalog);
    REQUIRE(i18n::tr("Save") == "Sauvegarder (application)");
}

TEST_CASE("newest app catalog wins", "[i18n][translate]") {
    auto first = make_catalog(R"po(
msgid ""
msgstr ""
"Language: fr\n"

msgid "test.translate.newest"
msgstr "premier"
)po");
    auto second = make_catalog(R"po(
msgid ""
msgstr ""
"Language: fr\n"

msgid "test.translate.newest"
msgstr "second"
)po");

    i18n::set_language("fr");
    i18n::add_catalog(first);
    REQUIRE(i18n::tr("test.translate.newest") == "premier");

    i18n::add_catalog(second);
    REQUIRE(i18n::tr("test.translate.newest") == "second");
}

TEST_CASE("app catalogs only apply to their own language", "[i18n][translate]") {
    auto french = make_catalog(R"po(
msgid ""
msgstr ""
"Language: fr\n"

msgid "test.translate.language-isolation"
msgstr "français"
)po");

    i18n::set_language("es");
    i18n::add_catalog(french);
    REQUIRE(i18n::tr("test.translate.language-isolation") == "test.translate.language-isolation");

    i18n::set_language("fr");
    REQUIRE(i18n::tr("test.translate.language-isolation") == "français");
}
