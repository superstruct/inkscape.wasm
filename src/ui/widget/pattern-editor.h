// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * Pattern editor widget for "Fill and Stroke" dialog
 *
 * Copyright (C) 2022 Michael Kowalski
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_PATTERN_EDITOR_H
#define SEEN_PATTERN_EDITOR_H

#include "pattern-manager.h"
#include "ink-property-grid.h"
#include "ink-spin-button.h"
#include "ui/operation-blocker.h"
#include "ui/widget/color-picker.h"

namespace Gtk {
class Builder;
class Button;
class CheckButton;
class ComboBoxText;
class Entry;
class FlowBox;
class Grid;
class Label;
class Paned;
class Scale;
class SearchEntry2;
class SpinButton;
class TreeModel;
} // namespace Gtk

class SPDocument;
class ColorPicker;

namespace Inkscape::Colors {
class Color;
}

namespace Inkscape::UI::Widget {

class PatternEditor : public Gtk::Box {
public:
    PatternEditor(const char* prefs, PatternManager& manager);

    // pass current document to extract patterns
    void set_document(SPDocument* document);
    // set the selected pattern
    void set_selected(SPPattern* pattern);
    // selected pattern ID if any plus stock pattern collection document (or null)
    std::pair<std::string, SPDocument*> get_selected();
    // get the selected pattern ID from a list of current document patterns
    std::string get_selected_doc_pattern();
    // get the selected pattern ID and its stock document from a list of stock patterns
    std::pair<std::string, SPDocument*> get_selected_stock_pattern();
    // and its color
    std::optional<Colors::Color> get_selected_color();
    // return combined scale and rotation
    Geom::Affine get_selected_transform();
    // return pattern offset
    Geom::Point get_selected_offset();
    // is scale uniform?
    bool is_selected_scale_uniform();
    // return gap size for pattern tiles
    Geom::Scale get_selected_gap();
    // get pattern label
    Glib::ustring get_label();

    Gtk::Grid& get_input_grid(){return _input_grid;};


private:
    sigc::signal<void ()> _signal_changed;
    sigc::signal<void (Colors::Color const &)> _signal_color_changed;
    sigc::signal<void ()> _signal_edit;

public:
    decltype(_signal_changed) signal_changed() const { return _signal_changed; }
    decltype(_signal_color_changed) signal_color_changed() const { return _signal_color_changed; }
    decltype(_signal_edit) signal_edit() const { return _signal_edit; }

private:
    void bind_store(Gtk::FlowBox& list, PatternStore& store);
    void update_store(const std::vector<Glib::RefPtr<PatternItem>>& list, Gtk::FlowBox& gallery, PatternStore& store);
    Glib::RefPtr<PatternItem> get_active(Gtk::FlowBox& gallery, PatternStore& pat);
    std::pair<Glib::RefPtr<PatternItem>, SPDocument*> get_active();
    void set_active(Gtk::FlowBox& gallery, PatternStore& pat, Glib::RefPtr<PatternItem> item);
    void update_widgets_from_pattern(Glib::RefPtr<PatternItem>& pattern);
    void update_scale_link();
    void update_ui(Glib::RefPtr<PatternItem> pattern);
    std::vector<Glib::RefPtr<PatternItem>> update_doc_pattern_list(SPDocument* document);
    void set_stock_patterns(const std::vector<SPPattern*>& patterns);
    void select_pattern_set(int index);
    void apply_filter(bool stock);
    void update_pattern_tiles();
    void draw_preview(const Cairo::RefPtr<Cairo::Context>& ctx, int width, int height);
    void on_map() override;
    void initial_select();

    Glib::RefPtr<Gtk::Builder> _builder;
    Gtk::Paned& _paned;
    Gtk::Grid& _input_grid;
    InkSpinButton& _offset_x;
    InkSpinButton& _offset_y;
    InkSpinButton& _scale_x;
    InkSpinButton& _scale_y;
    InkSpinButton& _angle_btn;
    InkSpinButton& _gap_x_spin;
    InkSpinButton& _gap_y_spin;
    Gtk::Button& _edit_btn;
    Gtk::Button& _link_scale;
    Gtk::DrawingArea& _preview;
    Gtk::FlowBox& _doc_gallery;
    Gtk::FlowBox& _stock_gallery;
    Gtk::Entry& _name_box;
    Gtk::ComboBoxText& _combo_set;
    Gtk::SearchEntry2& _search_box;
    Gtk::Scale& _tile_slider;
    Gtk::CheckButton& _show_names;
    Glib::RefPtr<Gtk::TreeModel> _categories;
    bool _scale_linked = true;
    Glib::ustring _prefs;
    PatternStore _doc_pattern_store;
    PatternStore _stock_pattern_store;
    ColorPicker& _color_picker;
    OperationBlocker _update;
    std::unordered_map<std::string, Glib::RefPtr<PatternItem>> _cached_items; // cached current document patterns
    Inkscape::PatternManager& _manager;
    Glib::ustring _filter_text;
    int _tile_size = 0;
    SPDocument* _current_document = nullptr;
    InkPropertyGrid _main;
    // pattern being currently edited: id for a root pattern, and link id of a pattern with href set
    // plus current translation offset, so we can preserve it
    struct { Glib::ustring id; Glib::ustring link_id; Geom::Point offset; } _current_pattern;
    bool _initial_selection_done = false;
};

} // namespace Inkscape::UI::Widget

#endif // SEEN_PATTERN_EDITOR_H

/*
  Local Variables:
  mode:c++
  c-file-style:"stroustrup"
  c-file-offsets:((innamespace . 0)(inline-open . 0)(case-label . +))
  indent-tabs-mode:nil
  fill-column:99
  End:
*/
// vim:filetype=cpp:expandtab:shiftwidth=4:tabstop=8:softtabstop=4:fileencoding=utf-8:textwidth=99:
