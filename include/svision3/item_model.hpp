// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include "svision3/xdg_image_loader.hpp"
#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace svision3 {

class ItemModel {
  public:
    virtual ~ItemModel() = default;

    virtual size_t row_count() const = 0;
    virtual size_t column_count() const { return 1; }
    virtual std::string cell_text(size_t row, size_t col) const = 0;
    virtual std::string header_text(size_t col) const { return {}; }
    virtual Icon icon_at(size_t row, size_t col, int size) const { return nullptr; }
    virtual std::string tooltip(size_t row) const { return cell_text(row, 0); }

    std::function<void()> on_data_changed;
};

class StringListModel : public ItemModel {
  public:
    explicit StringListModel(std::vector<std::string> items = {});

    size_t row_count() const override { return items_.size(); }
    std::string cell_text(size_t row, size_t col) const override;

    void set_items(std::vector<std::string> items);
    void append(std::string item);
    void remove(size_t index);

  private:
    std::vector<std::string> items_;
};

class StringTableModel : public ItemModel {
  public:
    explicit StringTableModel(std::vector<std::string> headers = {},
                              std::vector<std::vector<std::string>> rows = {});

    size_t row_count() const override { return rows_.size(); }
    size_t column_count() const override { return headers_.size(); }
    std::string cell_text(size_t row, size_t col) const override;
    std::string header_text(size_t col) const override;

    void set_data(std::vector<std::string> headers, std::vector<std::vector<std::string>> rows);
    void append_row(std::vector<std::string> row);
    void remove_row(size_t index);

  private:
    std::vector<std::string> headers_;
    std::vector<std::vector<std::string>> rows_;
};

struct StandardIconItem {
    std::string text;
    std::string tooltip_text;
    std::string icon_name;
    std::string icon_category;
    mutable Icon cached_icon;
    mutable int cached_size = -1;
};

class StandardIconModel : public ItemModel {
  public:
    explicit StandardIconModel(std::vector<StandardIconItem> items = {});

    size_t row_count() const override { return items_.size(); }
    std::string cell_text(size_t row, size_t col) const override;
    std::string tooltip(size_t row) const override;
    Icon icon_at(size_t row, size_t col, int size) const override;

    void set_items(std::vector<StandardIconItem> items);
    void append(StandardIconItem item);

  private:
    std::vector<StandardIconItem> items_;
};

// An ItemModel that shows the rows of a source model that a predicate accepts. The base class
// keeps the row mapping, the background run and the change notifications; a subclass decides
// what is accepted by overriding snapshot().
//
// A subclass must call refresh() at the end of its constructor, once its own rules are set:
// the base constructor cannot call snapshot(), because the subclass is not built yet.
class ItemFilter : public ItemModel, public std::enable_shared_from_this<ItemFilter> {
  public:
    // Decides whether one source row is shown. A background run calls a copy of it on a worker
    // thread, so it must hold its own copies of the rules and not refer to the filter object.
    using Predicate = std::function<bool(ItemModel const &source, size_t row)>;

    explicit ItemFilter(std::shared_ptr<ItemModel> source);
    ~ItemFilter() override;

    size_t row_count() const override { return indices_.size(); }
    size_t column_count() const override { return source_ ? source_->column_count() : 0; }
    std::string cell_text(size_t row, size_t col) const override;
    std::string header_text(size_t col) const override;
    Icon icon_at(size_t row, size_t col, int size) const override;
    std::string tooltip(size_t row) const override;

    std::optional<size_t> source_index(size_t filtered_index) const;

    // Runs the predicate again over the source. Call after the rules change. Fires
    // on_data_changed when the result is ready (at once, or on the main thread after a
    // background run).
    void refresh();

    void set_simulated_delay_ms(int ms) { delay_per_item_ms_ = ms; }
    std::function<void(float progress)> on_progress;

  protected:
    // Copies the current rules into a predicate. Called on the main thread.
    virtual Predicate snapshot() const = 0;

    std::shared_ptr<ItemModel> const &source() const { return source_; }

  private:
    void rebuild_sync();
    void rebuild_async();

    std::shared_ptr<ItemModel> source_;
    std::vector<size_t> indices_;
    std::shared_ptr<std::atomic<int>> generation_ = std::make_shared<std::atomic<int>>(0);
    int delay_per_item_ms_ = 0;
};

// Shows the rows whose first column contains the text, ignoring case. An empty text shows all.
class FilterAdapter : public ItemFilter {
  public:
    explicit FilterAdapter(std::shared_ptr<ItemModel> source);

    void set_filter(std::string const &filter);
    std::string const &filter() const { return filter_; }

  protected:
    Predicate snapshot() const override;

  private:
    std::string filter_;
};

} // namespace svision3
