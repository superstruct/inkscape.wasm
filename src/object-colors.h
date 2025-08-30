// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef WIDGET_OBJECT_COLORS_SET_H
#define WIDGET_OBJECT_COLORS_SET_H
/*
 *
 * Authors:
 *   Fatma Omara <ftomara647@gmail.com>
 *
 * Copyright (C) 2025 authors
 *
 */

 /**
  * this file is for the logic behind recolor-art.cpp/h widget 
  * extracting colors by the color extractor function populating maps in the object color set
  */
#include "ui/builder-utils.h"
#include "style-internal.h"
#include "style.h"
#include "src/colors/color-set.h"
#include "object/sp-mesh-array.h"

using namespace Inkscape::Colors;

namespace Inkscape::Colors {
class Color;
class ColorSet;
namespace Space {
class AnySpace;
}
} // namespace Inkscape::Colors



namespace Inkscape {
namespace Tools {
class ToolBase;
}

enum ObjectStyleType
{
    None,
    Fill,
    Stroke,
    Pattern,
    Swatch,
    Linear,
    Radial,
    Mesh,
    Mask,
    Marker,
};

struct ColorRef
{
    SPObject *item;
    std::string kind;
    ObjectStyleType type;
};

struct ColorPair
{
    Color old_color;
    Color new_color;
};




class ObjectColorSet
{
    public :
        using SelectedColorsMap =
            std::unordered_map<uint32_t, std::pair<std::vector<ColorRef>, std::optional<ColorPair>>>;
        ObjectColorSet(){}
        ~ObjectColorSet(){}
        void populateMap(Color color, SPObject *style,ObjectStyleType type, std::string kind);
        void revertToOriginalColors(bool is_reset_clicked = false);
        void convertToRecoloredColors();
        void populateStopsMap(SPStop *stop);
        void recolorStops(uint32_t old_color, Color new_color);
        void changeObjectColor(const ColorRef& item , Color color);
        void changeOpacity(bool change_opacity = false , uint32_t color= 0);
        void setSelectedNewColor(uint32_t key_color,Color new_color);
        std::optional<Color> getSelectedNewColor(uint32_t key_color);
        bool findSelectedColor(uint32_t key_color);
        bool isSelectedColorsEmpty(){return _selected_colors.empty();}
        bool isGradientStopsEmpty(){return _gradient_stops.empty();}
        bool isColorWheelColorsMapEmpty(){return color_wheel_colors_map.empty();}
        bool isColorsEmpty(){return colors.empty();}
        void clearData();
        void setSelectedNewColor(std::vector<Colors::Color> &new_colors);
        uint32_t getFirstKey(){return _selected_colors.begin()->first;}
        const std::vector<ColorRef>& getSelectedItems(uint32_t key_color);
        int getColorIndex(uint32_t key_color);
        std::vector<Color>& getColors(){return colors;}
        std::optional<Color>getColor(int index);
        SelectedColorsMap& getSelectedColorsMap(){return _selected_colors;}
        bool applyNewColorToSelection(uint32_t key_color,Color new_color);
    private :
        SelectedColorsMap _selected_colors;
        std::unordered_map<uint32_t, std::vector<SPStop *>> _gradient_stops;
        std::vector<Color> colors;
        std::unordered_map<uint32_t, int> color_wheel_colors_map;
        
};


class ColorsExtractor 
{
public:
    ColorsExtractor(std::shared_ptr<ObjectColorSet> m){
        manager = m;
    };
    ~ColorsExtractor(){}
    void collectColors(std::vector<SPObject *> objects, ObjectStyleType type = ObjectStyleType::None);

private:
    std::shared_ptr<ObjectColorSet> manager;
    void extractGradientStops(SPObject *object, bool isFill);
    void extractMeshStops(std::vector<std::vector<SPMeshNode *>> &mesh_nodes, SPObject *object, ObjectStyleType type);
    void extractObjectColors(SPObject *object, ObjectStyleType type = ObjectStyleType::None);
    void extractObjectStyle(SPObject *object, ObjectStyleType type = ObjectStyleType::None);
    void extractPatternColors(SPPattern *pattern);
    void extractMarkerColors(Glib::ustring marker, SPObject *object);
};

} // namespace Inkscape

#endif // WIDGET_OBJECT_COLORS_SET_H
