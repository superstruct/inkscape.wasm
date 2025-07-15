// SPDX-License-Identifier: GPL-2.0-or-later
#include "recolor-art.h"

#include <glibmm/i18n.h>
#include <glibmm/refptr.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/cssprovider.h>
#include <gtkmm/eventcontrollermotion.h>
#include <gtkmm/grid.h>
#include <gtkmm/gridlayout.h>
#include <gtkmm/image.h>
#include <gtkmm/label.h>
#include <gtkmm/layoutmanager.h>
#include <gtkmm/listview.h>
#include <gtkmm/signallistitemfactory.h>
#include <gtkmm/singleselection.h>

// #include <gtkmm/signal_listitemfactory.h>
#include <gtkmm/notebook.h>
#include <gtkmm/styleprovider.h>

#include "actions/actions-tools.h"
#include "canvas.h"
#include "color-notebook.h"
#include "desktop-style.h"
#include "desktop.h"
#include "document-undo.h"
#include "document.h"
#include "gradient-chemistry.h"
#include "inkscape.h"
#include "object/sp-defs.h"
#include "object/sp-gradient.h"
#include "object/sp-linear-gradient.h"
#include "object/sp-marker.h"
#include "object/sp-mesh-gradient.h"
#include "object/sp-object.h"
#include "object/sp-pattern.h"
#include "object/sp-radial-gradient.h"
#include "object/sp-stop.h"
#include "object/sp-text.h"
#include "object/sp-use.h"
#include "pattern-manipulation.h"
#include "selection.h"
#include "style-internal.h"
#include "style.h"
#include "ui/builder-utils.h"
#include "ui/dialog/dialog-base.h"
#include "ui/icon-names.h"
#include "xml/repr.h"

namespace Inkscape {
namespace UI {
namespace Widget {

RecolorArt::RecolorArt()
    : Gtk::Box()
    , _builder(create_builder("recolor-art.glade"))
    , _solid_colors(std::make_shared<Colors::ColorSet>())
{
    set_name("RecolorArt");
    append(get_widget<Gtk::Box>(_builder, "recolor-art"));
    signal_unmap().connect([&]() { resetOpacity(); });
    _solid_colors->set(Color(0x000000ff));

    layoutColorPicker();
    _color_list = _builder->get_widget<Gtk::Box>("colors-list");
    _live_preview = _builder->get_widget<Gtk::CheckButton>("liveP");
    _live_preview->signal_toggled().connect(sigc::mem_fun(*this, &RecolorArt::onLivePreviewToggled));
    _live_preview->set_active(true);
    _reset = _builder->get_widget<Gtk::Button>("reset");
    _reset->signal_clicked().connect(sigc::mem_fun(*this, &RecolorArt::onResetClicked));

    _notebook = _builder->get_widget<Gtk::Notebook>("list-wheel-box");
    _color_wheel_page = _builder->get_widget<Gtk::Box>("color-wheel-page");
    _notebook->signal_switch_page().connect([this](Gtk::Widget *page, guint page_num) {
        int wheel_index = _notebook->page_num(*_color_wheel_page);

        if (static_cast<int>(page_num) == wheel_index) {
            _color_picker_wdgt->set_visible(false);
            // std::cout << "Color Wheel tab is active.\n";
        } else {
            _color_picker_wdgt->set_visible(true);
            // std::cout << "Color Wheel tab is NOT active.\n";
        }
    });

    _list_view = _builder->get_widget<Gtk::ListView>("recolor-art-list");
    _color_model = Gio::ListStore<ColorItem>::create();
    _selection_model = Gtk::SingleSelection::create(_color_model);
    _color_factory = Gtk::SignalListItemFactory::create();

    _color_factory->signal_setup().connect([](Glib::RefPtr<Gtk::ListItem> const &list_item) {
        auto box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL);
        auto original = Gtk::make_managed<Gtk::Button>();
        auto arrow = Gtk::make_managed<Gtk::Label>();
        auto recolored = Gtk::make_managed<Gtk::Button>();

        original->set_hexpand(true);

        recolored->set_hexpand(true);

        arrow->set_use_markup(true);
        arrow->set_width_chars(6);
        arrow->set_markup("<b>➔</b>");
        arrow->set_halign(Gtk::Align::CENTER);
        arrow->set_valign(Gtk::Align::CENTER);
        arrow->set_margin_top(3);

        box->set_name("original-recolor-box");
        box->append(*original);
        box->append(*arrow);
        box->append(*recolored);
        list_item->set_child(*box);
    });

    _color_factory->signal_bind().connect([this](Glib::RefPtr<Gtk::ListItem> const &list_item) {
        auto item = std::dynamic_pointer_cast<ColorItem>(list_item->get_item());
        if (!item)
            return;

        auto box = dynamic_cast<Gtk::Box *>(list_item->get_child());
        if (!box || box->get_first_child() == nullptr || box->get_last_child() == nullptr)
            return;

        auto item_controller = Gtk::EventControllerMotion::create();
        item_controller->signal_enter().connect([box, item, this](double x, double y) { getSelection(item->key); });
        item_controller->signal_leave().connect([box, this]() { resetOpacity(); });

        box->add_controller(item_controller);

        auto original = dynamic_cast<Gtk::Button *>(box->get_first_child());
        auto recolored = dynamic_cast<Gtk::Button *>(box->get_last_child());

        if (original && recolored) {
            colorButtons(original, item->old_color);
            colorButtons(recolored, item->new_color);

            original->set_name("original");
            recolored->set_name("recolored");
            original->signal_clicked().connect([this, item, index = list_item->get_position()] {
                _selection_model->set_selected(index);
                onOriginalColorClicked(item->key);
            });

            recolored->signal_clicked().connect([this, item, index = list_item->get_position()] {
                _selection_model->set_selected(index);
                onOriginalColorClicked(item->key);
            });

            auto original_controller = Gtk::EventControllerMotion::create();
            auto recolor_controller = Gtk::EventControllerMotion::create();
            original_controller->signal_enter().connect(
                [original, item, this](double x, double y) { getSelection(item->key); });
            original_controller->signal_leave().connect([original, this]() { resetOpacity(); });
            recolor_controller->signal_enter().connect(
                [recolored, item, this](double x, double y) { getSelection(item->key); });
            recolor_controller->signal_leave().connect([recolored, this]() { resetOpacity(); });

            original->add_controller(original_controller);
            recolored->add_controller(recolor_controller);
            buttons[item->key] = {original, recolored};
        }
    });

    _list_view->set_model(_selection_model);
    _list_view->set_factory(_color_factory);
    auto lm = _list_view->get_layout_manager();
    if (auto grid_layout = std::dynamic_pointer_cast<Gtk::GridLayout>(lm)) {
        grid_layout->set_row_spacing(0);
    }
    _list_view->set_hexpand(false);
    _list_view->set_vexpand(false);

    _selection_model->signal_selection_changed().connect([this](guint pos, guint n_items) {
        int index = _selection_model->get_selected();
        if (index < 0)
            return;

        auto item = _color_model->get_item(index);
        auto color_item = std::dynamic_pointer_cast<ColorItem>(item);
        if (!color_item)
            return;

        onOriginalColorClicked(color_item->key);
    });

    // _apply = _builder->get_widget<Gtk::Button>("apply");
    // _apply->signal_clicked().connect(sigc::mem_fun(*this, &RecolorArt::_onApplyButtonClicked));
}
RecolorArt::~RecolorArt() {}

void RecolorArt::setDesktop(SPDesktop *desktop)
{
    if (_desktop != desktop) {
        _desktop = desktop;
    }
    g_message("setDesktop\n");
}
void RecolorArt::collectColors(std::vector<SPObject *> items)
{
    _selected_colors.clear();
    for (auto item : items) {
        std::cout << "item: " << *item << std::endl;
        std::cout << "parent: ";
        if (item->parent == nullptr)
            std::cout << "nullptr\n";
        else
        std::cout<<*item->parent << std::endl;
        extractItemColors(item);
    }
}
void RecolorArt::extractItemColors(SPObject *item)
{
    if (auto group = dynamic_cast<SPGroup *>(item)) {
        for (SPObject &child : group->children) {
            extractItemColors(&child);
        }
    } else if (item) {
        extractItemStyle(item);
    }
}
void RecolorArt::extractGradientStops(SPObject *item, std::string kind, bool isFill)
{
    SPPaintServer *paint_server = isFill ? item->style->getFillPaintServer() : item->style->getStrokePaintServer();
    if (paint_server && dynamic_cast<SPGradient *>(paint_server)) {
        SPGradient *gradient = dynamic_cast<SPGradient *>(paint_server);
        SPGradient *vectorGradient = gradient->getVector();
        if (vectorGradient) {
            if (vectorGradient->hasPatches()) {
                vectorGradient->ensureArray();
                std::unique_ptr<SPMeshNodeArray> nodeArray;
                if (auto mesh = dynamic_cast<SPMeshGradient *>(gradient)) {
                    nodeArray = std::make_unique<SPMeshNodeArray>(mesh);
                    extractMeshStops(nodeArray->nodes, item, kind);
                }

            } else {
                vectorGradient->ensureVector();
                // int stopCount = vectorGradient->getStopCount();
                // std::cout << "Stops count : " << stopCount << std::endl;
                // std::cout << "has patches : " << vectorGradient->hasPatches() << std::endl;
                populateStopsMap(vectorGradient->getFirstStop());
            }
        }
        for (auto stop : vectorGradient->getGradientVector().stops) {
            if (stop.color.has_value()) {
                populateMap(stop.color.value(), item, kind);
            }
        }
    }
}
void RecolorArt::extractMeshStops(std::vector<std::vector<SPMeshNode *>> mesh_nodes, SPObject *item, std::string kind)
{
    for (auto nodes : mesh_nodes) {
        for (auto node : nodes) {
            populateStopsMap(node->stop);
            if (node->color.has_value()) {
                populateMap(node->color.value(), item, kind);
            }
        }
    }
}
void RecolorArt::populateStopsMap(SPStop *stop)
{
    g_message("populateStopsMap in");
    while (stop) {
        std::string color = stop->getColor().toString();
        _gradient_stops[color].push_back(stop);
        stop = stop->getNextStop();
    }
}
void RecolorArt::populateMap(Color color, SPObject *item, std::string kind)
{
    color.addOpacity();
    ColorRef ref = ColorRef(item, kind);
    ColorPair pair = ColorPair(color, color);
    if (_selected_colors.count(color.toString())) {
        _selected_colors[color.toString(true)].first.push_back(ref);
    } else {
        _selected_colors.emplace(color.toString(), std::make_pair(std::vector<ColorRef>{ref}, pair));
    }
}
void RecolorArt::extractItemStyle(SPObject *item)
{
    // check item style
    if (!item || !item->style)
        return;
    SPStyle *style = item->style;
    extractMarkerColors(style->marker_start.get_value(), item);
    extractMarkerColors(style->marker_mid.get_value(), item);
    extractMarkerColors(style->marker_end.get_value(), item);

    // get flat fills
    if (style->fill.isColor()) {
        auto color = style->fill.getColor();
        populateMap(color, item, "fill");
    }
    // get gradient stops strokes
    else if (style->fill.isPaintserver()) {
        auto ps = style->getFillPaintServer();
        if (auto pattern = dynamic_cast<SPPattern *>(ps)) {
            extractPatternColors(pattern);
            std::cout << "pattern detected\n";
        }
        extractGradientStops(item, "stop", true);
    }

    if (style->stroke.isColor()) {
        auto color = style->stroke.getColor();
        populateMap(color, item, "stroke");
    }
    // get gradient stops strokes
    else if (style->stroke.isPaintserver()) {
        auto ps = style->getStrokePaintServer();
        if (auto pattern = dynamic_cast<SPPattern *>(ps)) {
            extractPatternColors(pattern);
            std::cout << "pattern detected\n";
        }
        extractGradientStops(item, "stop", false);
    }
}
void RecolorArt::extractPatternColors(SPPattern *pattern)
{
    SPPattern *root = pattern->rootPattern();
    for (auto &child : root->children) {
        extractItemStyle(&child);
    }
}
void RecolorArt::extractMarkerColors(Glib::ustring marker, SPObject *item)
{
    // std::cout << "markerout : " << marker << std::endl;
    if (marker.size() > 0 && item->document) {
        // std::cout << "marker in : " << marker << std::endl;
        std::string marker_id = std::string(marker.c_str() + 4, std::strlen(marker.c_str()) - 5);
        // std::cout<<"marker id : "<<marker_id<<std::endl;
        SPObject *m = item->document->getObjectByHref(marker_id);
        if (!m)
            std::cout << "m is null\n";
        if (auto marker_obj = dynamic_cast<SPMarker *>(m)) {
            for (auto &child : marker_obj->item_list()) {
                extractItemColors(&*child);
            }
        }
    } else
        return;
}
void RecolorArt::generateVisualList()
{
    _color_model->remove_all();
    buttons.clear();
    for (auto &[key, value] : _selected_colors) {
        auto old_color = value.second.value().old_color.toString();
        auto new_color = value.second.value().new_color.toString();
        _color_model->append(ColorItem::create(key, old_color, new_color));
    }
    _color_list->append(*_list_view);
}
void RecolorArt::layoutColorPicker(std::shared_ptr<Colors::ColorSet> updated_color)
{
    if (updated_color)
        _solid_colors = updated_color;
    _color_picker_wdgt = Gtk::make_managed<ColorNotebook>(_solid_colors);
    _color_picker_wdgt->set_visible(true);
    _color_picker_wdgt->set_label(_("<b>Selected Color</b>"));
    _solid_colors->signal_changed.connect(sigc::mem_fun(*this, &RecolorArt::onColorPickerChanged));

    auto container = _builder->get_widget<Gtk::Box>("color-picker");
    if (container) {
        for (auto child : container->get_children())
            container->remove(*child);
        container->append(*_color_picker_wdgt);
    } else {
        g_warning("color picker not found");
    }
}
void RecolorArt::colorButtons(Gtk::Button *button, std::string color)
{
    if (color.empty() || color.size() < 7 || color[0] != '#') {
        g_warning("Invalid color string: %s", color.c_str());
        return;
    }

    if (button) {
        auto css_provider = Gtk::CssProvider::create();
        Glib::ustring css = "button { background-color: " + Glib::ustring(color) + "; background-image: none;}";
        css_provider->load_from_data(css);
        auto style_context = button->get_style_context();
        style_context->add_provider(css_provider, GTK_STYLE_PROVIDER_PRIORITY_USER);
    } else {
        g_message("button not found");
    }
}
// void RecolorArt::colorBorderOnClick(Gtk::Button *button, bool kind)
// {
//     auto &_last_button = kind == 1 ? _last_original_button : _last_recolored_button;
//     if (_last_button && _last_button != button) {
//         auto style_context = _last_button->get_style_context();
//         style_context->remove_class("selected-button");
//     }
//     if (button) {
//         auto style_context = button->get_style_context();
//         style_context->add_class("selected-button");
//         _last_button = button;
//     } else {
//         g_warning("button not found for border coloring");
//     }
// }
void RecolorArt::onOriginalColorClicked(std::string color_id)
{
    _current_color_id = color_id;
    auto it = _selected_colors.find(color_id);
    auto btns = buttons.find(color_id);
    if (it != _selected_colors.end() && it->second.second.has_value() && btns != buttons.end()) {
        Color color = it->second.second.value().new_color;
        std::shared_ptr<Colors::ColorSet> updated_color = std::make_shared<Colors::ColorSet>();
        updated_color->set(color);
        layoutColorPicker(updated_color);
        // colorBorderOnClick(btns->second.first, 1);
        // colorBorderOnClick(btns->second.second, 0);
        // g_message("original color selected at color %s", color_id.c_str());
    }
}
void RecolorArt::onColorPickerChanged()
{
    auto it = buttons.find(_current_color_id);
    if (it == buttons.end()) {
        g_message("couldn't find the color id \" %s \" ", _current_color_id.c_str());
        return;
    }
    Gtk::Button *_current_recolor_button = it->second.second;
    std::optional<Color> new_color = _solid_colors->get();
    if (!new_color.has_value()) {
        g_message("there is no color");
        return;
    }
    std::string _color_string = new_color.value().toString();
    colorButtons(_current_recolor_button, _color_string);
    auto _selected = _selected_colors.find(_current_color_id);
    if (_selected != _selected_colors.end())
        _selected->second.second.value().new_color = new_color.value();
    if (_live_preview && _live_preview->property_active()) {
        lpChecked();
    }
    guint index = _selection_model->get_selected();
    auto item = _color_model->get_item(index);
    auto color_item = std::dynamic_pointer_cast<ColorItem>(item);
    color_item->new_color = _color_string;
    // g_message("color picker changed");
}
void RecolorArt::lpChecked()
{
    auto _selected = _selected_colors.find(_current_color_id);
    std::optional<Color> new_color = _solid_colors->get();
    if (!new_color.has_value()) {
        g_message("there is no color");
        return;
    }
    std::string _color_string = new_color.value().toString();
    if (_selected == _selected_colors.end()) {
        g_message("no items found");
        return;
    }
    _selected->second.second.value().new_color = new_color.value();
    for (auto &item : _selected->second.first) {
        if (item.kind == "stop")
            continue;
        SPCSSAttr *css = sp_repr_css_attr_new();
        sp_repr_css_set_property_string(css, item.kind.c_str(), _color_string);
        sp_desktop_apply_css_recursive(item.item, css, true);
        sp_repr_css_attr_unref(css);
    }
    recolorStops(_selected->first, new_color.value());
    DocumentUndo::done(_desktop->getDocument(), _("Recolored items"), INKSCAPE_ICON("object-recolor-art"));
}
void RecolorArt::onResetClicked()
{
    for (auto [key, btns] : buttons) {
        colorButtons(btns.second, key);
    }

    for (auto i = 0; i < _color_model->get_n_items(); i++) {
        auto item = _color_model->get_item(i);
        auto color_item = std::dynamic_pointer_cast<ColorItem>(item);
        color_item->new_color = color_item->key;
    }
    revertToOriginalColors(true);
    guint index = _selection_model->get_selected();
    auto item = _color_model->get_item(index);
    auto color_item = std::dynamic_pointer_cast<ColorItem>(item);

    onOriginalColorClicked(color_item->key);
}
void RecolorArt::revertToOriginalColors(bool is_reset_clicked)
{
    for (auto &[key, items] : _selected_colors) {
        if(is_reset_clicked)
            items.second.value().new_color = items.second.value().old_color;
        for (auto &item : items.first) {
            if (item.kind == "stop")
                continue;
            SPCSSAttr *css = sp_repr_css_attr_new();
            sp_repr_css_set_property_string(css, item.kind.c_str(), key);
            sp_desktop_apply_css_recursive(item.item, css, true);
            sp_repr_css_attr_unref(css);
        }
        recolorStops(key, items.second.value().old_color);
    }
}
void RecolorArt::convertToRecoloredColors()
{
    for (auto [key, items] : _selected_colors) {
        if (items.second.has_value()) {
            std::string new_color = items.second.value().new_color.toString();
            for (auto &item : items.first) {
                if (item.kind == "stop")
                    continue;
                SPCSSAttr *css = sp_repr_css_attr_new();
                sp_repr_css_set_property_string(css, item.kind.c_str(), new_color);
                sp_desktop_apply_css_recursive(item.item, css, true);
                sp_repr_css_attr_unref(css);
            }
            recolorStops(key, items.second.value().new_color);
        }
    }
}
void RecolorArt::recolorStops(std::string old_color, Color new_color)
{
    auto stops_vector = _gradient_stops.find(old_color);
    if (stops_vector != _gradient_stops.end()) {
        for (auto &stop : stops_vector->second) {
            stop->setColor(new_color);
        }
    }
}
void RecolorArt::getSelection(std::string color)
{
    for (auto &[key, value] : _selected_colors) {
        Color new_color = value.second.value().new_color;
        new_color.setOpacity(0.05);
        for (auto &item : value.first) {
            if (key != color) {
                SPCSSAttr *css = sp_repr_css_attr_new();
                sp_repr_css_set_property_string(css, item.kind.c_str(), new_color.toString());
                sp_desktop_apply_css_recursive(item.item, css, true);
                sp_repr_css_attr_unref(css);
            }
        }
        if (key != color) {
            recolorStops(key, new_color);
        }
    }
}
void RecolorArt::resetOpacity()
{
    for (auto &[key, value] : _selected_colors) {
        std::string new_color = value.second.value().new_color.toString();
        for (auto &item : value.first) {
            SPCSSAttr *css = sp_repr_css_attr_new();
            sp_repr_css_set_property_string(css, item.kind.c_str(), new_color);
            sp_desktop_apply_css_recursive(item.item, css, true);
            sp_repr_css_attr_unref(css);
        }
        recolorStops(key, value.second.value().new_color);
    }
}
void RecolorArt::onLivePreviewToggled()
{
    _is_preview = _live_preview->property_active();
    if (_is_preview) {
        convertToRecoloredColors();
    } else {
        revertToOriginalColors();
    }
    g_message(_is_preview ? "is true" : "is false");
    g_message("LP toggled");
}
bool RecolorArt::selectionSize()
{
    if (_desktop && _desktop->getSelection()->size() > 1) {
        return true;
    }
    return false;
}
void RecolorArt::setPaintSelector(PaintSelector *ps)
{
    _paint_selector = ps;
}

void RecolorArt::performUpdate()
{
    for (auto child : _color_list->get_children()) {
        _color_list->remove(*child);
    }
    buttons.clear();
    _gradient_stops.clear();
    _last_original_button = nullptr;
    _last_recolored_button = nullptr;
    _desktop = SP_ACTIVE_DESKTOP;
    // _current_color_id = "";
    if (auto selection = _desktop->getSelection()) {
        if (_paint_selector)
            _paint_selector->set_change_selection(true);
        selection->unlinkRecursive(false, true, false);
        if (_paint_selector)
            _paint_selector->set_change_selection(false);
        std::vector<SPObject *> vec(selection->items().begin(), selection->items().end());
        collectColors(vec);
        if (!_selected_colors.empty()) {
            generateVisualList();
            auto first_button_id = buttons.begin()->first;
            onOriginalColorClicked(first_button_id);
        }
        g_message("Performing Update\n");
    } else
        g_message("Desktop is NULL in Performupdate in recolor widegt\n");
}
} // namespace Widget
} // namespace UI
} // namespace Inkscape

// void RecolorArt::_onApplyButtonClicked()
// {
//     for (auto [key, items] : _selected_colors) {
//         std::string _color_string = items.second.value().new_color.toString();
//         for (auto &item : items.first) {
//             SPCSSAttr *css = sp_repr_css_attr_new();
//             sp_repr_css_set_property_string(css, item.kind.c_str(), _color_string);
//             sp_desktop_apply_css_recursive(item.item, css, true);
//             sp_repr_css_attr_unref(css);
//         }
//     }
//     g_message("apply clicked");
// }
// if (!_gradient_stops.empty()) {
//     for (auto [key, value] : _gradient_stops) {
//         std::cout << key << " : ";
//         for (auto stop : value)
//             std::cout << stop << " ";
//         std::cout << std::endl;
//     }
//     g_message("filled stops map");

// } else {
//     g_message("empty stops map");
// }