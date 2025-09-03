// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * PaintSelector: Generic paint selector widget.
 *//*
 * Authors:
 * see git history
 *   Lauris Kaplinski
 *   bulia byak <buliabyak@users.sf.net>
 *   John Cliff <simarilius@yahoo.com>
 *   Jon A. Cruz <jon@joncruz.org>
 *   Abhishek Sharma
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <gtkmm/object.h>
#include "ui/widget/color-picker-panel.h"
#define noSP_PS_VERBOSE

#include "paint-selector.h"

#include <glibmm/i18n.h>
#include <gtkmm/combobox.h>
#include <gtkmm/label.h>
#include <gtkmm/togglebutton.h>

#include "desktop-style.h"
#include "desktop.h"
#include "document.h"
#include "inkscape.h"
#include "object/sp-hatch.h"
#include "object/sp-linear-gradient.h"
#include "object/sp-mesh-gradient.h"
#include "object/sp-pattern.h"
#include "object/sp-use.h"
#include "object/sp-mask.h"
#include "object/sp-radial-gradient.h"
#include "object/sp-stop.h"
#include "path-prefix.h"
#include "pattern-manipulation.h"
#include "selection.h"
#include "style.h"
#include "svg/css-ostringstream.h"
#include "ui/icon-loader.h"
#include "ui/icon-names.h"
#include "ui/pack.h"
#include "ui/widget/color-notebook.h"
#include "ui/widget/gradient-editor.h"
#include "ui/widget/pattern-editor.h"
#include "ui/widget/swatch-selector.h"
#include "ui/widget/recolor-art.h"
#include "widgets/widget-sizes.h"

#ifdef SP_PS_VERBOSE
static gchar const *modeStrings[] = {
    "MODE_EMPTY",
    "MODE_MULTIPLE",
    "MODE_NONE",
    "MODE_SOLID_COLOR",
    "MODE_GRADIENT_LINEAR",
    "MODE_GRADIENT_RADIAL",
#ifdef WITH_MESH
    "MODE_GRADIENT_MESH",
#endif
    "MODE_PATTERN",
    "MODE_SWATCH",
    "MODE_UNSET",
    ".",
    ".",
};
#endif

namespace {
GtkWidget *ink_combo_box_new_with_model(GtkTreeModel *model)
{
    auto const combobox = Gtk::make_managed<Gtk::ComboBox>();
    gtk_combo_box_set_model(combobox->gobj(), model);
    return combobox->Gtk::Widget::gobj();
}
} // namespace

namespace Inkscape {
namespace UI {
namespace Widget {

class FillRuleRadioButton : public Gtk::ToggleButton {
  private:
    PaintSelector::FillRule _fillrule;

  public:
    FillRuleRadioButton() = default;
    FillRuleRadioButton(Gtk::ToggleButton &group) { set_group(group); }

    inline void set_fillrule(PaintSelector::FillRule fillrule) { _fillrule = fillrule; }
    inline PaintSelector::FillRule get_fillrule() const { return _fillrule; }
};

class StyleToggleButton : public Gtk::ToggleButton {
  private:
    PaintSelector::Mode _style;

  public:
    inline void set_style(PaintSelector::Mode style) { _style = style; }
    inline PaintSelector::Mode get_style() const { return _style; }
};

static bool isPaintModeGradient(PaintSelector::Mode mode)
{
    bool isGrad = (mode == PaintSelector::MODE_GRADIENT_LINEAR) || (mode == PaintSelector::MODE_GRADIENT_RADIAL) ||
                  (mode == PaintSelector::MODE_SWATCH);

    return isGrad;
}

GradientSelectorInterface *PaintSelector::getGradientFromData() const
{
    if (_mode == PaintSelector::MODE_SWATCH && _selector_swatch) {
        return _selector_swatch->getGradientSelector();
    }
    return _selector_gradient;
}

#define XPAD 4
#define YPAD 1

PaintSelector::PaintSelector(FillOrStroke kind, std::shared_ptr<Colors::ColorSet> colors)
    : _selected_colors(std::move(colors))
    , _recolorArtWdgt_1(Gtk::make_managed<RecolorArt>())
    , _recolorArtWdgt_2(Gtk::make_managed<RecolorArt>())
    , _recolorArtWdgt_3(Gtk::make_managed<RecolorArt>())
    , _recolorArtWdgt_4(Gtk::make_managed<RecolorArt>())
    , _recolorArtWdgt_5(Gtk::make_managed<RecolorArt>())
    , _recolorButtonTriger_1(Gtk::make_managed<Gtk::Button>())
    , _recolorButtonTriger_2(Gtk::make_managed<Gtk::Button>())
    , _recolorButtonTriger_3(Gtk::make_managed<Gtk::Button>())
    , _recolorButtonTriger_4(Gtk::make_managed<Gtk::Button>())
    , _recolorButtonTriger_5(Gtk::make_managed<Gtk::Button>())
    , _recolorPopOver_1(Gtk::make_managed<Gtk::Popover>())
    , _recolorPopOver_2(Gtk::make_managed<Gtk::Popover>())
    , _recolorPopOver_3(Gtk::make_managed<Gtk::Popover>())
    , _recolorPopOver_4(Gtk::make_managed<Gtk::Popover>())
    , _recolorPopOver_5(Gtk::make_managed<Gtk::Popover>())
{
    
    set_orientation(Gtk::Orientation::VERTICAL);

    _mode = static_cast<PaintSelector::Mode>(-1); // huh?  do you mean 0xff?  --  I think this means "not in the enum"

    /* Paint style button box */
    _style = Gtk::make_managed<Gtk::Box>();
    _style->set_name("PaintSelector");
    _style->set_visible(true);
    UI::pack_start(*this, *_style, false, false);

    /* Buttons */
    _none = style_button_add(INKSCAPE_ICON("paint-none"), PaintSelector::MODE_NONE, _("No paint"));
    _solid = style_button_add(INKSCAPE_ICON("paint-solid"), PaintSelector::MODE_SOLID_COLOR, _("Flat color"));
    _gradient = style_button_add(INKSCAPE_ICON("paint-gradient-linear"), PaintSelector::MODE_GRADIENT_LINEAR,
                                 _("Linear gradient"));
    _radial = style_button_add(INKSCAPE_ICON("paint-gradient-radial"), PaintSelector::MODE_GRADIENT_RADIAL,
                               _("Radial gradient"));
#ifdef WITH_MESH
    _mesh =
        style_button_add(INKSCAPE_ICON("paint-gradient-mesh"), PaintSelector::MODE_GRADIENT_MESH, _("Mesh gradient"));
#endif
    _pattern = style_button_add(INKSCAPE_ICON("paint-pattern"), PaintSelector::MODE_PATTERN, _("Pattern"));
    _swatch = style_button_add(INKSCAPE_ICON("paint-swatch"), PaintSelector::MODE_SWATCH, _("Swatch"));
    _unset = style_button_add(INKSCAPE_ICON("paint-unknown"), PaintSelector::MODE_UNSET,
                              _("Unset paint (make it undefined so it can be inherited)"));

    /* Fillrule */
    {
        _fillrulebox = Gtk::make_managed<Gtk::Box>();
        UI::pack_end(*_style, *_fillrulebox, true, false);

        _evenodd = Gtk::make_managed<FillRuleRadioButton>();
        _evenodd->set_has_frame(false);
        // TRANSLATORS: for info, see http://www.w3.org/TR/2000/CR-SVG-20000802/painting.html#FillRuleProperty
        _evenodd->set_tooltip_text(
            _("Any path self-intersections or subpaths create holes in the fill (fill-rule: evenodd)"));
        _evenodd->set_fillrule(PaintSelector::FILLRULE_EVENODD);
        _evenodd->set_image_from_icon_name("fill-rule-even-odd", Gtk::IconSize::NORMAL); // Previously GTK_ICON_SIZE_MENU
        UI::pack_start(*_fillrulebox, *_evenodd, false, false);
        _evenodd->signal_toggled().connect(
            sigc::bind(sigc::mem_fun(*this, &PaintSelector::fillrule_toggled), _evenodd));

        _nonzero = Gtk::make_managed<FillRuleRadioButton>();
        _nonzero->set_group(*_evenodd);
        _nonzero->set_has_frame(false);
        // TRANSLATORS: for info, see http://www.w3.org/TR/2000/CR-SVG-20000802/painting.html#FillRuleProperty
        _nonzero->set_tooltip_text(_("Fill is solid unless a subpath is counterdirectional (fill-rule: nonzero)"));
        _nonzero->set_fillrule(PaintSelector::FILLRULE_NONZERO);
        _nonzero->set_image_from_icon_name("fill-rule-nonzero", Gtk::IconSize::NORMAL); // Previously GTK_ICON_SIZE_MENU
        UI::pack_start(*_fillrulebox, *_nonzero, false, false);
        _nonzero->signal_toggled().connect(
            sigc::bind(sigc::mem_fun(*this, &PaintSelector::fillrule_toggled), _nonzero));
    }

    /* Frame */
    _label = Gtk::make_managed<Gtk::Label>("");
    auto const lbbox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 0);
    _label->set_visible(true);
    UI::pack_start(*lbbox, *_label, false, false, 4);
    UI::pack_start(*this, *lbbox, false, false, 4);

    _frame = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL);
    _frame->set_visible(true);
    UI::pack_start(*this, *_frame, true, true);

    _selected_colors->signal_grabbed.connect(sigc::mem_fun(*this, &PaintSelector::onSelectedColorGrabbed));
    _selected_colors->signal_released.connect(sigc::mem_fun(*this, &PaintSelector::onSelectedColorReleased));
    _selected_colors->signal_changed.connect(sigc::mem_fun(*this, &PaintSelector::onSelectedColorChanged));

    // from _new function
    setMode(PaintSelector::MODE_MULTIPLE);

    _fillrulebox->set_visible(kind == FILL);
    

    setupRecolorButton(_recolorButtonTriger_1, _recolorPopOver_1, _recolorArtWdgt_1);
    setupRecolorButton(_recolorButtonTriger_2, _recolorPopOver_2, _recolorArtWdgt_2);
    setupRecolorButton(_recolorButtonTriger_3, _recolorPopOver_3, _recolorArtWdgt_3);
    setupRecolorButton(_recolorButtonTriger_4, _recolorPopOver_4, _recolorArtWdgt_4);
    setupRecolorButton(_recolorButtonTriger_5, _recolorPopOver_5, _recolorArtWdgt_5);

    _recolorButtonTriger_1->signal_clicked().connect([this]() {
        _recolorPopOver_1->popup();
        _recolorArtWdgt_1->performUpdate();
    });

    _recolorButtonTriger_2->signal_clicked().connect([this]() {
        _recolorPopOver_2->popup();
        _recolorArtWdgt_2->performUpdate();
    });

    _recolorButtonTriger_3->signal_clicked().connect([this]() {
        _recolorPopOver_3->popup();
        _recolorArtWdgt_3->performUpdate();
    });

     _recolorButtonTriger_4->signal_clicked().connect([this]() {
        _recolorPopOver_4->popup();
        _recolorArtWdgt_4->performUpdate();
    });

    _recolorButtonTriger_5->signal_clicked().connect([this]() {
        _recolorPopOver_5->popup();
        _recolorArtWdgt_5->performUpdate();
    });

    _frame->append(*_recolorButtonTriger_1);
    _recolorButtonTriger_1->hide();
    setDesktop(SP_ACTIVE_DESKTOP);
}
PaintSelector::~PaintSelector() {
    if (_selection_changed_connection) {
        _selection_changed_connection.disconnect();
    }
}
void PaintSelector::setDesktop(SPDesktop *desktop)
{
    if (_desktop == desktop) return;
    
    if (_recolorPopOver_1) _recolorPopOver_1->popdown();
    if (_recolorPopOver_2) _recolorPopOver_2->popdown();
    if (_recolorPopOver_3) _recolorPopOver_3->popdown();
    if (_recolorPopOver_4) _recolorPopOver_4->popdown();
    if (_recolorPopOver_5) _recolorPopOver_5->popdown();
    
    if (_selection_changed_connection) {
        _selection_changed_connection.disconnect();
    }
    
    _desktop = desktop;  
    
    if (_desktop) { 
        auto selection = _desktop->getSelection();
        if (selection) {
            _selection_changed_connection = 
                selection->connectChanged(sigc::mem_fun(*this, &PaintSelector::onSelectionChanged));
        }
    }
    
    if (_recolorArtWdgt_1) _recolorArtWdgt_1->setDesktop(_desktop);
    if (_recolorArtWdgt_2) _recolorArtWdgt_2->setDesktop(_desktop);
    if (_recolorArtWdgt_3) _recolorArtWdgt_3->setDesktop(_desktop);
    if (_recolorArtWdgt_4) _recolorArtWdgt_4->setDesktop(_desktop);
    if (_recolorArtWdgt_5) _recolorArtWdgt_5->setDesktop(_desktop);
}

StyleToggleButton *PaintSelector::style_button_add(gchar const *pixmap, PaintSelector::Mode mode, gchar const *tip)
{
    auto const b = Gtk::make_managed<StyleToggleButton>();
    b->set_tooltip_text(tip);
    b->set_visible(true);
    b->set_has_frame(false);
    b->set_style(mode);
    if (_none) {
        b->set_group(*_none);
    }

    b->set_image_from_icon_name(pixmap, Gtk::IconSize::NORMAL); // Previously GTK_ICON_SIZE_BUTTON

    UI::pack_start(*_style, *b, false, false);
    b->signal_toggled().connect(sigc::bind(sigc::mem_fun(*this, &PaintSelector::style_button_toggled), b));

    return b;
}

void PaintSelector::style_button_toggled(StyleToggleButton *tb)
{
    if (!_update && tb->get_active()) {
        // button toggled: explicit user action where fill/stroke style change is initiated/requested
        set_mode_ex(tb->get_style(), true);
    }
}

void PaintSelector::fillrule_toggled(FillRuleRadioButton *tb)
{
    if (!_update && tb->get_active()) {
        auto fr = tb->get_fillrule();
        _signal_fillrule_changed.emit(fr);
    }
}

void PaintSelector::setMode(Mode mode)
{
    if ((_recolorPopOver_1->get_visible() || _recolorPopOver_2->get_visible() || _recolorPopOver_3->get_visible() ||
         _recolorPopOver_4->get_visible()) &&
        checkSelection(_desktop->getSelection()))
        return;
    set_mode_ex(mode, false);
}

void PaintSelector::set_mode_ex(Mode mode, bool switch_style) {
    if (_mode != mode) {
        _update = true;
        _label->set_visible(true);
#ifdef SP_PS_VERBOSE
        g_print("Mode change %d -> %d   %s -> %s\n", _mode, mode, modeStrings[_mode], modeStrings[mode]);
#endif
        switch (mode) {
            case MODE_EMPTY:
                set_mode_empty();
                break;
            case MODE_MULTIPLE:
                set_mode_multiple();
                break;
            case MODE_NONE:
                set_mode_none();
                break;
            case MODE_SOLID_COLOR:
                set_mode_color();
                break;
            case MODE_GRADIENT_LINEAR:
            case MODE_GRADIENT_RADIAL:
                set_mode_gradient(mode);
                break;
#ifdef WITH_MESH
            case MODE_GRADIENT_MESH:
                set_mode_mesh(mode);
                break;
#endif
            case MODE_PATTERN:
                set_mode_pattern(mode);
                break;
            case MODE_HATCH:
                set_mode_hatch(mode);
                break;
            case MODE_SWATCH:
                set_mode_swatch(mode);
                break;
            case MODE_UNSET:
                set_mode_unset();
                break;
            default:
                g_warning("file %s: line %d: Unknown paint mode %d", __FILE__, __LINE__, mode);
                break;
        }
        _mode = mode;
        _signal_mode_changed.emit(_mode, switch_style);
        if (_desktop) {
            if (auto sel = _desktop->getSelection()) {
                onSelectionChanged(sel);
            }
        }
        _update = false;
    }
}

void PaintSelector::setFillrule(FillRule fillrule)
{
    if (_fillrulebox) {
        // TODO this flips widgets but does not use a member to store state. Revisit
        _evenodd->set_active(fillrule == FILLRULE_EVENODD);
        _nonzero->set_active(fillrule == FILLRULE_NONZERO);
    }
}

void PaintSelector::setSwatch(SPGradient *vector)
{
#ifdef SP_PS_VERBOSE
    g_print("PaintSelector set SWATCH\n");
#endif
    setMode(MODE_SWATCH);

    if (_selector_swatch) {
        _selector_swatch->setVector((vector) ? vector->document : nullptr, vector);
    }
}

void PaintSelector::setGradientLinear(SPGradient *vector, SPLinearGradient* gradient, SPStop* selected)
{
#ifdef SP_PS_VERBOSE
    g_print("PaintSelector set GRADIENT LINEAR\n");
#endif
    setMode(MODE_GRADIENT_LINEAR);

    auto gsel = getGradientFromData();

    gsel->setMode(GradientSelector::MODE_LINEAR);
    gsel->setGradient(gradient);
    gsel->setVector((vector) ? vector->document : nullptr, vector);
    gsel->selectStop(selected);
}

void PaintSelector::setGradientRadial(SPGradient *vector, SPRadialGradient* gradient, SPStop* selected)
{
#ifdef SP_PS_VERBOSE
    g_print("PaintSelector set GRADIENT RADIAL\n");
#endif
    setMode(MODE_GRADIENT_RADIAL);

    auto gsel = getGradientFromData();

    gsel->setMode(GradientSelector::MODE_RADIAL);
    gsel->setGradient(gradient);
    gsel->setVector((vector) ? vector->document : nullptr, vector);
    gsel->selectStop(selected);
}

#ifdef WITH_MESH
void PaintSelector::setGradientMesh(SPMeshGradient *array)
{
#ifdef SP_PS_VERBOSE
    g_print("PaintSelector set GRADIENT MESH\n");
#endif
    setMode(MODE_GRADIENT_MESH);

    // GradientSelector *gsel = getGradientFromData(this);

    // gsel->setMode(GradientSelector::MODE_GRADIENT_MESH);
    // gsel->setVector((mesh) ? mesh->document : 0, mesh);
}
#endif

void PaintSelector::setGradientProperties(SPGradientUnits units, SPGradientSpread spread)
{
    g_return_if_fail(isPaintModeGradient(_mode));

    auto gsel = getGradientFromData();
    gsel->setUnits(units);
    gsel->setSpread(spread);
}

void PaintSelector::getGradientProperties(SPGradientUnits &units, SPGradientSpread &spread) const
{
    g_return_if_fail(isPaintModeGradient(_mode));

    auto gsel = getGradientFromData();
    units = gsel->getUnits();
    spread = gsel->getSpread();
}


SPGradient *PaintSelector::getGradientVector()
{
    SPGradient *vect = nullptr;

    if (isPaintModeGradient(_mode)) {
        auto gsel = getGradientFromData();
        vect = gsel->getVector();
    }

    return vect;
}


void PaintSelector::pushAttrsToGradient(SPGradient *gr) const
{
    SPGradientUnits units = SP_GRADIENT_UNITS_OBJECTBOUNDINGBOX;
    SPGradientSpread spread = SP_GRADIENT_SPREAD_PAD;
    getGradientProperties(units, spread);
    gr->setUnits(units);
    gr->setSpread(spread);
    gr->updateRepr();
}

void PaintSelector::clear_frame()
{
    if (_selector_solid_color) {
        _selector_solid_color->set_visible(false);
    }
    if (_selector_gradient) {
        _selector_gradient->set_visible(false);
    }
    if (_selector_mesh) {
        _selector_mesh->set_visible(false);
    }
    if (_selector_pattern) {
        _selector_pattern->set_visible(false);
    }
    if (_selector_swatch) {
        _selector_swatch->set_visible(false);
    }
}

// ColorPickerPanel* pp = 0;

void PaintSelector::set_mode_empty()
{
    set_style_buttons(nullptr);
    _style->set_sensitive(false);
    clear_frame();
    _label->set_markup(_("<b>No objects</b>"));

// if (!pp) {
//     pp = ColorPickerPanel::create(); // Gtk::make_managed<ColorPlate>();
//     pp->set_expand();
//     // pp->set_size_request(520,460);
//     _frame->append(*pp);
// }
}

void PaintSelector::set_mode_multiple()
{
    set_style_buttons(nullptr);
    _style->set_sensitive(true);
    clear_frame();
    _label->set_markup(_("<b>Multiple styles</b>"));
}

void PaintSelector::set_mode_unset()
{
    set_style_buttons(_unset);
    _style->set_sensitive(true);
    clear_frame();
    _label->set_markup(_("<b>Paint is undefined</b>"));
}

void PaintSelector::set_mode_none()
{
    set_style_buttons(_none);
    _style->set_sensitive(true);
    clear_frame();
    _label->set_markup(_("<b>No paint</b>"));
}

/* Color paint */

void PaintSelector::onSelectedColorGrabbed() { _signal_grabbed.emit(); }
void PaintSelector::onSelectedColorReleased() { _signal_released.emit(); }

void PaintSelector::onSelectedColorChanged()
{
    if (_updating_color)
        return;

    if (_mode == MODE_SOLID_COLOR) {
        if (_selected_colors->isGrabbed()) {
            _signal_dragged.emit();
        } else {
            _signal_changed.emit();
        }
    } else {
        g_warning("PaintSelector::onSelectedColorChanged(): selected color changed while not in color selection mode");
    }
}

void PaintSelector::set_mode_color()
{
    using Inkscape::UI::Widget::ColorNotebook;

    if (_mode == PaintSelector::MODE_SWATCH) {
        auto gsel = getGradientFromData();
        if (gsel) {
            SPGradient *gradient = gsel->getVector();

            // Gradient can be null if object paint is changed externally (ie. with a color picker tool)
            if (gradient) {
                _selected_colors->block();
                _selected_colors->clear();
                _selected_colors->set(gradient->getFirstStop()->getId(), gradient->getFirstStop()->getColor());
                _selected_colors->unblock();
            }
        }
    }

    set_style_buttons(_solid);
    _style->set_sensitive(true);

    if (_mode == PaintSelector::MODE_SOLID_COLOR) {
        /* Already have color selector */
        // Do nothing
    } else {
        clear_frame();

        /* Create new color selector */
        /* Create vbox */
        if (!_selector_solid_color) {
            _selector_solid_color = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);

            /* Color selector */
            auto const color_selector = Gtk::make_managed<ColorNotebook>(_selected_colors);
            color_selector->set_visible(true);
            UI::pack_start(*_selector_solid_color, *color_selector, true, true);
            UI::pack_start(*_selector_solid_color, *_recolorButtonTriger_2, false, false);
            _recolorButtonTriger_2->hide();

            /* Pack everything to frame */
            _frame->append(*_selector_solid_color);
            color_selector->set_label(_("<b>Flat color</b>"));
        }

        _selector_solid_color->set_visible(true);
        _selector_solid_color->set_vexpand(false);
    }

    _label->set_markup(""); //_("<b>Flat color</b>"));
    _label->set_visible(false);

#ifdef SP_PS_VERBOSE
    g_print("Color req\n");
#endif
}

/* Gradient */

void PaintSelector::gradient_grabbed() { _signal_grabbed.emit(); }

void PaintSelector::gradient_dragged() { _signal_dragged.emit(); }

void PaintSelector::gradient_released() { _signal_released.emit(); }

void PaintSelector::gradient_changed(SPGradient * /* gr */) { _signal_changed.emit(); }

void PaintSelector::set_mode_gradient(PaintSelector::Mode mode)
{
    if (mode == PaintSelector::MODE_GRADIENT_LINEAR) {
        set_style_buttons(_gradient);
    } else if (mode == PaintSelector::MODE_GRADIENT_RADIAL) {
        set_style_buttons(_radial);
    }
    _style->set_sensitive(true);

    if ((_mode == PaintSelector::MODE_GRADIENT_LINEAR) || (_mode == PaintSelector::MODE_GRADIENT_RADIAL)) {
        // do nothing - the selector should already be a GradientSelector
    } else {
        clear_frame();
        if (!_selector_gradient) {
            /* Create new gradient selector */
            try {
                _selector_gradient = Gtk::make_managed<GradientEditor>("/gradient-edit", /*TODO*/Space::Type::HSL, false, true);
                _selector_gradient->set_visible(true);
                _selector_gradient->signal_grabbed().connect(sigc::mem_fun(*this, &PaintSelector::gradient_grabbed));
                _selector_gradient->signal_dragged().connect(sigc::mem_fun(*this, &PaintSelector::gradient_dragged));
                _selector_gradient->signal_released().connect(sigc::mem_fun(*this, &PaintSelector::gradient_released));
                _selector_gradient->signal_changed().connect(sigc::mem_fun(*this, &PaintSelector::gradient_changed));
                _selector_gradient->signal_stop_selected().connect([this](SPStop* stop) { _signal_stop_selected.emit(stop); });
                /* Pack everything to frame */
                _selector_gradient->getColorBox().append(*_recolorButtonTriger_3);
                _recolorButtonTriger_3->hide();
                _frame->append(*_selector_gradient);
            }
            catch (std::exception& ex) {
                g_error("Creation of GradientEditor widget failed: %s.", ex.what());
                throw;
            }
        } else {
            // Necessary when creating new gradients via the Fill and Stroke dialog
            _selector_gradient->setVector(nullptr, nullptr);
        }
        _selector_gradient->set_visible(true);
    }

    /* Actually we have to set option menu history here */
    if (mode == PaintSelector::MODE_GRADIENT_LINEAR) {
        _selector_gradient->setMode(GradientSelector::MODE_LINEAR);
        _label->set_markup(_("<b>Linear gradient</b>"));
        _label->set_visible();
    } else if (mode == PaintSelector::MODE_GRADIENT_RADIAL) {
        _selector_gradient->setMode(GradientSelector::MODE_RADIAL);
        _label->set_markup(_("<b>Radial gradient</b>"));
        _label->set_visible();
    }

#ifdef SP_PS_VERBOSE
    g_print("Gradient req\n");
#endif
}

// ************************* MESH ************************
#ifdef WITH_MESH
void PaintSelector::mesh_destroy(GtkWidget *widget, PaintSelector * /*psel*/)
{
    // drop our reference to the mesh menu widget
    g_object_unref(G_OBJECT(widget));
}

void PaintSelector::mesh_change(GtkWidget * /*widget*/, PaintSelector *psel) { psel->_signal_changed.emit(); }


/**
 *  Returns a list of meshes in the defs of the given source document as a vector
 */
static std::vector<SPMeshGradient *> ink_mesh_list_get(SPDocument *source)
{
    std::vector<SPMeshGradient *> pl;
    if (source == nullptr)
        return pl;


    std::vector<SPObject *> meshes = source->getResourceList("gradient");
    for (auto meshe : meshes) {
        if (is<SPMeshGradient>(meshe) && cast<SPGradient>(meshe) == cast<SPGradient>(meshe)->getArray()) { // only if this is a
                                                                                                 // root mesh
            pl.push_back(cast<SPMeshGradient>(meshe));
        }
    }
    return pl;
}

/**
 * Adds menu items for mesh list.
 */
static void sp_mesh_menu_build(GtkWidget *combo, std::vector<SPMeshGradient *> &mesh_list, SPDocument * /*source*/)
{
    GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
    GtkTreeIter iter;

    for (auto i : mesh_list) {

        Inkscape::XML::Node *repr = i->getRepr();

        gchar const *meshid = repr->attribute("id");
        gchar const *label = meshid;

        // Only relevant if we supply a set of canned meshes.
        gboolean stockid = false;
        if (repr->attribute("inkscape:stockid")) {
            label = _(repr->attribute("inkscape:stockid"));
            stockid = true;
        }

        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter, COMBO_COL_LABEL, label, COMBO_COL_STOCK, stockid, COMBO_COL_MESH, meshid,
                           COMBO_COL_SEP, FALSE, -1);
    }
}

/**
 * Pick up all meshes from source, except those that are in
 * current_doc (if non-NULL), and add items to the mesh menu.
 */
static void sp_mesh_list_from_doc(GtkWidget *combo, SPDocument * /*current_doc*/, SPDocument *source,
                                  SPDocument * /*mesh_doc*/)
{
    std::vector<SPMeshGradient *> pl = ink_mesh_list_get(source);
    sp_mesh_menu_build(combo, pl, source);
}


static void ink_mesh_menu_populate_menu(GtkWidget *combo, SPDocument *doc)
{
    static SPDocument *meshes_doc = nullptr;

    // If we ever add a list of canned mesh gradients, uncomment following:

    // find and load meshes.svg
    // if (meshes_doc == NULL) {
    //     char *meshes_source = g_build_filename(INKSCAPE_MESHESDIR, "meshes.svg", NULL);
    //     if (Inkscape::IO::file_test(meshes_source, G_FILE_TEST_IS_REGULAR)) {
    //         meshes_doc = SPDocument::createNewDoc(meshes_source, FALSE);
    //     }
    //     g_free(meshes_source);
    // }

    // suck in from current doc
    sp_mesh_list_from_doc(combo, nullptr, doc, meshes_doc);

    // add separator
    // {
    //     GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
    //     GtkTreeIter iter;
    //     gtk_list_store_append (store, &iter);
    //     gtk_list_store_set(store, &iter,
    //             COMBO_COL_LABEL, "", COMBO_COL_STOCK, false, COMBO_COL_MESH, "", COMBO_COL_SEP, true, -1);
    // }

    // suck in from meshes.svg
    // if (meshes_doc) {
    //     doc->ensureUpToDate();
    //     sp_mesh_list_from_doc ( combo, doc, meshes_doc, NULL );
    // }
}


static GtkWidget *ink_mesh_menu(GtkWidget *combo)
{
    SPDocument *doc = SP_ACTIVE_DOCUMENT;

    GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
    GtkTreeIter iter;

    if (!doc) {

        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter, COMBO_COL_LABEL, _("No document selected"), COMBO_COL_STOCK, false,
                           COMBO_COL_MESH, "", COMBO_COL_SEP, false, -1);
        gtk_widget_set_sensitive(combo, FALSE);

    } else {

        ink_mesh_menu_populate_menu(combo, doc);
        gtk_widget_set_sensitive(combo, TRUE);
    }

    // Select the first item that is not a separator
    if (gtk_tree_model_get_iter_first(GTK_TREE_MODEL(store), &iter)) {
        gboolean sep = false;
        gtk_tree_model_get(GTK_TREE_MODEL(store), &iter, COMBO_COL_SEP, &sep, -1);
        if (sep) {
            gtk_tree_model_iter_next(GTK_TREE_MODEL(store), &iter);
        }
        gtk_combo_box_set_active_iter(GTK_COMBO_BOX(combo), &iter);
    }

    return combo;
}


/*update mesh list*/
void PaintSelector::updateMeshList(SPMeshGradient *mesh)
{
    if (_update) {
        return;
    }

    g_assert(_meshmenu != nullptr);

    /* Clear existing menu if any */
    GtkTreeModel *store = gtk_combo_box_get_model(GTK_COMBO_BOX(_meshmenu));
    gtk_list_store_clear(GTK_LIST_STORE(store));

    ink_mesh_menu(_meshmenu);

    /* Set history */

    if (mesh && !_meshmenu_update) {
        _meshmenu_update = true;
        gchar const *meshname = mesh->getRepr()->attribute("id");

        // Find this mesh and set it active in the combo_box
        GtkTreeIter iter;
        gchar *meshid = nullptr;
        bool valid = gtk_tree_model_get_iter_first(store, &iter);
        if (!valid) {
            return;
        }
        gtk_tree_model_get(store, &iter, COMBO_COL_MESH, &meshid, -1);
        while (valid && strcmp(meshid, meshname) != 0) {
            valid = gtk_tree_model_iter_next(store, &iter);
            g_free(meshid);
            meshid = nullptr;
            gtk_tree_model_get(store, &iter, COMBO_COL_MESH, &meshid, -1);
        }

        if (valid) {
            gtk_combo_box_set_active_iter(GTK_COMBO_BOX(_meshmenu), &iter);
        }

        _meshmenu_update = false;
        g_free(meshid);
    }
}

#ifdef WITH_MESH
void PaintSelector::set_mode_mesh(PaintSelector::Mode mode)
{
    if (mode == PaintSelector::MODE_GRADIENT_MESH) {
        set_style_buttons(_mesh);
    }
    _style->set_sensitive(true);

    if (_mode == PaintSelector::MODE_GRADIENT_MESH) {
        /* Already have mesh menu */
        // Do nothing - the Selector is already a Gtk::Box with the required contents
    } else {
        clear_frame();

        if (!_selector_mesh) {
            /* Create vbox */
            _selector_mesh = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);

            auto const hb = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 1);

            /**
             * Create a combo_box and store with 4 columns,
             * The label, a pointer to the mesh, is stockid or not, is a separator or not.
             */
            GtkListStore *store =
                gtk_list_store_new(COMBO_N_COLS, G_TYPE_STRING, G_TYPE_BOOLEAN, G_TYPE_STRING, G_TYPE_BOOLEAN);
            GtkWidget *combo = ink_combo_box_new_with_model(GTK_TREE_MODEL(store));
            gtk_combo_box_set_row_separator_func(GTK_COMBO_BOX(combo), PaintSelector::isSeparator, nullptr, nullptr);

            GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
            gtk_cell_renderer_set_padding(renderer, 2, 0);
            gtk_cell_layout_pack_start(GTK_CELL_LAYOUT(combo), renderer, TRUE);
            gtk_cell_layout_set_attributes(GTK_CELL_LAYOUT(combo), renderer, "text", COMBO_COL_LABEL, nullptr);

            ink_mesh_menu(combo);
            g_signal_connect(G_OBJECT(combo), "changed", G_CALLBACK(PaintSelector::mesh_change), this);
            g_signal_connect(G_OBJECT(combo), "destroy", G_CALLBACK(PaintSelector::mesh_destroy), this);
            _meshmenu = combo;
            g_object_ref(G_OBJECT(combo));

            gtk_box_append(hb->gobj(), combo);
            UI::pack_start(*_selector_mesh, *hb, false, false, AUX_BETWEEN_BUTTON_GROUPS);

            g_object_unref(G_OBJECT(store));

            auto const hb2 = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 0);

            auto const l = Gtk::make_managed<Gtk::Label>();
            l->set_markup(_("Use the <b>Mesh tool</b> to modify the mesh."));
            l->set_wrap(true);
            l->set_size_request(180, -1);
            UI::pack_start(*hb2, *l, true, true, AUX_BETWEEN_BUTTON_GROUPS);
            UI::pack_start(*_selector_mesh, *hb2, false, false, AUX_BETWEEN_BUTTON_GROUPS);

            _frame->append(*_selector_mesh);
            _frame->reorder_child_after(*_recolorButtonTriger_1,*_selector_mesh);
        }

        _selector_mesh->set_visible(true);
        _label->set_markup(_("<b>Mesh fill</b>"));
    }
#ifdef SP_PS_VERBOSE
    g_print("Mesh req\n");
#endif
}
#endif // WITH_MESH

SPMeshGradient *PaintSelector::getMeshGradient()
{
    g_return_val_if_fail((_mode == MODE_GRADIENT_MESH), NULL);

    /* no mesh menu if we were just selected */
    if (_meshmenu == nullptr) {
        return nullptr;
    }
    GtkTreeModel *store = gtk_combo_box_get_model(GTK_COMBO_BOX(_meshmenu));

    /* Get the selected mesh */
    GtkTreeIter iter;
    if (!gtk_combo_box_get_active_iter(GTK_COMBO_BOX(_meshmenu), &iter) ||
        !gtk_list_store_iter_is_valid(GTK_LIST_STORE(store), &iter)) {
        return nullptr;
    }

    gchar *meshid = nullptr;
    gboolean stockid = FALSE;
    // gchar *label = nullptr;
    gtk_tree_model_get(store, &iter, COMBO_COL_STOCK, &stockid, COMBO_COL_MESH, &meshid, -1);
    // gtk_tree_model_get (store, &iter, COMBO_COL_LABEL, &label, COMBO_COL_STOCK, &stockid, COMBO_COL_MESH, &meshid,
    // -1); std::cout << "  .. meshid: " << (meshid?meshid:"null") << "   label: " << (label?label:"null") << std::endl;
    // g_free(label);
    if (meshid == nullptr) {
        return nullptr;
    }

    SPMeshGradient *mesh = nullptr;
    if (strcmp(meshid, "none")) {

        gchar *mesh_name;
        if (stockid) {
            mesh_name = g_strconcat("urn:inkscape:mesh:", meshid, nullptr);
        } else {
            mesh_name = g_strdup(meshid);
        }

        SPObject *mesh_obj = get_stock_item(mesh_name);
        if (mesh_obj && is<SPMeshGradient>(mesh_obj)) {
            mesh = cast<SPMeshGradient>(mesh_obj);
        }
        g_free(mesh_name);
    } else {
        std::cerr << "PaintSelector::getMeshGradient: Unexpected meshid value." << std::endl;
    }

    g_free(meshid);

    return mesh;
}

#endif
// ************************ End Mesh ************************

void PaintSelector::set_style_buttons(Gtk::ToggleButton *active)
{
    _none->set_active(active == _none);
    _solid->set_active(active == _solid);
    _gradient->set_active(active == _gradient);
    _radial->set_active(active == _radial);
#ifdef WITH_MESH
    _mesh->set_active(active == _mesh);
#endif
    _pattern->set_active(active == _pattern);
    _swatch->set_active(active == _swatch);
    _unset->set_active(active == _unset);
}

void PaintSelector::pattern_destroy(GtkWidget *widget, PaintSelector * /*psel*/)
{
    // drop our reference to the pattern menu widget
    g_object_unref(G_OBJECT(widget));
}

void PaintSelector::pattern_change(GtkWidget * /*widget*/, PaintSelector *psel)
{
    psel->_signal_changed.emit();
}

/*update pattern list*/
void PaintSelector::updatePatternList(SPPattern *pattern)
{
    if (_update) return;
    if (!_selector_pattern) return;

    _selector_pattern->set_selected(pattern);
}

void PaintSelector::set_mode_pattern(PaintSelector::Mode mode)
{
    if (mode == PaintSelector::MODE_PATTERN) {
        set_style_buttons(_pattern);
    }

    _style->set_sensitive(true);

    if (_mode == PaintSelector::MODE_PATTERN) {
        /* Already have pattern menu */
    } else {
        clear_frame();

        if (!_selector_pattern) {
            _selector_pattern = Gtk::make_managed<PatternEditor>("/pattern-edit", PatternManager::get());
            _selector_pattern->signal_changed().connect([this](){ _signal_changed.emit(); });
            _selector_pattern->signal_color_changed().connect([this](Colors::Color const &){ _signal_changed.emit(); });
            _selector_pattern->signal_edit().connect([this](){ _signal_edit_pattern.emit(); });
            // _selector_pattern->get_input_grid().attach(*_recolorButtonTriger_4,0,10);
            // _recolorButtonTriger_4->set_size_request(-1);
            _recolorButtonTriger_4->set_label("Recolor Pattern");
            _frame->append(*_selector_pattern);
            _frame->append(*_recolorButtonTriger_4);
            _recolorButtonTriger_4->hide();
        }

        SPDocument* document = SP_ACTIVE_DOCUMENT;
        _selector_pattern->set_document(document);
        _selector_pattern->set_visible(true);
        _label->set_visible(false);
    }
#ifdef SP_PS_VERBOSE
    g_print("Pattern req\n");
#endif
}

void PaintSelector::set_mode_hatch(PaintSelector::Mode mode)
{
    if (mode == PaintSelector::MODE_HATCH) {
        set_style_buttons(_unset);
    }

    _style->set_sensitive(true);

    if (_mode == PaintSelector::MODE_HATCH) {
        /* Already have hatch menu, for the moment unset */
    } else {
        clear_frame();

        _label->set_markup(_("<b>Hatch fill</b>"));
    }
#ifdef SP_PS_VERBOSE
    g_print("Hatch req\n");
#endif
}

gboolean PaintSelector::isSeparator(GtkTreeModel *model, GtkTreeIter *iter, gpointer /*data*/)
{
    gboolean sep = FALSE;
    gtk_tree_model_get(model, iter, COMBO_COL_SEP, &sep, -1);
    return sep;
}

std::optional<Colors::Color> PaintSelector::get_pattern_color() {
    if (!_selector_pattern) return Colors::Color(0x000000ff);

    return _selector_pattern->get_selected_color();
}

Geom::Affine PaintSelector::get_pattern_transform() {
    Geom::Affine matrix;
    if (!_selector_pattern) return matrix;

    return _selector_pattern->get_selected_transform();
}

Geom::Point PaintSelector::get_pattern_offset() {
    Geom::Point offset;
    if (!_selector_pattern) return offset;

    return _selector_pattern->get_selected_offset();
}

Geom::Scale PaintSelector::get_pattern_gap() {
    Geom::Scale gap(0, 0);
    if (!_selector_pattern) return gap;

    return _selector_pattern->get_selected_gap();
}

Glib::ustring PaintSelector::get_pattern_label() {
    if (!_selector_pattern) return Glib::ustring();

    return _selector_pattern->get_label();
}

bool PaintSelector::is_pattern_scale_uniform() {
    if (!_selector_pattern) return false;

    return _selector_pattern->is_selected_scale_uniform();
}

SPPattern* PaintSelector::getPattern() {
    g_return_val_if_fail(_mode == MODE_PATTERN, nullptr);

    if (!_selector_pattern) return nullptr;

    auto sel = _selector_pattern->get_selected();
    auto stock_doc = sel.second;

    if (sel.first.empty()) return nullptr;

    auto patid = sel.first;
    SPObject* pat_obj = nullptr;
    if (patid != "none") {
        if (stock_doc) {
            patid = "urn:inkscape:pattern:" + patid;
        }
        pat_obj = get_stock_item(patid.c_str(), stock_doc != nullptr, stock_doc);
    } else {
        SPDocument *doc = SP_ACTIVE_DOCUMENT;
        pat_obj = doc->getObjectById(patid);
    }

    return cast<SPPattern>(pat_obj);
}

void PaintSelector::set_mode_swatch(PaintSelector::Mode mode)
{
    if (mode == PaintSelector::MODE_SWATCH) {
        set_style_buttons(_swatch);
    }

    _style->set_sensitive(true);

    if (_mode == PaintSelector::MODE_SWATCH) {
        // Do nothing.  The selector is already a SwatchSelector
    } else {
        clear_frame();

        if (!_selector_swatch) {
            // Create new gradient selector
            _selector_swatch = Gtk::make_managed<SwatchSelector>();

            auto gsel = _selector_swatch->getGradientSelector();
            gsel->signal_grabbed().connect(sigc::mem_fun(*this, &PaintSelector::gradient_grabbed));
            gsel->signal_dragged().connect(sigc::mem_fun(*this, &PaintSelector::gradient_dragged));
            gsel->signal_released().connect(sigc::mem_fun(*this, &PaintSelector::gradient_released));
            gsel->signal_changed().connect(sigc::mem_fun(*this, &PaintSelector::gradient_changed));

            _selector_swatch->append(*_recolorButtonTriger_5);
            _recolorButtonTriger_5->hide();
            // Pack everything to frame
            _frame->append(*_selector_swatch);
        } else {
            // Necessary when creating new swatches via the Fill and Stroke dialog
            _selector_swatch->setVector(nullptr, nullptr);
        }
        _selector_swatch->set_visible(true);
        _label->set_markup(_("<b>Swatch fill</b>"));
    }

#ifdef SP_PS_VERBOSE
    g_print("Swatch req\n");
#endif
}

PaintSelector::Mode PaintSelector::getModeForStyle(SPStyle const &style, FillOrStroke kind)
{
    Mode mode = MODE_UNSET;
    SPIPaint const &target = *style.getFillOrStroke(kind == FILL);

    if (!target.set) {
        mode = MODE_UNSET;
    } else if (target.isPaintserver()) {
        SPPaintServer const *server = kind == FILL ? style.getFillPaintServer() : style.getStrokePaintServer();

#ifdef SP_PS_VERBOSE
        g_message("PaintSelector::getModeForStyle(%p, %d)", &style, kind);
        g_message("==== server:%p %s  grad:%s   swatch:%s", server, server->getId(),
                  (is<SPGradient>(server) ? "Y" : "n"),
                  (is<SPGradient>(server) && cast<SPGradient>(server)->getVector()->isSwatch() ? "Y" : "n"));
#endif // SP_PS_VERBOSE


        if (server && is<SPGradient>(server) && cast<SPGradient>(server)->getVector()->isSwatch()) {
            mode = MODE_SWATCH;
        } else if (is<SPLinearGradient>(server)) {
            mode = MODE_GRADIENT_LINEAR;
        } else if (is<SPRadialGradient>(server)) {
            mode = MODE_GRADIENT_RADIAL;
#ifdef WITH_MESH
        } else if (is<SPMeshGradient>(server)) {
            mode = MODE_GRADIENT_MESH;
#endif
        } else if (is<SPPattern>(server)) {
            mode = MODE_PATTERN;
        } else if (is<SPHatch>(server)) {
            mode = MODE_HATCH;
        } else {
            g_warning("file %s: line %d: Unknown paintserver", __FILE__, __LINE__);
            mode = MODE_NONE;
        }
    } else if (target.isColor()) {
        // TODO this is no longer a valid assertion:
        mode = MODE_SOLID_COLOR; // so far only rgb can be read from svg
    } else if (target.isNone()) {
        mode = MODE_NONE;
    } else {
        g_warning("file %s: line %d: Unknown paint type", __FILE__, __LINE__);
        mode = MODE_NONE;
    }

    return mode;
}
void PaintSelector::onSelectionChanged(Inkscape::Selection *selection)
{
    if (_change_sel) {
    std::cout << "return\n";
    return;
    }
    
    if (checkSelection(selection)) {
        if (_mode == MODE_MULTIPLE || _mode == MODE_UNSET || _mode == MODE_GRADIENT_MESH) {
            hideAllExcept(_recolorButtonTriger_1);
        } else if (_mode == MODE_SOLID_COLOR) {
            hideAllExcept(_recolorButtonTriger_2);
        } else if (_mode == MODE_GRADIENT_RADIAL || _mode == MODE_GRADIENT_LINEAR) {
            hideAllExcept(_recolorButtonTriger_3);
        } else if (_mode == MODE_PATTERN) {
            hideAllExcept(_recolorButtonTriger_4);
        } else if (_mode == MODE_SWATCH) {
            hideAllExcept(_recolorButtonTriger_5);
        } else {
            hideAllExcept();
        }
    } else {
        hideAllExcept();
    }

    if (_recolorPopOver_1->get_visible() && checkSelection(selection)) {
        if (!_change_sel) {
            _change_sel = true;
            _recolorArtWdgt_1->performUpdate();
            _change_sel = false;
        }
        return;
    }

    if (_recolorPopOver_2->get_visible() && checkSelection(selection)) {
        if (!_change_sel) {
            _change_sel = true;
            _recolorArtWdgt_2->performUpdate();
            _change_sel = false;
        }
        return;
    }

    if (_recolorPopOver_3->get_visible() && checkSelection(selection)) {
        if (!_change_sel) {
            _change_sel = true;
            _recolorArtWdgt_3->performUpdate();
            _change_sel = false;
        }
        return;
    }

    if (_recolorPopOver_4->get_visible() && checkSelection(selection)) {
        if (!_change_sel) {
            _change_sel = true;
            _recolorArtWdgt_4->performUpdate();
            _change_sel = false;
        }
        return;
    }

    if (_recolorPopOver_5->get_visible() && checkSelection(selection)) {
        if (!_change_sel) {
            _change_sel = true;
            _recolorArtWdgt_5->performUpdate();
            _change_sel = false;
        }
        return;
    }
}

bool PaintSelector::checkSelection(Inkscape::Selection *selection)
{
    auto group = dynamic_cast<SPGroup *>(selection->single());
    auto use_group = dynamic_cast<SPUse *>(selection->single());
    auto item = dynamic_cast<SPItem *>(selection->single());
    bool pattern_colors = false;
    SPMask *mask = nullptr;
    if (item) {
        mask = dynamic_cast<SPMask *>(item->getMaskObject());
        pattern_colors = has_colors_pattern(item);
    }
    auto check_mesh_object = [&, this]() {
        if (selection->items().empty())
            return false;
        auto fill_gradient = dynamic_cast<SPPaintServer *>(selection->single()->style->getFillPaintServer());
        auto stroke_gradient = dynamic_cast<SPPaintServer *>(selection->single()->style->getStrokePaintServer());
        SPGradient *gradient =
            fill_gradient ? dynamic_cast<SPGradient *>(fill_gradient) : dynamic_cast<SPGradient *>(stroke_gradient);
        if (gradient && gradient->hasPatches())
            return true;
        return false;
    };
    if (selection->size() > 1 || group || use_group || mask ||
        (_mode == MODE_GRADIENT_MESH && (selection->size() > 1 || check_mesh_object())) || pattern_colors)
        return true;
    return false;
}

void PaintSelector::hideAllExcept(Gtk::Button *recolorButtonTriger) 
{
    if(recolorButtonTriger) recolorButtonTriger->show();

    if (_recolorButtonTriger_1 != recolorButtonTriger)
        _recolorButtonTriger_1->hide();

    if (_recolorButtonTriger_2 != recolorButtonTriger)
        _recolorButtonTriger_2->hide();

    if (_recolorButtonTriger_3 != recolorButtonTriger)
        _recolorButtonTriger_3->hide();

    if (_recolorButtonTriger_4 != recolorButtonTriger)
        _recolorButtonTriger_4->hide();

    if (_recolorButtonTriger_5 != recolorButtonTriger)
        _recolorButtonTriger_5->hide();
}

void PaintSelector::setupRecolorButton(Gtk::Button *recolorButtonTriger, Gtk::Popover *recolorPopOver , UI::Widget::RecolorArt *recolorArtWdgt) 
{
    recolorArtWdgt->setPaintSelector(this); 
    recolorButtonTriger->set_label("Recolor Selection");
    recolorButtonTriger->set_hexpand(false);
    recolorButtonTriger->set_vexpand(false);
    recolorButtonTriger->set_size_request(180);
    recolorButtonTriger->set_halign(Gtk::Align::CENTER);
    recolorButtonTriger->set_valign(Gtk::Align::START);
    recolorPopOver->set_parent(*recolorButtonTriger);
    recolorPopOver->set_child(*recolorArtWdgt);
    recolorPopOver->set_autohide(false);
    recolorPopOver->set_position(Gtk::PositionType::LEFT);
    recolorButtonTriger->set_margin_top(8);
}

void PaintSelector::set_change_selection(bool value)
{
    _change_sel = value;
}

bool PaintSelector::has_colors_pattern(SPItem * item)
{
    std::set<std::string>colors;
    SPPattern* patternstroke = nullptr;
    SPPattern* patternfill = nullptr;
    SPPattern* pattern = nullptr;
    if(item && item->style)
    { 
      patternstroke = dynamic_cast<SPPattern*>(item->style->getStrokePaintServer());
      patternfill = dynamic_cast<SPPattern*>(item->style->getFillPaintServer());
      if(patternstroke || patternfill)std::cout<<"pattern\n";
    }
    if(patternstroke) pattern =  patternstroke;
    if(patternfill)  pattern =  patternfill;
    if(!pattern) return false;
    SPPattern *root = pattern->rootPattern();
    for (auto &child : root->children) {
        auto group = cast<SPGroup>(&child);
        if (group) {
            std::cout<<"group pattern\n";
            for (auto &child : group->children) {
                if (auto c = dynamic_cast<SPItem *>(&child)) {
                    if (c->style->fill.isColor()) {
                        std::string rgba = c->style->fill.getColor().toString(true);
                        colors.insert(rgba);
                    }
                    if (c->style->stroke.isColor()) {
                        std::string rgba = c->style->stroke.getColor().toString(true);
                        colors.insert(rgba);
                    }
                }
            }
        }
        auto item = cast<SPItem>(&child);
        if (!item || !item->style) continue;

        if (item->style->fill.isColor()) {
            std::string rgba = item->style->fill.getColor().toString(true);
            colors.insert(rgba);
        }
        if (item->style->stroke.isColor()) {
            std::string rgba = item->style->stroke.getColor().toString(true);
            colors.insert(rgba);
        }
    }
    return colors.size()>1;
}

} // namespace Widget
} // namespace UI
} // namespace Inkscape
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
