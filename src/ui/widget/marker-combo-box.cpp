// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Combobox for selecting dash patterns - implementation.
 */
/* Author:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   bulia byak <buliabyak@users.sf.net>
 *   Maximilian Albert <maximilian.albert@gmail.com>
 *
 * Copyright (C) 2002 Lauris Kaplinski
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "marker-combo-box.h"

#include <cairo.h>
#include <chrono>
#include <optional>
#include <sstream>
#include <utility>
#include <gtkmm/binlayout.h>
#include <glibmm/i18n.h>
#include <glibmm/main.h>
#include <gtkmm/binlayout.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/flowbox.h>
#include <gtkmm/grid.h>
#include <gtkmm/image.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/picture.h>
#include <gtkmm/togglebutton.h>
#include <gtkmm/window.h>

#include "helper/stock-items.h"
#include "io/resource.h"
#include "object/sp-defs.h"
#include "object/sp-marker-loc.h"
#include "object/sp-marker.h"
#include "object/sp-root.h"
#include "svg/css-ostringstream.h"
#include "ui/builder-utils.h"
#include "ui/svg-renderer.h"
#include "ui/util.h"
#include "ui/widget/size-reporter.h"
#include "util/object-renderer.h"
#include "util/static-doc.h"

#define noTIMING_INFO 1;

using Inkscape::UI::get_widget;
using Inkscape::UI::create_builder;

// size of marker image in a list
static constexpr int ITEM_WIDTH  = 35;
static constexpr int ITEM_HEIGHT = 28;

namespace Inkscape::UI::Widget {

// separator for FlowBox widget
static cairo_surface_t* create_separator(double alpha, int width, int height, int device_scale, int location) {
    width *= device_scale;
    height *= device_scale;
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* ctx = cairo_create(surface);
    if (device_scale & 1) { // pixel grid fitting
        cairo_matrix_t transform;
        cairo_matrix_init(&transform, 1, 0, 0, 1, 0.5, 0.5);
        cairo_set_matrix(ctx, &transform);
    }
    auto x = 0.0;
    cairo_set_source_rgba(ctx, 0.5, 0.5, 0.5, alpha);
    auto mid = height / 2;
    cairo_move_to(ctx, x, mid);
    cairo_line_to(ctx, x + width, mid);
    auto stroke = 2.0 * device_scale;
    cairo_set_line_width(ctx, stroke);
    cairo_stroke(ctx);
    auto h = 5 * device_scale;
    if (location == SP_MARKER_LOC_START) {
        cairo_move_to(ctx, x + stroke / 2, mid - h);
        cairo_line_to(ctx, x + stroke / 2, mid + h);
        cairo_stroke(ctx);
    }
    else if (location == SP_MARKER_LOC_END) {
        cairo_move_to(ctx, x + width - stroke / 2, mid - h);
        cairo_line_to(ctx, x + width - stroke / 2, mid + h);
        cairo_stroke(ctx);
    }
    cairo_surface_flush(surface);
    cairo_surface_set_device_scale(surface, device_scale, device_scale);
    return surface;
}

// empty images; "no marker" for start/middle/end markers
static std::map<int, Cairo::RefPtr<Cairo::Surface>> g_image_none;
// error extracting/rendering marker; "bad marker"
static Cairo::RefPtr<Cairo::Surface> g_bad_marker;

Glib::ustring get_attrib(SPMarker* marker, const char* attrib) {
    auto value = marker->getAttribute(attrib);
    return value ? value : "";
}

double get_attrib_num(SPMarker* marker, const char* attrib, double default_value = 0) {
    auto val = get_attrib(marker, attrib);
    return val.empty() ? default_value : strtod(val.c_str(), nullptr);
}

MarkerComboBox::MarkerComboBox(Glib::ustring id, int l) :
    Glib::ObjectBase{"MarkerComboBox"},
    WidgetVfuncsClassInit{},
    Gtk::Box{},
    _combo_id(std::move(id)),
    _loc(l),
    _builder(create_builder("marker-popup.glade")),
    _marker_list(get_widget<Gtk::FlowBox>(_builder, "flowbox")),
    _preview(get_widget<Gtk::Picture>(_builder, "preview")),
    _marker_name(get_widget<Gtk::Label>(_builder, "marker-id")),
    _link_scale(get_widget<Gtk::Button>(_builder, "link-scale")),
    _scale_x(get_widget<InkSpinButton>(_builder, "scale-x")),
    _scale_y(get_widget<InkSpinButton>(_builder, "scale-y")),
    _scale_with_stroke(get_widget<Gtk::CheckButton>(_builder, "scale-with-stroke")),
    _menu_btn(get_widget<Gtk::MenuButton>(_builder, "menu-btn")),
    _angle_btn(get_widget<InkSpinButton>(_builder, "angle")),
    _offset_x(get_widget<InkSpinButton>(_builder, "offset-x")),
    _offset_y(get_widget<InkSpinButton>(_builder, "offset-y")),
    _marker_alpha(get_widget<InkSpinButton>(_builder, "alpha")),
    _orient_auto_rev(get_widget<Gtk::ToggleButton>(_builder, "orient-auto-rev")),
    _orient_auto(get_widget<Gtk::ToggleButton>(_builder, "orient-auto")),
    _orient_angle(get_widget<Gtk::ToggleButton>(_builder, "orient-angle")),
    _orient_flip_horz(get_widget<Gtk::Button>(_builder, "btn-horz-flip")),
    _current_img(get_widget<Gtk::Picture>(_builder, "current-img")),
    _edit_marker(get_widget<Gtk::Button>(_builder, "edit-marker")),
    _recolorButtonTriger_1(Gtk::make_managed<Gtk::Button>()),
    _recolorArtWdgt_1(Gtk::make_managed<RecolorArt>()),
    _recolorPopOver_1(Gtk::make_managed<Gtk::Popover>())
{
    auto& input_grid = get_widget<Gtk::Grid>(_builder, "input-grid");
    _widgets = reparent_properties(input_grid, _grid, true, false, 1);
    get_widget<Gtk::Box>(_builder, "main-box").append(_grid);
    input_grid.set_visible(false);

    // override picture's size reporting and rely on widget size instead of using texture dimensions;
    // texture has no density metadata, so it cannot be used to calculate widget's natural size
    _current_img.set_layout_manager(Gtk::BinLayout::create());

    _background_color = 0x808080ff;
    _foreground_color = 0x808080ff;

    if (!g_image_none[_loc]) {
        auto device_scale = get_scale_factor();
        g_image_none[_loc] = Cairo::RefPtr<Cairo::Surface>(new Cairo::Surface(create_separator(1, ITEM_WIDTH, ITEM_HEIGHT, device_scale, _loc)));
    }

    if (!g_bad_marker) {
        auto path = Inkscape::IO::Resource::get_filename(Inkscape::IO::Resource::UIS, "bad-marker.svg");
        Inkscape::svg_renderer renderer(path.c_str());
        g_bad_marker = renderer.render_surface(1.0);
    }

    prepend(_menu_btn);
    if (_loc == SP_MARKER_LOC_START) {
        set_tooltip_text(_("Start marker is drawn on the first node of a path"));
    }
    else if (_loc == SP_MARKER_LOC_MID) {
        set_tooltip_text(_("Middle markers are drawn on every node of the path except the first and last nodes"));
    }
    else if (_loc == SP_MARKER_LOC_END) {
        set_tooltip_text(_("End marker is drawn on the last node of a path"));
    }

    auto lm = SizeReporter::create();
    _preview.set_layout_manager(lm);
    lm->resized.connect([this] {
        // refresh after the preview widget has been finally resized/expanded
        if (_preview_no_alloc) update_preview(find_marker_item(get_current()));
    });

    _marker_store = Gio::ListStore<MarkerItem>::create();
    _marker_list.bind_list_store(_marker_store, [this](const Glib::RefPtr<MarkerItem>& item){
        auto const image = Gtk::make_managed<Gtk::Picture>(to_texture(item->pix));
        image->set_content_fit(Gtk::ContentFit::SCALE_DOWN);
        image->set_layout_manager(Gtk::BinLayout::create());
        auto const box = Gtk::make_managed<Gtk::FlowBoxChild>();
        box->set_child(*image);
        image->set_size_request(item->width, item->height);
        box->add_css_class("marker-item-box");
        _widgets_to_markers[image] = item;
        box->set_size_request(item->width, item->height);
        // removing the ability to focus from all items to prevent crash when user edits "Offset Y" and presses a tab key
        // to move to the next widget; not ideal, as it limits navigation, but lesser evil
        box->set_focusable(false);
        Glib::ustring tip = item->stock ? _("Stock marker:") : _("Document marker:");
        box->set_tooltip_text(tip + "\n" + item->label);
        return box;
    });

    _sandbox = Inkscape::ink_markers_preview_doc(_combo_id);

    set_sensitive(true);

    _marker_list.signal_selected_children_changed().connect([this]{
        auto item = get_active();
        if (!item && !_marker_list.get_selected_children().empty()) {
            _marker_list.unselect_all();
        }
    });

    _marker_list.signal_child_activated().connect([this](Gtk::FlowBoxChild* box){
        if (box->get_sensitive()) _signal_changed.emit();
    });

    auto set_orient = [this](bool enable_angle, const char* value) {
        if (_update.pending()) return;
        _angle_btn.set_sensitive(enable_angle);
        sp_marker_set_orient(get_current(), value);
    };
    _orient_auto_rev.signal_toggled().connect([=]{ set_orient(false, "auto-start-reverse"); });
    _orient_auto.signal_toggled().connect([=]    { set_orient(false, "auto"); });
    _orient_angle.signal_toggled().connect([=, this] {
        Inkscape::CSSOStringStream os;
        os << _angle_btn.get_value();
        set_orient(true, os.str().c_str());
    });
    _orient_flip_horz.signal_clicked().connect([this]()  { sp_marker_flip_horizontally(get_current()); });

    _angle_btn.signal_value_changed().connect([this](auto angle) {
        if (_update.pending() || !_angle_btn.is_sensitive()) return;
        Inkscape::CSSOStringStream os;
        os << angle;
        sp_marker_set_orient(get_current(), os.str().c_str());
    });

    auto set_scale = [this](bool changeWidth) {
        if (_update.pending()) return;

        if (auto marker = get_current()) {
            auto sx = _scale_x.get_value();
            auto sy = _scale_y.get_value();
            auto width  = get_attrib_num(marker, "markerWidth");
            auto height = get_attrib_num(marker, "markerHeight");
            if (_scale_linked && width > 0.0 && height > 0.0) {
                auto scoped(_update.block());
                if (changeWidth) {
                    // scale height proportionally
                    sy = height * (sx / width);
                    _scale_y.set_value(sy);
                }
                else {
                    // scale width proportionally
                    sx = width * (sy / height);
                    _scale_x.set_value(sx);
                }
            }
            sp_marker_set_size(marker, sx, sy);
        }
    };

    // delay setting scale to idle time; if invoked by focus change due to new marker selection,
    // it leads to marker list rebuild and apparent flowbox content corruption
    auto idle_set_scale = [=, this](bool changeWidth) {
        if (_update.pending()) return;

        if (auto orig_marker = get_current()) {
            _idle = Glib::signal_idle().connect([=, this]{
                if (auto marker = get_current()) {
                    if (marker == orig_marker) {
                        set_scale(changeWidth);
                    }
                }
                return false; // don't call again
            });
        }
    };

    _link_scale.signal_clicked().connect([this]{
        if (_update.pending()) return;
        _scale_linked = !_scale_linked;
        sp_marker_set_uniform_scale(get_current(), _scale_linked);
        update_scale_link();
    });

    _scale_x.signal_value_changed().connect([=](auto) { idle_set_scale(true); });
    _scale_y.signal_value_changed().connect([=](auto) { idle_set_scale(false); });

    _scale_with_stroke.signal_toggled().connect([this]{
        if (_update.pending()) return;
        sp_marker_scale_with_stroke(get_current(), _scale_with_stroke.get_active());
    });

    auto set_offset = [this]{
        if (_update.pending()) return;
        sp_marker_set_offset(get_current(), _offset_x.get_value(), _offset_y.get_value());
    };
    _offset_x.signal_value_changed().connect([=](auto) { set_offset(); });
    _offset_y.signal_value_changed().connect([=](auto) { set_offset(); });

    _marker_alpha.signal_value_changed().connect([this](double alpha) {
        if (_update.pending()) return;
        // change opacity
        sp_marker_set_opacity(get_current(), alpha);
    });
    // request to edit marker on canvas; close the popup to get it out of the way and call marker edit tool
    _edit_marker.signal_clicked().connect([this]{ _menu_btn.get_popover()->popdown(); _signal_edit(); });
    // clear marker - unassign it
    get_widget<Gtk::Button>(_builder, "clear-marker").signal_clicked().connect([this] {
        _marker_list.unselect_all();
        _signal_changed.emit();
    });

    // before showing popover refresh marker attributes
    _menu_btn.get_popover()->signal_show().connect([this]{
        if (!_is_up_to_date) {
            refresh_after_markers_modified();
        }
        update_ui(get_current(), false);
    }, false);

    update_scale_link();
    _current_img.set_paintable(to_texture(g_image_none[_loc]));

    setupRecolorButton(_recolorButtonTriger_1, _recolorPopOver_1, _recolorArtWdgt_1);    
    _grid.add_full_row(_recolorButtonTriger_1);
    _recolorButtonTriger_1->signal_clicked().connect([this]() {
        _recolorPopOver_1->popup();
        _recolorArtWdgt_1->performUpdate();
    });
    _recolorButtonTriger_1->hide();
    set_visible(true);
}

void MarkerComboBox::update_widgets_from_marker(SPMarker* marker) {
    _widgets.set_sensitive(marker != nullptr);

    if (marker) {
        _scale_x.set_value(get_attrib_num(marker, "markerWidth"));
        _scale_y.set_value(get_attrib_num(marker, "markerHeight"));
        auto units = get_attrib(marker, "markerUnits");
        _scale_with_stroke.set_active(units == "strokeWidth" || units == "");
        auto aspect = get_attrib(marker, "preserveAspectRatio");
        _scale_linked = aspect != "none";
        update_scale_link();
    // marker->setAttribute("markerUnits", scale_with_stroke ? "strokeWidth" : "userSpaceOnUse");
        _offset_x.set_value(get_attrib_num(marker, "refX"));
        _offset_y.set_value(get_attrib_num(marker, "refY"));
        _marker_alpha.set_value(get_attrib_num(marker, "fill-opacity", 100.0));
        auto orient = get_attrib(marker, "orient");

        // try parsing as a number
        _angle_btn.set_value(strtod(orient.c_str(), nullptr));
        if (orient == "auto-start-reverse") {
            _orient_auto_rev.set_active();
            _angle_btn.set_sensitive(false);
        }
        else if (orient == "auto") {
            _orient_auto.set_active();
            _angle_btn.set_sensitive(false);
        }
        else {
            _orient_angle.set_active();
            _angle_btn.set_sensitive(true);
        }
        _recolorButtonTriger_1->show();

    }else
     _recolorButtonTriger_1->hide();
}

void MarkerComboBox::update_scale_link() {
    _link_scale.set_icon_name(_scale_linked ? "entries-linked-symbolic" : "entries-unlinked-symbolic");
}

// update marker image inside the menu button
void MarkerComboBox::update_menu_btn(Glib::RefPtr<MarkerItem> marker) {
    _current_img.set_paintable(to_texture(marker ? marker->pix : g_image_none[_loc]));
}

// update the marker preview image in the popover panel
void MarkerComboBox::update_preview(Glib::RefPtr<MarkerItem> item) {
    Cairo::RefPtr<Cairo::Surface> surface;
    Glib::ustring label;

    if (!item) {
        // TRANSLATORS: None - no marker selected for a path
        label = _("None");
    }

    if (item && item->source && !item->id.empty()) {
        Inkscape::Drawing drawing;
        unsigned const visionkey = SPItem::display_key_new(1);
        drawing.setRoot(_sandbox->getRoot()->invoke_show(drawing, visionkey, SP_ITEM_SHOW_DISPLAY));
        // generate preview
        auto alloc = _preview.get_allocation();
        auto size = Geom::IntPoint(alloc.get_width(), alloc.get_height());
        if (size.x() > 0 && size.y() > 0) {
            surface = create_marker_image(size, item->id.c_str(), item->source, drawing, visionkey, false, true, 2.60, true);
        }
        else {
            // too early, preview hasn't been expanded/resized yet
            _preview_no_alloc = true;
        }
        _sandbox->getRoot()->invoke_hide(visionkey);
        label = _(item->label.c_str());
    }

    _preview.set_paintable(to_texture(surface));
    std::ostringstream ost;
    ost << "<small>" << label.raw() << "</small>";
    _marker_name.set_markup(ost.str().c_str());
}

bool MarkerComboBox::MarkerItem::operator == (const MarkerItem& item) const {
    return
        id == item.id &&
        label == item.label &&
        stock == item.stock &&
        history == item.history &&
        source == item.source &&
        width == item.width &&
        height == item.height;
}

// find a marker object by ID in a document
SPMarker* find_marker(SPDocument* document, const Glib::ustring& marker_id) {
    if (!document) return nullptr;

    SPDefs* defs = document->getDefs();
    if (!defs) return nullptr;

    for (auto& child : defs->children) {
        if (is<SPMarker>(&child)) {
            auto marker = cast<SPMarker>(&child);
            auto id = marker->getId();
            if (id && marker_id == id) {
                // found it
                return marker;
            }
        }
    }

    // not found
    return nullptr;
}

SPMarker* MarkerComboBox::get_current() const {
    // find current marker
    return find_marker(_document, _current_marker_id);
}

void MarkerComboBox::set_active(Glib::RefPtr<MarkerItem> item) {
    bool selected = false;
    if (item) {
        UI::for_each_child(_marker_list, [item, &selected, this] (Gtk::Widget &widget) {
            if (auto box = dynamic_cast<Gtk::FlowBoxChild*>(&widget)) {
                if (auto marker = _widgets_to_markers[box->get_child()]) {
                    if (*marker == *item) {
                        _marker_list.select_child(*box);
                        selected = true;
                    }
                }
            }
            return UI::ForEachResult::_continue;
        });
    }

    if (!selected) {
        _marker_list.unselect_all();
    }
}

Glib::RefPtr<MarkerComboBox::MarkerItem> MarkerComboBox::find_marker_item(SPMarker* marker) {
    std::string id;
    if (marker != nullptr) {
        if (auto markname = marker->getRepr()->attribute("id")) {
            id = markname;
        }
    }

    Glib::RefPtr<MarkerItem> marker_item;
    if (!id.empty()) {
        for (auto&& item : _history_items) {
            if (item->id == id) {
                marker_item = item;
                break;
            }
        }
    }

    return marker_item;
}

Glib::RefPtr<MarkerComboBox::MarkerItem> MarkerComboBox::get_active() {
    auto empty = Glib::RefPtr<MarkerItem>();
    auto sel = _marker_list.get_selected_children();
    if (sel.size() == 1) {
        return _widgets_to_markers[sel.front()->get_child()];
    }
    else {
        return empty;
    }
}

void MarkerComboBox::setDocument(SPDocument *document)
{
    if (_document != document) {

        if (_document) {
            modified_connection.disconnect();
        }

        _document = document;

        if (_document) {
            modified_connection = _document->getDefs()->connectModified([this](SPObject*, unsigned int){
                if (_menu_btn.get_popover()->is_visible()) {
                    refresh_after_markers_modified();
                }
                else {
                    _is_up_to_date = false;
                }
            });
        }

        _current_marker_id = "";

        refresh_after_markers_modified();
    }
}

/**
 * This function is invoked after the document "defs" section changes.
 * It will change when the current marker's attributes are modified in this popup,
 * and this function will refresh the recent list and a preview to reflect the changes.
 * It would be more efficient if there was a way to determine what has changed
 * and perform only more targeted update.
 */
void MarkerComboBox::refresh_after_markers_modified() {
    if (_update.pending()) return;

    auto scoped(_update.block());

    /*
     * Seems to be no way to get notified of changes just to markers,
     * so listen to changes in all defs and check if the number of markers has changed here
     * to avoid unnecessary refreshes when things like gradients change
    */
   // TODO: detect changes to markers; ignore changes to everything else;
   // simple count check doesn't cut it, so just do it unconditionally for now
    marker_list_from_doc(_document, true);

    auto marker = find_marker_item(get_current());
    update_menu_btn(marker);
    update_preview(marker);
    _is_up_to_date = false;
}

/**
 * Init the combobox widget to display markers from markers.svg
 */
void
MarkerComboBox::init_combo()
{
    if (_update.pending()) return;

    auto const markers_doc = Util::cache_static_doc([] {
        // find and load markers.svg
        using namespace Inkscape::IO::Resource;
        auto markers_source = get_path_string(SYSTEM, MARKERS, "markers.svg");
        return SPDocument::createNewDoc(markers_source.c_str(), false);
    });

    // load markers from markers.svg
    if (markers_doc) {
        marker_list_from_doc(markers_doc, false);
    }

    refresh_after_markers_modified();
}

/**
 * Sets the current marker in the marker combobox.
 */
void MarkerComboBox::set_current(SPObject *marker)
{
    auto sp_marker = cast<SPMarker>(marker);

    bool reselect = sp_marker != get_current();

    update_ui(sp_marker, reselect);
}

void MarkerComboBox::update_ui(SPMarker* marker, bool select) {
    auto scoped(_update.block());

    auto id = marker ? marker->getId() : nullptr;
    _current_marker_id = id ? id : "";

    auto marker_item = find_marker_item(marker);

    if (select) {
        set_active(marker_item);
    }

    update_widgets_from_marker(marker);
    update_menu_btn(marker_item);
    update_preview(marker_item);
}

/**
 * Return a uri string representing the current selected marker used for setting the marker style in the document
 */
std::string MarkerComboBox::get_active_marker_uri()
{
    /* Get Marker */
    auto item = get_active();
    if (!item) {
        return std::string();
    }

    std::string marker;

    if (item->id != "none") {
        bool stockid = item->stock;

        std::string markurn = stockid ? "urn:inkscape:marker:" + item->id : item->id;
        auto mark = cast<SPMarker>(get_stock_item(markurn.c_str(), stockid));

        if (mark) {
            Inkscape::XML::Node* repr = mark->getRepr();
            auto id = repr->attribute("id");
            if (id) {
                std::ostringstream ost;
                ost << "url(#" << id << ")";
                marker = ost.str();
            }
            if (stockid) {
                mark->getRepr()->setAttribute("inkscape:collect", "always");
            }
            // adjust marker's attributes (or add missing ones) to stay in sync with marker tool
            sp_validate_marker(mark, _document);
        }
    } else {
        marker = item->id;
    }

    return marker;
}

/**
 * Pick up all markers from the source and add items to the list/store.
 * If 'history' is true, then update recently used in-document portion of the list;
 * otherwise update a list of stock markers, which is displayed after recent ones
 */
void MarkerComboBox::marker_list_from_doc(SPDocument* source, bool history) {
    std::vector<SPMarker*> markers = get_marker_list(source);
    remove_markers(history);
    add_markers(markers, source, history);
    update_store();
}

void MarkerComboBox::update_store() {
    _marker_store->freeze_notify();

    auto selected = get_active();

    _marker_store->remove_all();
    _widgets_to_markers.clear();

    // recent and user-defined markers come first
    for (auto&& item : _history_items) {
        _marker_store->append(item);
    }

    // stock markers
    for (auto&& item : _stock_items) {
        _marker_store->append(item);
    }

    _marker_store->thaw_notify();

    // reselect current
    set_active(selected);
}
/**
 *  Returns a vector of markers in the defs of the given source document as a vector.
 *  Returns empty vector if there are no markers in the document.
 *  If validate is true then it runs each marker through the validation routine that alters some attributes.
 */
std::vector<SPMarker*> MarkerComboBox::get_marker_list(SPDocument* source)
{
    std::vector<SPMarker *> ml;
    if (source == nullptr) return ml;

    SPDefs *defs = source->getDefs();
    if (!defs) {
        return ml;
    }

    for (auto& child: defs->children) {
        if (is<SPMarker>(&child)) {
            auto marker = cast<SPMarker>(&child);
            ml.push_back(marker);
        }
    }
    return ml;
}

/**
 * Remove history or non-history markers from the combo
 */
void MarkerComboBox::remove_markers (gboolean history)
{
    if (history) {
        _history_items.clear();
    }
    else {
        _stock_items.clear();
    }
}

/**
 * Adds markers in marker_list to the combo
 */
void MarkerComboBox::add_markers (std::vector<SPMarker *> const& marker_list, SPDocument *source, gboolean history)
{
    // Do this here, outside of loop, to speed up preview generation:
    Inkscape::Drawing drawing;
    unsigned const visionkey = SPItem::display_key_new(1);
    drawing.setRoot(_sandbox->getRoot()->invoke_show(drawing, visionkey, SP_ITEM_SHOW_DISPLAY));

#if TIMING_INFO
auto old_time =  std::chrono::high_resolution_clock::now();
#endif

    for (auto i:marker_list) {

        Inkscape::XML::Node *repr = i->getRepr();
        gchar const *markid = repr->attribute("inkscape:stockid") ? repr->attribute("inkscape:stockid") : repr->attribute("id");

        // generate preview
        auto pixbuf = create_marker_image(Geom::IntPoint(ITEM_WIDTH, ITEM_HEIGHT), repr->attribute("id"), source, drawing, visionkey, false, true, 1.50, false);

        auto item = MarkerItem::create();
        item->source = source;
        item->pix = pixbuf;
        if (auto id = repr->attribute("id")) {
            item->id = id;
        }
        item->label = markid ? markid : "";
        item->stock = !history;
        item->history = history;
        item->width = ITEM_WIDTH;
        item->height = ITEM_HEIGHT;

        if (history) {
            _history_items.emplace_back(std::move(item));
        }
        else {
            _stock_items.emplace_back(std::move(item));
        }
    }

    _sandbox->getRoot()->invoke_hide(visionkey);

#if TIMING_INFO
auto current_time =  std::chrono::high_resolution_clock::now();
auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(current_time - old_time);
g_warning("%s render time for %d markers: %d ms", combo_id, (int)marker_list.size(), static_cast<int>(elapsed.count()));
#endif
}

/**
 * Creates a copy of the marker named mname, determines its visible and renderable
 * area in the bounding box, and then renders it. This allows us to fill in
 * preview images of each marker in the marker combobox.
 */
Cairo::RefPtr<Cairo::Surface>
MarkerComboBox::create_marker_image(Geom::IntPoint pixel_size, gchar const *mname,
    SPDocument *source, Inkscape::Drawing &drawing, unsigned /*visionkey*/, bool checkerboard, bool no_clip, double scale, bool add_cross)
{
    std::optional<guint32> checkerboard_color;
    if (checkerboard) {
        checkerboard_color = _background_color;
    }

    int device_scale = get_scale_factor();
    auto const fg = get_color();
    return Inkscape::create_marker_image(_combo_id, _sandbox.get(), fg, pixel_size, mname, source,
        drawing, checkerboard_color, no_clip, scale, device_scale, add_cross);
}

// capture background color when styles change
void MarkerComboBox::css_changed(GtkCssStyleChange *) {
    auto background = _background_color;
    if (auto wnd = dynamic_cast<Gtk::Window*>(this->get_root())) {
        auto const color = get_color_with_class(*wnd, "theme_bg_color");
        background =
            gint32(0xff * color.get_red()) << 24 |
            gint32(0xff * color.get_green()) << 16 |
            gint32(0xff * color.get_blue()) << 8 |
            0xff;
    }

    auto const color = get_color();
    auto foreground =
        gint32(0xff * color.get_red()) << 24 |
        gint32(0xff * color.get_green()) << 16 |
        gint32(0xff * color.get_blue()) << 8 |
        0xff;
    if (foreground != _foreground_color || background != _background_color) {
        _foreground_color = foreground;
        _background_color = background;
        // theme changed?
        init_combo();
    }
}

sigc::connection MarkerComboBox::connect_changed(sigc::slot<void ()> slot)
{
    return _signal_changed.connect(std::move(slot));
}

sigc::connection MarkerComboBox::connect_edit(sigc::slot<void ()> slot)
{
    return _signal_edit.connect(std::move(slot));
}

void MarkerComboBox::set_flat(bool flat) {
    _menu_btn.set_has_frame(!flat);
    get_widget<Gtk::Image>(_builder, "down-arrow").set_visible(!flat);
    get_widget<Gtk::Box>(_builder, "btn-box").set_halign(flat ? Gtk::Align::CENTER : Gtk::Align::FILL);
    if (flat) {
        _menu_btn.add_css_class("rectangle");
    }
    else {
        _menu_btn.remove_css_class("rectangle");
    }
}

void MarkerComboBox::preview_scale(double scale) {
    if (_preview_scale != scale) {
        _preview_scale = scale;
        _current_img.set_size_request(static_cast<int>(std::round(scale * ITEM_WIDTH)), static_cast<int>(std::round(scale * ITEM_HEIGHT)));
    }
}
void MarkerComboBox::setupRecolorButton(Gtk::Button *recolorButtonTriger, Gtk::Popover *recolorPopOver , UI::Widget::RecolorArt *recolorArtWdgt) 
{
    recolorButtonTriger->set_label("Recolor Selection");
    recolorButtonTriger->set_hexpand(false);
    recolorButtonTriger->set_vexpand(false);
    recolorButtonTriger->set_size_request(180);
    recolorButtonTriger->set_halign(Gtk::Align::CENTER);
    recolorButtonTriger->set_valign(Gtk::Align::START);
    recolorPopOver->set_parent(*recolorButtonTriger);
    recolorPopOver->set_child(*recolorArtWdgt);
    recolorPopOver->set_position(Gtk::PositionType::LEFT);
    recolorButtonTriger->set_margin_top(8);
}

} // namespace Inkscape::UI::Widget

/*
  Local Variables:
  mode:c++
  c-file-style:"stroustrup"
  c-file-offsets:((innamespace . 0)(inline-open . 0)(case-label . +))
  indent-tabs-mode:nil
  fill-column:99
  End:
*/
// vim: filetype=cpp:expandtab:shiftwidth=4:tabstop=8:softtabstop=4:fileencoding=utf-8:textwidth=99 :
