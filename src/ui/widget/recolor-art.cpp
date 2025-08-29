// SPDX-License-Identifier: GPL-2.0-or-later
#include "recolor-art.h"

#include <glibmm/i18n.h>
#include <glibmm/refptr.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/togglebutton.h>
#include <gtkmm/cssprovider.h>
#include <gtkmm/eventcontrollermotion.h>
#include <gtkmm/gestureclick.h>
#include <gtkmm/grid.h>
#include <gtkmm/gridlayout.h>
#include <gtkmm/image.h>
#include <gtkmm/label.h>
#include <gtkmm/layoutmanager.h>
#include <gtkmm/listview.h>
#include <gtkmm/overlay.h>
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
#include "ink-color-wheel.h"
#include "inkscape.h"
#include "object/sp-defs.h"
#include "object/sp-gradient.h"
#include "object/sp-linear-gradient.h"
#include "object/sp-marker.h"
#include "object/sp-mask.h"
#include "object/sp-mesh-gradient.h"
#include "object/sp-object.h"
#include "object/sp-pattern.h"
#include "object/sp-radial-gradient.h"
#include "object/sp-stop.h"
#include "object/sp-tspan.h"
#include "object/sp-text.h"
#include "object/sp-use.h"
#include "pattern-manipulation.h"
#include "selection.h"
#include "style-internal.h"
#include "style.h"
#include "ui/builder-utils.h"
#include "ui/dialog/dialog-base.h"
#include "ui/icon-names.h"
#include "ui/widget/color-preview.h"
#include "xml/repr.h"
#include "multi-marker-color-plate.h"

namespace Inkscape {
namespace UI {
namespace Widget {
/*
this class is showed by paint-selector class that has a button 
to trigger the popover that has this widget as its child

related classes :
1- ink-colorwheel for the multimarkercolorwheel in the colorwheel page
2- multi-marker-color-wheel-plate that manges the multimarkercolorwheel and sliders under it
*/


/*
* loops over the vector of objects , firstly try to dynamically cast the spobject to spitem
* if it is casted check if it is a mask or not if mask extract the spobjects 
* from it push into vector of spobjects then call collectColors recursivley with this vector
* after this it calls extractObjectColors on the object it self
*/
void ColorsExtractor::collectColors(std::vector<SPObject *>objects, std::string kind)
{
    for (auto object : objects) {
        auto it = dynamic_cast<SPItem *>(object);
        if (it) {
            auto mask = dynamic_cast<SPMask *>(it->getMaskObject());
            if (mask) {
                std::vector<SPObject *> children_vec;
                for (auto &child : mask->children) {
                    children_vec.push_back(&child);
                }
                collectColors(children_vec, "mask");
            }
            auto text = dynamic_cast<SPText*>(it); // handle text objects color collection by collecting the colors of its tspans children
            if(text)
            {
                if(auto tspan = dynamic_cast<SPTSpan*>(&text->children.front()))
                {
                    std::vector<SPObject *> children_vec;
                    bool noid=true;
                    for (auto &child : tspan->children) {
                        if (!child.getId() && noid) {
                            children_vec.push_back(&child);
                            noid = false;
                        }
                        else if (child.getId()) {
                            children_vec.push_back(&child);
                        }
                    }
                    collectColors(children_vec, kind);
                    continue;
                }
                
            }
        }
        extractObjectColors(object, kind);
    }
}

/*
* checks if object is an spgroup if it is loop over group's children
* call extractObjectColors recursivley on group's children
* if it is not group call extractObjectStyle
*/
void ColorsExtractor::extractObjectColors(SPObject *object, std::string kind)
{
    if (auto group = dynamic_cast<SPGroup *>(object)) {
        for (SPObject &child : group->children) {
            extractObjectColors(&child, kind);
        }
    } else if (object) {
        extractObjectStyle(object, kind);
    }
}

/*
* firstly extract the objects markers value which has 3 markers per object (optional)
* check for fill types (flat fill ,pattern fill , gradient fill) to populate the _selected_colors map
* do same for stroke types
*/
void ColorsExtractor::extractObjectStyle(SPObject *object, std::string kind)
{
    // check object style
    if (!object || !object->style)
        return;
    SPStyle *style = object->style;
    extractMarkerColors(style->marker_start.get_value(), object);
    extractMarkerColors(style->marker_mid.get_value(), object);
    extractMarkerColors(style->marker_end.get_value(), object);

    // get flat fills
    if (style->fill.isColor()) {
        auto color = style->fill.getColor();
        manager->populateMap(color, object, (kind == "" ? "fill" : kind + "-fill"));//ObjectColorSet
    }
    
    // paint server can be pattern or gradient
    // get gradient stops strokes
    else if (style->fill.isPaintserver()) {
        auto ps = style->getFillPaintServer();
        if (auto pattern = dynamic_cast<SPPattern *>(ps)) {
            extractPatternColors(pattern);
            // std::cout << "pattern detected\n";
        }
        extractGradientStops(object, true);
    }

    if (style->stroke.isColor()) {
        auto color = style->stroke.getColor();
        manager->populateMap(color, object, (kind == "" ? "stroke" : kind + "-stroke"));//ObjectColorSet
    }
    // get gradient stops strokes
    else if (style->stroke.isPaintserver()) {
        auto ps = style->getStrokePaintServer();
        if (auto pattern = dynamic_cast<SPPattern *>(ps)) {
            extractPatternColors(pattern);
        }
        extractGradientStops(object, false);
    }
}

/*
* check if paint server is spgradient then check if it has patches for extracting mesh gradient
* if it is mesh get its node array and pass it to extractMeshStops
* if not mesh we firstly fork the gradient so we unlink its shared stops with other similar gradients
* so change in selected one doesn't affect the unselected similar one (has same stops colors) 
* then call populateStopsMap to save stops refrencess
* then call populateMap to save the spgradient object as a whole to have gradients colors in 
* the color list
*/
void ColorsExtractor::extractGradientStops(SPObject *object, bool isFill)
{
    SPPaintServer *paint_server = isFill ? object->style->getFillPaintServer() : object->style->getStrokePaintServer();
    if (paint_server && dynamic_cast<SPGradient *>(paint_server)) {
        SPGradient *gradient = dynamic_cast<SPGradient *>(paint_server);
        if (!gradient)
            return;
        SPGradient *vectorGradient = gradient->getVector();
        if (vectorGradient) {
            if (vectorGradient->hasPatches()) {
                vectorGradient->ensureArray();
                std::unique_ptr<SPMeshNodeArray> nodeArray;
                if (auto mesh = dynamic_cast<SPMeshGradient *>(gradient)) {
                    nodeArray = std::make_unique<SPMeshNodeArray>(mesh);
                    extractMeshStops(nodeArray->nodes, object, "mesh");
                }

            } else {
                gradient = sp_gradient_get_forked_vector_if_necessary(gradient, true);
                if (!gradient)
                    return;
                gradient->ensureVector();
                manager->populateStopsMap(gradient->getFirstStop());//ObjectColorSet
            }
        }
        bool is_swatch = gradient->getVector()->isSwatch();
        std::string kind = "";
        if (is_swatch)
        {    kind = "swatch";
            // std::cout<<"swatches size : "<<gradient->getGradientVector().stops.size()<<std::endl;
        
        }
        else if (is<SPLinearGradient>(gradient))
            kind = "linear";
        else if (is<SPRadialGradient>(gradient))
            kind = "ridal";
        for (auto stop : gradient->getGradientVector().stops) {
            if (stop.color.has_value()) {
                // if(kind == "swatch") std::cout<<"swatch found : "<<stop.color.value().toString()<<std::endl;
                manager->populateMap(stop.color.value(), object, kind);//ObjectColorSet
            }
        }
    }
}

/*
* mesh_nodes is a vector of vector of stops so we loop over it normally 
* call populateStopsMap and populateMap to populate both maps 
*/
void ColorsExtractor::extractMeshStops(std::vector<std::vector<SPMeshNode *>>& mesh_nodes, SPObject *item, std::string kind)
{
    for (auto nodes : mesh_nodes) {
        for (auto node : nodes) {
            manager->populateStopsMap(node->stop);//ObjectColorSet
            if (node->color.has_value()) {
                manager->populateMap(node->color.value(), item, kind);//ObjectColorSet
            }
        }
    }
}

/*
* get root pattern then loop over its children and do the whole extraction process by calling
* extractObjectColors to check for spgroups in pattern children
* 
*/
void ColorsExtractor::extractPatternColors(SPPattern *pattern)
{
    SPPattern *root = pattern->rootPattern();
    for (auto &child : root->children) {
        extractObjectColors(&child, "pattern");
    }
}

/*
* extract marker id from marker to get it by herf from the xml tree
* then try to cast the result to spmarker 
* loop over the spmarker children and do the extraction process on every child
* by calling extractObjectColors
*/
void ColorsExtractor::extractMarkerColors(Glib::ustring marker, SPObject *object)
{
    if (marker.size() > 0 && object->document) {
        std::string marker_id = std::string(marker.c_str() + 4, std::strlen(marker.c_str()) - 5);
        SPObject *m = object->document->getObjectByHref(marker_id);
        if (!m) return;
        if (auto marker_obj = dynamic_cast<SPMarker *>(m)) {
            for (auto &child : marker_obj->item_list()) {
                extractObjectColors(&*child, "marker");
            }
        }
    } else
        return;
}

/*
* reset selected object colors to their original colors  all at once
* used when LP checkbox is unchecked
*/
void ObjectColorSet::revertToOriginalColors(bool is_reset_clicked)
{
    for (auto &[key, items] : _selected_colors) {
        if (is_reset_clicked)
            items.second.value().new_color = items.second.value().old_color;
        for (auto &item : items.first) {
            changeObjectColor(item,items.second.value().old_color);
        }
        recolorStops(key, items.second.value().old_color);
    }
}

/*
* convert selected object colors to the new choosen colors all at once
* used when LP checkbox is unchecked then checked again
*/
void ObjectColorSet::convertToRecoloredColors()
{
    for (auto [key, items] : _selected_colors) {
        if (items.second.has_value()) {
            Color new_color = items.second.value().new_color;
            for (auto &item : items.first) {
                changeObjectColor(item,new_color);
            }
            recolorStops(key, items.second.value().new_color);
        }
    }
}

/*
* loop over selection and lowers opacity for items with color
* that doesn't match the parameter color for when user hovers on
* any colorpreview in the list to highlight the hovered on colored objects
*/
void ObjectColorSet::changeOpacity(bool change_opacity , uint32_t color)
{
    for (auto &[key, value] : _selected_colors) {
        Color new_color = value.second.value().new_color;
        if(change_opacity && key != color)
            new_color.setOpacity(0.05);
        for (auto &item : value.first) {
            changeObjectColor(item, new_color);
        }
        recolorStops(key, new_color);
    }
}

/*
* get stops vector from the _gradient_stops map and loop over it to
* set them to the new color
*/
void ObjectColorSet::recolorStops(uint32_t old_color, Color new_color)
{
    auto stops_vector = _gradient_stops.find(old_color);
    if (stops_vector != _gradient_stops.end()) {
        for (auto &stop : stops_vector->second) {
            stop->setColor(new_color);
        }
    }
}

/*
* loop over stops list and populate the _gradient_stops
* it has a different type of access than the _selected_colors map 
* so it has a independent map as it stores just a part of the item not the whole item
* like _selected_colors map
*/
void ObjectColorSet::populateStopsMap(SPStop *stop)
{
    // g_message("populateStopsMap in");
    while (stop) {
        uint32_t color = stop->getColor().toRGBA();
        _gradient_stops[color].push_back(stop);
        stop = stop->getNextStop();
    }
}

/*
* populate _selected_colors map with the color as a string key with vector of objects that
* have the same color and a pair of colors that has the old and new colors of type color
* to ensure easy access on both colors
* 
*/
void ObjectColorSet::populateMap(Color color, SPObject *item, std::string kind)
{
    color.addOpacity();
    ColorRef ref {item, kind};
    ColorPair pair {color, color};
    uint32_t color_rgba = color.toRGBA();
    auto _selected = _selected_colors.find(color_rgba);
    // search if key exist and just push the object to the objects vector 
    if (_selected != _selected_colors.end()) {
        _selected->second.first.push_back(ref);
    } else { // create key and push the object and their color ref
        colors.push_back(color);
        color_wheel_colors_map[color_rgba]=colors.size()-1;
        _selected_colors.emplace(color_rgba, std::make_pair(std::vector<ColorRef>{ref}, pair));
    }
}



void ObjectColorSet::changeObjectColor(const ColorRef& item, Color color) 
{
    std::string c = color.toString(true);
    if (item.kind == "stop")
        return;
    std::string k = (item.kind.find("fill") != std::string::npos)
                        ? "fill"
                        : (item.kind.find("stroke") != std::string::npos ? "stroke" : "");
    if (k == "")
        return;

    SPCSSAttr *css = sp_repr_css_attr_new();
    sp_repr_css_set_property_string(css, k.c_str(), c);
    if (!item.item->getId()) // for handling text content that inheirts its style from parent
    {
        auto repr = item.item->parent->getRepr();
        sp_repr_css_change(repr, css, "style");
    } else
        sp_desktop_apply_css_recursive(item.item, css, true);
    sp_repr_css_attr_unref(css);
}



bool ObjectColorSet::findSelectedColor(uint32_t key_color)
{
    auto _selected = _selected_colors.find(key_color);
    if (_selected == _selected_colors.end())
        return false;
    else
        return true;
}

void ObjectColorSet::clearData()
{
    colors.clear();
    _gradient_stops.clear();
    _selected_colors.clear();
    color_wheel_colors_map.clear();
}

void ObjectColorSet::setSelectedNewColor(std::vector<Colors::Color> &new_colors) 
{
    for (auto &[key, value] : _selected_colors) {
        int index = color_wheel_colors_map[key];
        value.second.value().new_color = new_colors[index];
    }
}

const std::vector<ColorRef>& ObjectColorSet::getSelectedItems(uint32_t key_color)
{
    if(findSelectedColor(key_color))
        return _selected_colors[key_color].first;
    return {};
}

int ObjectColorSet::getColorIndex(uint32_t key_color)
{
    if (color_wheel_colors_map.find(key_color) != color_wheel_colors_map.end())
        return color_wheel_colors_map[key_color];
    return -1;
}


std::optional<Color> ObjectColorSet::getColor(int index)
{
    if (index < 0 || index >= colors.size())
        return std::nullopt;
    
    return colors[index];
}

void ObjectColorSet::setSelectedNewColor(uint32_t key_color , Color new_color) 
{
    _selected_colors[key_color].second.value().new_color = new_color;
}

std::optional<Color> ObjectColorSet::getSelectedNewColor(uint32_t key_color)
{
    auto _selected = _selected_colors.find(key_color);
    if (_selected != _selected_colors.end())
        return _selected->second.second.value().new_color;
    return std::nullopt;
}

RecolorArt::RecolorArt()
    : Gtk::Box()
    ,_notebook(*_builder->get_widget<Gtk::Notebook>("list-wheel-box"))
    ,_color_wheel_page(*_builder->get_widget<Gtk::Box>("color-wheel-page"))
    ,_color_wheel(Gtk::make_managed<MultiMarkerColorPlate>(std::make_shared<Colors::ColorSet>()))
    ,_color_list(*_builder->get_widget<Gtk::Box>("colors-list"))
    ,_reset(*_builder->get_widget<Gtk::Button>("reset"))
    ,_live_preview(*_builder->get_widget<Gtk::CheckButton>("liveP"))
{
    _desktop = SP_ACTIVE_DESKTOP;
    set_name("RecolorArt");
    append(get_widget<Gtk::Box>(_builder, "recolor-art"));
    _solid_colors->set(Color(0x000000ff));
    // when recolor widget is closed it resets opacity to mitigate the effect of getSelection function
    // and reshow selection boxes again
    signal_unmap().connect([&]() {
        if (_manager)
            _manager->changeOpacity();
        if (_desktop)
            _desktop->hideSelectionBoxes(false);
    });
    // hide selection boxes after widget gets mapped (this is why it connects to signal idle to activate after finishing mapping)
    signal_map().connect([&]() { Glib::signal_idle().connect_once([this]() { if (_desktop) _desktop->hideSelectionBoxes(true); }); });
    _color_wheel->connect_color_changed(static_cast<sigc::slot<void()>>([this]() {
        if(_is_updating) return; // to stop recuresive calling to signal if changed from the color list page
        uint32_t cc =  _color_wheel->getColor().toRGBA();
        Color c(cc,true); 
        if(_color_wheel->getActiveIndex() != -1) {
            int index = _color_wheel->getActiveIndex();
            if (!_manager->getColor(index).has_value())
                return;
            _current_color_id = _manager->getColor(index).value().toRGBA();
            auto idx = findColorItemByKey(_current_color_id);
            _selection_model->set_selected(idx.second);
            onColorPickerChanged(c, true);
            onOriginalColorClicked(_current_color_id);
            if (_color_wheel->getHueLock()) {
                if (_manager->isSelectedColorsEmpty())
                    return;
                std::vector<Colors::Color> new_colors = _color_wheel->getColors();
                _manager->setSelectedNewColor(new_colors);
                updateColorModel(new_colors);
                _manager->convertToRecoloredColors();
            }
        }
    }));
    _color_wheel->setRecolorWidget(this);
    // add hover opacity effect when hovering over markers in the wheel
    _color_wheel->connect_color_hovered(static_cast<sigc::slot<void()>>([this]() {
        uint32_t cc =  _color_wheel->getColor().toRGBA();
        Color c(cc,true); 
        if (_color_wheel->getHoverIndex() != -1) {
            int index = _color_wheel->getHoverIndex();
            if (!_manager->getColor(index).has_value())
                return;
            _current_color_id = _manager->getColor(index).value().toRGBA();
            _manager->changeOpacity(true , _current_color_id);
        }
        else 
         _manager->changeOpacity();
    }));



    layoutColorPicker();
    _live_preview.signal_toggled().connect(sigc::mem_fun(*this, &RecolorArt::onLivePreviewToggled));
    _live_preview.set_active(true);
    _reset.signal_clicked().connect(sigc::mem_fun(*this, &RecolorArt::onResetClicked));

    // setting up list view for the color list
    _list_view = _builder->get_widget<Gtk::ListView>("recolor-art-list");
    _color_model = Gio::ListStore<ColorItem>::create();
    _selection_model = Gtk::SingleSelection::create(_color_model);
    _color_factory = Gtk::SignalListItemFactory::create();

    // setup how the list item should look 
    _color_factory->signal_setup().connect([](Glib::RefPtr<Gtk::ListItem> const &list_item) {
        auto box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL);
        auto original = Gtk::make_managed<Gtk::Box>();
        auto arrow = Gtk::make_managed<Gtk::Image>();
        auto recolored = Gtk::make_managed<Gtk::Box>();

        auto original_preview = Gtk::make_managed<ColorPreview>(Color(0x00000000).toRGBA());
        auto recolored_preview = Gtk::make_managed<ColorPreview>(Color(0x00000000).toRGBA());

        auto type_box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL);
        type_box->set_spacing(2);
        type_box->set_margin_start(4);
        type_box->set_hexpand(false);
        type_box->set_vexpand(false);
        type_box->set_halign(Gtk::Align::START);
        type_box->set_valign(Gtk::Align::CENTER);
        type_box->get_style_context()->add_class("type_box");

        original_preview->set_hexpand(true);
        recolored_preview->set_hexpand(true);

        original_preview->set_vexpand(true);
        recolored_preview->set_vexpand(true);

        auto original_overlay = Gtk::make_managed<Gtk::Overlay>();

        original_overlay->set_child(*original_preview);
        original_overlay->add_overlay(*type_box);

        original->append(*original_overlay);
        recolored->append(*recolored_preview);

        original->set_hexpand(true);

        recolored->set_hexpand(true);

        arrow->set_from_icon_name(INKSCAPE_ICON("go-right"));
        arrow->set_halign(Gtk::Align::CENTER);
        arrow->set_valign(Gtk::Align::CENTER);
        arrow->set_margin_top(3);
        arrow->set_margin_start(6);
        arrow->set_margin_end(6);

        box->set_name("original-recolor-box");
        box->append(*original);
        box->append(*arrow);
        box->append(*recolored);
        list_item->set_data("typebox", type_box);
        list_item->set_child(*box);
    });

    // setup signals for the list item children after they are created
    _color_factory->signal_bind().connect([this](Glib::RefPtr<Gtk::ListItem> const &list_item) {
        auto item = std::dynamic_pointer_cast<ColorItem>(list_item->get_item());
        if (!item)
            return;

        auto box = dynamic_cast<Gtk::Box *>(list_item->get_child());
        if (!box || box->get_first_child() == nullptr || box->get_last_child() == nullptr)
            return;

        // for hover effect
        auto item_controller = Gtk::EventControllerMotion::create();
        item_controller->signal_enter().connect([box, item, this](double x, double y) { _manager->changeOpacity(true,item->key);});
        item_controller->signal_leave().connect([box, this]() { _manager->changeOpacity(); });

        box->add_controller(item_controller);

        auto original = dynamic_cast<Gtk::Box *>(box->get_first_child());
        auto recolored = dynamic_cast<Gtk::Box *>(box->get_last_child());

        if (original && recolored) {
            colorButtons(original, item->old_color, true);
            colorButtons(recolored, item->new_color);
            setUpTypeBox(static_cast<Gtk::Box *>(list_item->get_data("typebox")), item->old_color);

            original->set_name("original");
            recolored->set_name("recolored");

            auto original_click = Gtk::GestureClick::create();
            auto recolored_click = Gtk::GestureClick::create();

            original_click->signal_pressed().connect(
                [this, item, index = list_item->get_position()](gint n_press, gdouble x, gdouble y) {
                    _selection_model->set_selected(index);
                    onOriginalColorClicked(item->key);
                });

            recolored_click->signal_pressed().connect(
                [this, item, index = list_item->get_position()](gint n_press, gdouble x, gdouble y) {
                    _selection_model->set_selected(index);
                    onOriginalColorClicked(item->key);
                });

            original->add_controller(original_click);
            recolored->add_controller(recolored_click);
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

    _color_wheel_page.append(*_color_wheel);
    // _apply = _builder->get_widget<Gtk::Button>("apply");
    // _apply->signal_clicked().connect(sigc::mem_fun(*this, &RecolorArt::_onApplyButtonClicked));
}
RecolorArt::~RecolorArt() {}

void RecolorArt::setDesktop(SPDesktop *desktop)
{
    if (_desktop != desktop) {
        _desktop = desktop;
    }
    // g_message("setDesktop\n");
}

/*
* prepare color model by creating color items and populate the color model
* then push the _list_view to color list page to show it in the ui
*/
void RecolorArt::generateVisualList()
{
    _color_model->remove_all();
    std::vector<Glib::RefPtr<ColorItem>> items;
    for (auto &[key, value] : _manager->getSelectedColorsMap()) {
        auto old_color = value.second.value().old_color;
        auto new_color = value.second.value().new_color;
        items.push_back(ColorItem::create(key, old_color, new_color));
    }
    _color_model->splice(0,0,items);
    _color_list.append(*_list_view);
    if (_color_model->get_n_items() > 0) {
        _selection_model->set_selected(0);
    }
}

/*
* setup the layout of the colornotebook ui in the colorlist page
* connect _solid_colors to color changed signal and call the signal handler
*/
void RecolorArt::layoutColorPicker(std::shared_ptr<Colors::ColorSet> updated_color)
{
    _color_picker_wdgt = Gtk::make_managed<ColorNotebook>(_solid_colors);
    _color_picker_wdgt->set_visible(true);
    _color_picker_wdgt->set_label(_("<b>Selected Color</b>"));

    _solid_colors->signal_changed.connect([this]() { onColorPickerChanged(); });

    auto container = _builder->get_widget<Gtk::Box>("color-picker");
    if (container) {
        for (auto child : container->get_children())
            container->remove(*child);
        container->append(*_color_picker_wdgt);
    } else {
        g_warning("color picker not found");
    }
}

/*
* set colorpreview colors used in color factory signal bind
*
*/
void RecolorArt::colorButtons(Gtk::Box *button, Color color, bool is_original)
{
    if (button) {
        auto child =
            is_original
                ? dynamic_cast<ColorPreview *>(dynamic_cast<Gtk::Overlay *>(button->get_first_child())->get_child())
                : dynamic_cast<ColorPreview *>(button->get_first_child());
        if (child) {
            auto rgba = color.toRGBA();
            child->setRgba32(rgba);
        }
    }
}

/*
* set up the type box which shows the color usage in what kind (fill,strok,pattern...etc)
*/
void RecolorArt::setUpTypeBox(Gtk::Box *box, Color color)
{
    if (!box->get_children().empty())
        return;

    auto items = _manager->getSelectedItems(color.toRGBA());
    if (!items.empty()) {
        std::string size = "<b>" + std::to_string(items.size()) + "</b>";
        std::map<std::string,std::pair<int,std::string>> kinds;
        for (auto item : items) {
            if (item.kind == "fill") {
                kinds[INKSCAPE_ICON("object-fill")].first++;
                kinds[INKSCAPE_ICON("object-fill")].second = "fill";
            } else if (item.kind == "stroke") {
                kinds[INKSCAPE_ICON("object-stroke")].first++;
                kinds[INKSCAPE_ICON("object-stroke")].second = "stroke";
            } else if (item.kind == "mesh") {
                kinds[INKSCAPE_ICON("paint-gradient-mesh")].first++;
                kinds[INKSCAPE_ICON("paint-gradient-mesh")].second = "mesh";
            } else if (item.kind == "linear") {
                kinds[INKSCAPE_ICON("paint-gradient-linear")].first++;
                kinds[INKSCAPE_ICON("paint-gradient-linear")].second = "linear gradient";
            } else if (item.kind == "ridal") {
                kinds[INKSCAPE_ICON("paint-gradient-radial")].first++;
                kinds[INKSCAPE_ICON("paint-gradient-radial")].second = "radial gradient";
            } else if (item.kind.find("pattern") != std::string::npos) {
                kinds[INKSCAPE_ICON("paint-pattern")].first++;
                kinds[INKSCAPE_ICON("paint-pattern")].second = "pattern";
            } else if (item.kind.find("marker") != std::string::npos) {
                kinds[INKSCAPE_ICON("markers")].first++;
                kinds[INKSCAPE_ICON("markers")].second = "marker";
            } else if (item.kind.find("mask") != std::string::npos) {
                kinds[INKSCAPE_ICON("overlay-mask")].first++;
                kinds[INKSCAPE_ICON("overlay-mask")].second = "mask";
            } else if (item.kind.find("swatch") != std::string::npos) {
                size = "<b>" + std::to_string(items.size() / 2) + "</b>";
                kinds[INKSCAPE_ICON("paint-swatch")].first++;
                kinds[INKSCAPE_ICON("paint-swatch")].second = "swatch";
                // std::cout<<"Swatch : ";
                // std::cout<<item.item<<std::endl;
            }
        }
        Gtk::Label *label = Gtk::make_managed<Gtk::Label>();
        label->set_use_markup(true);
        label->set_markup(size);
        box->append(*label);
        std::string tooltip="";
        int sz = kinds.size() , s=0;
        for (auto [icon,pair] : kinds) {
            Gtk::Image *img = nullptr;
            img = Gtk::make_managed<Gtk::Image>();
            img->set_from_icon_name(icon);

            if (img) {
                if (icon == INKSCAPE_ICON("overlay-mask")) {
                    img->set_pixel_size(16);
                    img->set_halign(Gtk::Align::CENTER);
                    img->set_valign(Gtk::Align::CENTER);
                } else
                    img->set_pixel_size(8);
                box->append(*img);
                if(icon == INKSCAPE_ICON("paint-swatch")) pair.first/=2;
                tooltip+=std::to_string(pair.first)+" x "+pair.second;
                if(s!=sz-1)tooltip+="\n";

            }
            s++;
        }
        box->set_tooltip_text(tooltip);
    }
}



/*
* signal handler to set solid colors(color notebook at color list page),_color_picker_wdgt and the active index in 
* colorwheel page to the color of the colorpreview clicked
*/
void RecolorArt::onOriginalColorClicked(uint32_t color_id)
{
    if (_color_wheel && !_manager->isColorWheelColorsMapEmpty())
    {
        int index = _manager->getColorIndex(color_id);
        if (index > -1)
            _color_wheel->setActiveIndex(_manager->getColorIndex(color_id));
    }
    _current_color_id = color_id;
    std::optional<Color> color = _manager->getSelectedNewColor(color_id);
    if (color.has_value()) {
        _solid_colors->set(color.value());                          // update sliders under the colorwheel in the colorlist page
        _color_picker_wdgt->setCurrentColor(_solid_colors); /* solves the issue of needing to create new
         colornotebook every time the _solid_colors changes because it only changes the sliders not the
         color wheel it self in colornotebook */
    }
}

/*
* if LP is checked it searches for the items that has a key matching to the parameter color
* and loop on them to change their color lively 
* put the recolor action into the undo stack as well
*/
void RecolorArt::lpChecked(Color color, bool wheel)
{
    std::optional<Color> new_color = wheel ? color : _solid_colors->get();
    if (!new_color.has_value()) {
        return;
    }
    if (!_manager->findSelectedColor(_current_color_id)) {
        return;
    }
    _manager->setSelectedNewColor(_current_color_id,new_color.value());
    for (auto &item : _manager->getSelectedItems(_current_color_id)) {
        _manager->changeObjectColor(item,new_color.value());
    }
    _manager->recolorStops(_current_color_id, new_color.value());
    DocumentUndo::done(_desktop->getDocument(), _("Recolored items"), INKSCAPE_ICON("object-recolor-art"));
}
/*
* this is a signal handler for when solid color changes either in the sliders or the color wheels in 
* both notebook pages 
* searches for the selected color items then change them through lpchecked() function and update the pair
* in _selected_colors map
* sync the change through notebook pages what happens in one get updated in the other
* update color model item to refresh the listview ui
*/
void RecolorArt::onColorPickerChanged(Color color, bool wheel)
{
    std::optional<Color> new_color = wheel ? color : _solid_colors->get();
    if (!new_color.has_value()) {
        // g_message("there is no color");
        return;
    }
    std::string _color_string = new_color.value().toString();
    if (_manager->findSelectedColor(_current_color_id))
        _manager->setSelectedNewColor(_current_color_id,new_color.value());
    
    // apply changes to selected items 
    if (_live_preview.property_active()) {
        if (wheel)
            lpChecked(color, wheel);
        else
            lpChecked();
    }
    guint index = _selection_model->get_selected();
    Glib::RefPtr<ColorItem> item = nullptr;
    // if change is coming from colorlist page sync that to colorwheel page
    if (!wheel){
        if (!_manager || index < 0)
            return;
        item = _color_model->get_item(index);
        int i = _manager->getColorIndex(_current_color_id);
        if (i > -1) {
            _is_updating = true;
            _color_wheel->changeColor(i, new_color.value());
        }
    }
    else {  // if change is coming from colorwheel page sync that to colorlist page
        auto item_index = findColorItemByKey(_current_color_id);
        item = item_index.first;
        index = item_index.second;
    }
    if (!item) {
        g_message("ERROR: item is null");
        return;
    }
    // update colormodel item to refresh listview ui
    auto color_item = std::dynamic_pointer_cast<ColorItem>(item);
    auto new_item = ColorItem::create(color_item->key, color_item->old_color, new_color.value());
    _color_model->splice(index, 1, {new_item});
    _is_updating = false;
    // g_message("color picker changed");
}

/*
* update color model to refresh the listview ui with the new chossen colors
*/
void RecolorArt::updateColorModel(std::vector<Colors::Color> new_colors)
{
    std::vector<Glib::RefPtr<ColorItem>> new_colors_buttons;
    for (auto i = 0; i < _color_model->get_n_items(); i++) {
        auto item = _color_model->get_item(i);
        auto color_item = std::dynamic_pointer_cast<ColorItem>(item);
        int index = _manager->getColorIndex(color_item->key);
        auto new_item = ColorItem::create(color_item->key, color_item->old_color,
                                          new_colors.empty() ? color_item->old_color : new_colors[index]);
        new_colors_buttons.push_back(new_item);
    }
    _color_model->splice(0, _color_model->get_n_items(), new_colors_buttons);
}

/*
* finding a color model item by key 
*/
std::pair<Glib::RefPtr<ColorItem>, guint> RecolorArt::findColorItemByKey(uint32_t const &key)
{
    for (auto i = 0; i < _color_model->get_n_items(); i++) {
        auto item = _color_model->get_item(i);
        auto color_item = std::dynamic_pointer_cast<ColorItem>(item);
        if (key == color_item->key) {
            return {item, i};
        }
    }
    return {nullptr, -1};
}
/*
* signal function handler for reset button clicked
* that reset every thing to its original states
*/
void RecolorArt::onResetClicked()
{
    _color_wheel->toggleHueLock(false);
    _color_wheel->setLightness(100.0);
    _color_wheel->setSaturation(100.0);
    _color_wheel->setColor(_manager->getColors());
    updateColorModel();
    _manager->revertToOriginalColors(true);
    guint index = _selection_model->get_selected();
    auto item = _color_model->get_item(index);
    auto color_item = std::dynamic_pointer_cast<ColorItem>(item);

    onOriginalColorClicked(color_item->key);
}

/*
* apply recoloring when th LP check box is checked
* and get back to original colors when it is unchecked
*/
void RecolorArt::onLivePreviewToggled()
{
    _is_preview = _live_preview.property_active();
    if (_is_preview) {
        _manager->convertToRecoloredColors();
    } else {
        _manager->revertToOriginalColors();
    }
    // g_message(_is_preview ? "is true" : "is false");
    // g_message("LP toggled");
}
/*
* set paint selector to avoid recuresive signals calling
*/
void RecolorArt::setPaintSelector(PaintSelector *ps)
{
    _paint_selector = ps;
}

/*
* main function that :
* 1- clears old data
* 2- get selection items from desktop
* 3- unlink selection items if there are clones
* 4- call collect colors func
* 5- put the generated list in the UI
*/
void RecolorArt::performUpdate()
{
    if (!_desktop) return;
    for (auto child : _color_list.get_children()) {
        _color_list.remove(*child);
    }
    if(_manager) _manager->clearData(); 
    // _current_color_id = "";
    if (auto selection = _desktop->getSelection()) {
        if (_paint_selector)
            _paint_selector->set_change_selection(true);
        selection->unlinkRecursive(false, true, false);
        if (_paint_selector)
            _paint_selector->set_change_selection(false);
        std::vector<SPObject *> vec(selection->items().begin(), selection->items().end());
        _extractor->collectColors(vec);
        if (!_manager->isColorsEmpty())
            _color_wheel->setColor(_manager->getColors());
        if (!_manager->isSelectedColorsEmpty()) {
            generateVisualList();
            auto first_button_id = _manager->getFirstKey();
            onOriginalColorClicked(first_button_id);
        }
        // g_message("Performing Update\n");
    } else
        g_message("Desktop is NULL in Performupdate in recolor widegt\n");

}

} // namespace Widget
} // namespace UI
} // namespace Inkscape