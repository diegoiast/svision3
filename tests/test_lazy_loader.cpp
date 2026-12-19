// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

// The platform made its image loaders on first use with an unlocked
// "if (!loader_) loader_ = ...", so a worker thread decoding an image while the
// UI thread loaded its first icon could make two loaders, or read one half
// assigned.

#include "svision3/platform.hpp"
#include "svision3/platform/dummy_platform.hpp"
#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <filesystem>
#include <latch>
#include <thread>
#include <vector>

using namespace svision3;

namespace {

constexpr auto thread_count = 16;

// Runs `work(i)` on thread_count threads released at the same moment, so they
// all reach the first check together.
template <typename Work>
auto run_together(Work work) -> void {
    auto start = std::latch{thread_count};
    auto threads = std::vector<std::jthread>{};
    for (auto i = 0; i < thread_count; i++) {
        threads.emplace_back([&, i] {
            start.arrive_and_wait();
            work(i);
        });
    }
}

} // namespace

TEST_CASE("LazyShared makes its object once when threads race for it", "[platform][threads]") {
    auto lazy = detail::LazyShared<int>{};
    auto made = std::atomic<int>{0};
    auto results = std::vector<std::shared_ptr<int>>(thread_count);

    run_together([&](int i) {
        results[i] = lazy.get([&] {
            made++;
            // Widen the window in which a second thread could slip past the checks.
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            return std::make_shared<int>(42);
        });
    });

    REQUIRE(made == 1);
    for (auto const &r : results) {
        REQUIRE(r);
        REQUIRE(r == results[0]);
    }
}

TEST_CASE("Image loaders can be fetched and used from many threads", "[platform][threads]") {
    auto platform = DummyPlatformApplication{};
    auto images = std::vector<std::shared_ptr<ImageLoaderInterface>>(thread_count);
    auto svgs = std::vector<std::shared_ptr<SVGLoaderInterface>>(thread_count);

    run_together([&](int i) {
        images[i] = platform.get_image_loader();
        svgs[i] = platform.get_svg_loader();
    });
    for (auto i = 0; i < thread_count; i++) {
        REQUIRE(images[i]);
        REQUIRE(images[i] == images[0]);
        REQUIRE(svgs[i]);
        REQUIRE(svgs[i] == svgs[0]);
    }

    // Decoding off the UI thread: every thread reads the same PNG with the
    // shared loader, and SVG markup with the shared SVG loader.
    auto png = std::filesystem::temp_directory_path() / "svision3_lazy_loader_test.png";
    auto source = ImageData{};
    source.width = 4;
    source.height = 3;
    source.format = PixelFormat::RGBA;
    source.pixels.assign(static_cast<size_t>(4 * 3 * 4), 200);
    REQUIRE(images[0]->save(source, png.string()));

    auto svg = std::string{
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="8" height="5"><rect width="8" height="5" fill="red"/></svg>)"};
    auto decoded = std::atomic<int>{0};
    run_together([&](int) {
        auto img = platform.get_image_loader()->load(png.string());
        auto vec = platform.get_svg_loader()->load_svg_from_memory(
            reinterpret_cast<uint8_t const *>(svg.data()), svg.size(), 0, 0);
        if (img && img->width == 4 && img->height == 3 && vec && vec->width == 8 &&
            vec->height == 5) {
            decoded++;
        }
    });
    std::filesystem::remove(png);
    REQUIRE(decoded == thread_count);
}
