#include "recolor-art.h"

#include <glibmm/i18n.h>
#include <gtkmm/button.h>
#include <gtkmm/cssprovider.h>
#include <gtkmm/grid.h>
#include <gtkmm/image.h>
#include <gtkmm/styleprovider.h>

#include "actions/actions-tools.h"
#include "canvas.h"
#include "desktop-style.h"
#include "desktop.h"
#include "document-undo.h"
#include "document.h"
#include "gradient-chemistry.h"
#include "object/sp-defs.h"
#include "object/sp-gradient.h"
#include "object/sp-linear-gradient.h"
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
#include "ui/widget/color-notebook.h"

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
    _solid_colors->set(Color(0x000000ff));
    _layoutColorPicker();
    _colorList = _builder->get_widget<Gtk::Box>("colors-list");
}
RecolorArt::~RecolorArt() {}

void RecolorArt::setDesktop(SPDesktop *desktop)
{
    if (_desktop != desktop) {
        _desktop = desktop;
    }
    g_message("setDesktop\n");
}
void RecolorArt::_collectColors(std::vector<SPItem *> items)
{
    _selected_colors.clear();
    for (auto item : items) {
        _extractItemColors(item);
    }
}
void RecolorArt::_extractItemColors(SPItem *item)
{
    if (item) {
        _extractItemStyle(item);
    }
    if (auto group = dynamic_cast<SPGroup *>(item)) {
        for (SPObject &child : group->children) {
            if (auto childItem = dynamic_cast<SPItem *>(&child)) {
                _extractItemColors(childItem);
            }
        }
    }
}
void RecolorArt::_extractGradientStops(SPItem *item, std::string kind, bool isFill)
{
    SPPaintServer *paint_server = isFill ? item->style->getFillPaintServer() : item->style->getStrokePaintServer();
    if (paint_server && dynamic_cast<SPGradient *>(paint_server)) {
        SPGradient *gradient = dynamic_cast<SPGradient *>(paint_server);
        for (auto stop : gradient->getGradientVector().stops) {
            if (stop.color.has_value()) {
                _populateMap(stop.color.value(), item, kind);
            }
        }
    }
}
void RecolorArt::_populateMap(Color color, SPItem *item, std::string kind)
{
    ColorRef ref = ColorRef(item, kind);
    if (_selected_colors.count(color.toString())) {
        _selected_colors[color.toString()].first.push_back(ref);
    } else {
        _selected_colors.emplace(color.toString(), std::make_pair(std::vector<ColorRef>{ref}, color));
    }
}
void RecolorArt::_extractItemStyle(SPItem *item)
{
    // check item style
    if (!item || !item->style)
        return;

    SPStyle *style = item->style;
    // get flat fills
    if (style->fill.isColor()) {
        auto color = style->fill.getColor();
        _populateMap(color, item, "fill");
    }
    // get gradient stops strokes
    else if (style->fill.isPaintserver()) {
        _extractGradientStops(item, "stop-fill", true);
    }

    if (style->stroke.isColor()) {
        auto color = style->stroke.getColor();
        _populateMap(color, item, "stroke");
    }
    // get gradient stops strokes
    else if (style->stroke.isPaintserver()) {
        _extractGradientStops(item, "stop-stoke", false);
    }
}
void RecolorArt::_generateVisualList()
{
    if (_colorList) {
        for (auto [key, value] : _selected_colors) {
            auto box = std::make_unique<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 24);
            box->set_halign(Gtk::Align::CENTER);
            box->set_valign(Gtk::Align::CENTER);
             auto original = std::make_unique<Gtk::Button>();
            original->set_name("original_" + key);
            _colorButtons(original.get(), key, "original_" + key);

            auto recolored = std::make_unique<Gtk::Button>();
            auto arrow = std::make_unique<Gtk::Image>();
            arrow->set_from_icon_name("arrow");
            // TODO : set recolored when getting signals from clicked original
            box->append(*original);
            box->append(*arrow);
            box->append(*recolored);
            _colorList->append(*box);
        }
    }
}
void RecolorArt::_layoutColorPicker()
{
    _colorPickerWdgt = Gtk::make_managed<ColorNotebook>(_solid_colors);
    _colorPickerWdgt->set_visible(true);
    _colorPickerWdgt->set_label(_("<b>Selected Color</b>"));

    auto container = _builder->get_widget<Gtk::Box>("color-picker");
    if (container) {
        container->append(*_colorPickerWdgt);
    } else {
        g_warning("color picker not found");
    }
}
void RecolorArt::_colorButtons(Gtk::Button *button, std::string color, std::string id)
{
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
void RecolorArt::performUpdate()
{
    for (auto child : _colorList->get_children()) {
        _colorList->remove(*child);
    }
    if (auto selection = _desktop->getSelection()) {
        std::vector<SPItem *> vec(selection->items().begin(), selection->items().end());
        _collectColors(vec);
        if (!_selected_colors.empty()) {
            _generateVisualList();
        }
    }

    g_message("Performing Update\n");
}
} // namespace Widget
} // namespace UI
} // namespace Inkscape

// for (auto [key, value] : _selected_colors) {
//                 std::cout << key << " : ";
//                 for (auto item : value.first) {
//                     std::cout << item.item << " ,  ";
//                     if (item.kind == "fill" && key == "#000000") {
//                         uint32_t rgba = 0xFF00FFFF;
//                         Color c(rgba, true);
//                         SPCSSAttr *css = sp_repr_css_attr_new();
//                         sp_repr_css_set_property_string(css, "fill", c.toString(false));
//                         sp_desktop_apply_css_recursive(item.item, css, true);
//                         sp_repr_css_attr_unref(css);
//                     }
//                 }
//                 std::cout << std::endl;
//             }