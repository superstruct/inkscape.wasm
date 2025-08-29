// SPDX-License-Identifier: GPL-2.0-or-later

#include "object-colors.h"

#include "actions/actions-tools.h"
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


namespace Inkscape {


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
        if (change_opacity && key != color)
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
void ObjectColorSet::populateMap(Color color, SPObject *item,ObjectStyleType type, std::string kind)
{
    color.addOpacity();
    ColorRef ref {item, kind , type};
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
    // std::string k = (item.kind.find("fill") != std::string::npos)
    //                     ? "fill"
    //                     : (item.kind.find("stroke") != std::string::npos ? "stroke" : "");
    // if (k == "")
    //     return;

    SPCSSAttr *css = sp_repr_css_attr_new();
    sp_repr_css_set_property_string(css, item.kind.c_str(), c);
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
    std::vector<ColorRef> empty;
    if(findSelectedColor(key_color))
        return _selected_colors[key_color].first;
    return empty;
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

/*
* loops over the vector of objects , firstly try to dynamically cast the spobject to spitem
* if it is casted check if it is a mask or not if mask extract the spobjects 
* from it push into vector of spobjects then call collectColors recursivley with this vector
* after this it calls extractObjectColors on the object it self
*/
void ColorsExtractor::collectColors(std::vector<SPObject *>objects,ObjectStyleType type)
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
                collectColors(children_vec,ObjectStyleType::Mask);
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
                    collectColors(children_vec, type);
                    continue;
                }
                
            }
        }
        extractObjectColors(object, type);
    }
}

/*
* checks if object is an spgroup if it is loop over group's children
* call extractObjectColors recursivley on group's children
* if it is not group call extractObjectStyle
*/
void ColorsExtractor::extractObjectColors(SPObject *object, ObjectStyleType type)
{
    if (auto group = dynamic_cast<SPGroup *>(object)) {
        for (SPObject &child : group->children) {
            extractObjectColors(&child, type);
        }
    } else if (object) {
        extractObjectStyle(object, type);
    }
}

/*
* firstly extract the objects markers value which has 3 markers per object (optional)
* check for fill types (flat fill ,pattern fill , gradient fill) to populate the _selected_colors map
* do same for stroke types
*/
void ColorsExtractor::extractObjectStyle(SPObject *object, ObjectStyleType type)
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
        ObjectStyleType fill_type = (type == ObjectStyleType::None) ? ObjectStyleType::Fill : type;
        manager->populateMap(color, object,fill_type,"fill");//ObjectColorSet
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
        ObjectStyleType stroke_type = (type == ObjectStyleType::None) ? ObjectStyleType::Stroke : type;
        manager->populateMap(color, object,stroke_type, "stroke");//ObjectColorSet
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
                    extractMeshStops(nodeArray->nodes, object,ObjectStyleType::Mesh);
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
        ObjectStyleType type ;
        if (is_swatch)
        {    type = ObjectStyleType::Swatch;
            // std::cout<<"swatches size : "<<gradient->getGradientVector().stops.size()<<std::endl;

        } else if (is<SPLinearGradient>(gradient))
            type = ObjectStyleType::Linear;
        else if (is<SPRadialGradient>(gradient))
            type = ObjectStyleType::Radial;
        for (auto stop : gradient->getGradientVector().stops) {
            if (stop.color.has_value()) {
                // if(kind == "swatch") std::cout<<"swatch found : "<<stop.color.value().toString()<<std::endl;
                manager->populateMap(stop.color.value(), object, type, "stop"); // ObjectColorSet
            }
        }
    }
}

/*
* mesh_nodes is a vector of vector of stops so we loop over it normally 
* call populateStopsMap and populateMap to populate both maps 
*/
void ColorsExtractor::extractMeshStops(std::vector<std::vector<SPMeshNode *>>& mesh_nodes, SPObject *item, ObjectStyleType type)
{
    for (auto nodes : mesh_nodes) {
        for (auto node : nodes) {
            manager->populateStopsMap(node->stop);//ObjectColorSet
            if (node->color.has_value()) {
                manager->populateMap(node->color.value(), item, type , "stop");//ObjectColorSet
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
        extractObjectColors(&child,ObjectStyleType::Pattern);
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
                extractObjectColors(&*child, ObjectStyleType::Marker);
            }
        }
    } else
        return;
}

} // namespace Inkscape