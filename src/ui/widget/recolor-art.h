// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef WIDGET_RECOLOR_ART_H
#define WIDGET_RECOLOR_ART_H
/*
 *
 * Authors:
 *   Fatma Omara <ftomara647@gmail.com>
 *
 * Copyright (C) 2025 authors
 *
 */
#include <giomm/liststore.h>
#include <glibmm/refptr.h>
#include <glibmm/ustring.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/adjustment.h>
#include <gtkmm/scale.h>
#include <gtkmm/togglebutton.h>
#include <gtkmm/listview.h>
#include <gtkmm/gridview.h>
#include <gtkmm/notebook.h>
#include <gtkmm/signallistitemfactory.h>
#include <gtkmm/singleselection.h>
#include "ui/builder-utils.h"

#include "canvas.h"
#include "style-internal.h"
#include "style.h"
#include "ui/widget/paint-selector.h"
#include "ui/widget/ink-color-wheel.h"
#include "src/colors/color-set.h"

using namespace Inkscape::Colors;

namespace Inkscape::Colors {
class Color;
class ColorSet;
namespace Space {
class AnySpace;
}
} // namespace Inkscape::Colors

namespace Gtk {
class Widget;
class Builder;
class ListStore;
class Notebook;
} // namespace Gtk

class SPDesktop;

namespace Inkscape {
namespace UI {
namespace Tools {
class ToolBase;
}

namespace Widget {
class ColorNotebook;
class MultiMarkerColorPlate;

struct ColorRef
{
    SPObject *item;
    std::string kind;
};

struct ColorPair
{
    Color old_color;
    Color new_color;
};

struct ColorItem : public Glib::Object
{
    std::string key;
    Color old_color = Color(0x00000000);
    Color new_color = Color(0x00000000);

    static Glib::RefPtr<ColorItem> create(std::string const& k, Color const& old_c, Color const& new_c)
    {
        auto item = Glib::make_refptr_for_instance<ColorItem>(new ColorItem());
        item->key = k;
        item->old_color = old_c;
        item->new_color = new_c;
        return item;
    }
};

class DataManager
{
    public :
        using SelectedColorsMap =
            std::unordered_map<std::string, std::pair<std::vector<ColorRef>, std::optional<ColorPair>>>;
        DataManager(){}
        ~DataManager(){}
        void populateMap(Color color, SPObject *style, std::string kind);
        void revertToOriginalColors(bool is_reset_clicked = false);
        void convertToRecoloredColors();
        void populateStopsMap(SPStop *stop);
        void recolorStops(std::string old_color, Color new_color);
        void changeObjectColor(const ColorRef& item , std::string color);
        void changeOpacity(bool change_opacity = false , std::string color="");
        void setSelectedNewColor(std::string key_color,Color new_color);
        std::optional<Color> getSelectedNewColor(std::string key_color);
        bool findSelectedColor(std::string key_color);
        bool isSelectedColorsEmpty(){return _selected_colors.empty();}
        bool isGradientStopsEmpty(){return _gradient_stops.empty();}
        bool isColorWheelColorsMapEmpty(){return color_wheel_colors_map.empty();}
        bool isColorsEmpty(){return colors.empty();}
        void clearData();
        void setSelectedNewColor(std::vector<Colors::Color> &new_colors);
        std::string getFirstKey(){return _selected_colors.begin()->first;}
        const std::vector<ColorRef>& getSelectedItems(std::string key_color);
        int getColorIndex(std::string key_color);
        std::vector<Color>& getColors(){return colors;}
        std::optional<Color>getColor(int index);
        SelectedColorsMap& getSelectedColorsMap(){return _selected_colors;}
    private :
        SelectedColorsMap _selected_colors;
        std::unordered_map<std::string, std::vector<SPStop *>> _gradient_stops;
        std::vector<Color> colors;
        std::unordered_map<std::string, int> color_wheel_colors_map;
        
};

class ColorsExtractor 
{
public:
    ColorsExtractor(std::shared_ptr<DataManager> m){
        manager = m;
    };
    ~ColorsExtractor(){}
    void collectColors(std::vector<SPObject *> objects, std::string kind = "");

private:
    std::shared_ptr<DataManager> manager;
    void extractGradientStops(SPObject *object, bool isFill);
    void extractMeshStops(std::vector<std::vector<SPMeshNode *>> &mesh_nodes, SPObject *object, std::string kind);
    void extractObjectColors(SPObject *object, std::string kind = "");
    void extractObjectStyle(SPObject *object, std::string kind = "");
    void extractPatternColors(SPPattern *pattern);
    void extractMarkerColors(Glib::ustring marker, SPObject *object);
};



class RecolorArt : public Gtk::Box
{
private:
    SPDesktop *_desktop = nullptr;
    Glib::RefPtr<Gtk::Builder> _builder = create_builder("widget-recolor.ui");
    Gtk::Notebook &_notebook;
    Gtk::Box &_color_wheel_page;
    PaintSelector *_paint_selector;
    std::shared_ptr<Colors::ColorSet> _solid_colors = std::make_shared<Colors::ColorSet>();
    sigc::connection _solid_color_changed ; 
    Gtk::Box &_color_list ;
    Gtk::Button &_reset;
    Gtk::CheckButton &_live_preview;
    Inkscape::UI::Widget::ColorNotebook *_color_picker_wdgt = nullptr ;
    Gtk::ListView *_list_view = nullptr;
    std::string _current_color_id;
    bool _is_preview = false;

    Glib::RefPtr<Gio::ListStore<ColorItem>> _color_model;
    Glib::RefPtr<Gtk::SignalListItemFactory> _color_factory;
    Glib::RefPtr<Gtk::SingleSelection> _selection_model;

    std::shared_ptr<DataManager> _manager = std::make_shared<DataManager>();;
    std::unique_ptr<ColorsExtractor> _extractor = std::make_unique<ColorsExtractor>(_manager);;

    MultiMarkerColorPlate *_color_wheel = nullptr;
    
    int colors_index=0;
    bool _is_updating = false;
    bool _is_wheel_page = false;

    void generateVisualList();
    void layoutColorPicker(std::shared_ptr<Colors::ColorSet> updated_color = nullptr);
    void colorButtons(Gtk::Box *button, Color color, bool is_original = false);

    // signals handelrs
    void onOriginalColorClicked(std::string color_id);
    void onColorPickerChanged(Color color=Color(0x00000000) , bool wheel = false);
    void onLivePreviewToggled();
    void lpChecked(Color color=Color(0x00000000) , bool wheel = false);
    void setUpTypeBox(Gtk::Box *box, Color color);
    void updateColorModel(std::vector<Colors::Color> new_colors = std::vector<Colors::Color>{});
    std::pair<Glib::RefPtr<ColorItem>,guint> findColorItemByKey(const std::string& key);

public:
    RecolorArt();
    ~RecolorArt();
    void performUpdate();
    bool isInPreviewMode() { return _is_preview; }
    void setDesktop(SPDesktop *desktop);
    void setPaintSelector(PaintSelector *ps);
    void onResetClicked();
};

} // namespace Widget
} // namespace UI
} // namespace Inkscape

#endif // WIDGET_RECOLOR_ART_H
