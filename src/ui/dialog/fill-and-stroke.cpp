// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Fill and Stroke dialog - implementation.
 *
 * Based on the old sp_object_properties_dialog.
 */
/* Authors:
 *   Bryce W. Harrington <bryce@bryceharrington.org>
 *   Gustav Broberg <broberg@kth.se>
 *   Jon A. Cruz <jon@joncruz.org>
 *
 * Copyright (C) 2004--2007 Authors
 * Copyright (C) 2010 Jon A. Cruz
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "fill-and-stroke.h"

#include <gtkmm/box.h>
#include <gtkmm/grid.h>
#include <gtkmm/image.h>
#include <gtkmm/label.h>

#include "desktop-style.h"
#include "desktop.h"
#include "preferences.h"
#include "selection.h"
#include "ui/icon-loader.h"
#include "ui/icon-names.h"
#include "ui/pack.h"
#include "ui/widget/fill-style.h"
#include "ui/widget/notebook-page.h"
#include "ui/widget/recolor-art.h"
#include "ui/widget/stroke-style.h"

namespace Inkscape::UI::Dialog {

FillAndStroke::FillAndStroke()
    : DialogBase("/dialogs/fillstroke", "FillStroke")
    , _page_fill(Gtk::make_managed<UI::Widget::NotebookPage>(1, 1))
    , _page_stroke_paint(Gtk::make_managed<UI::Widget::NotebookPage>(1, 1))
    , _page_stroke_style(Gtk::make_managed<UI::Widget::NotebookPage>(1, 1))
    , _page_recolor_art(Gtk::make_managed<UI::Widget::NotebookPage>(1, 1))
    , _composite_settings(INKSCAPE_ICON("dialog-fill-and-stroke"), "fillstroke",
                          UI::Widget::SimpleFilterModifier::ISOLATION | UI::Widget::SimpleFilterModifier::BLEND |
                              UI::Widget::SimpleFilterModifier::BLUR | UI::Widget::SimpleFilterModifier::OPACITY)
    , fillWdgt(nullptr)
    , strokeWdgt(nullptr)
    , recolorArtWdgt(nullptr)
    , recolorButtonTriger(Gtk::make_managed<Gtk::Button>())
    , recolorPopOver(Gtk::make_managed<Gtk::Popover>())
{
    set_spacing(2);
    UI::pack_start(*this, _notebook, true, true);

    _notebook.append_page(*_page_fill, _createPageTabLabel(_("_Fill"), INKSCAPE_ICON("object-fill")));
    _notebook.append_page(*_page_stroke_paint, _createPageTabLabel(_("Stroke _paint"), INKSCAPE_ICON("object-stroke")));
    _notebook.append_page(*_page_stroke_style,
                          _createPageTabLabel(_("Stroke st_yle"), INKSCAPE_ICON("object-stroke-style")));
    // _notebook.append_page(*_page_recolor_art, _createPageTabLabel(_("Recolor"),
    // INKSCAPE_ICON("object-recolor-art")));
    _notebook.set_vexpand(true);

    _switch_page_conn = _notebook.signal_switch_page().connect(sigc::mem_fun(*this, &FillAndStroke::_onSwitchPage));

    _layoutPageFill();
    _layoutPageStrokePaint();
    _layoutPageStrokeStyle();
    _layoutPageRecolorArt();

    recolorButtonTriger->set_label("Recolor Selection");
    recolorButtonTriger->signal_clicked().connect([this]() {
        recolorPopOver->popup();
        recolorArtWdgt->performUpdate();
    });
    recolorPopOver->set_parent(*recolorButtonTriger);
    recolorPopOver->set_child(*_page_recolor_art);

    UI::pack_end(*this, _composite_settings, UI::PackOptions::shrink);

    _composite_settings.setSubject(&_subject);
}

FillAndStroke::~FillAndStroke()
{
    // Disconnect signals from composite settings
    _composite_settings.setSubject(nullptr);
    fillWdgt->setDesktop(nullptr);
    strokeWdgt->setDesktop(nullptr);
    strokeStyleWdgt->setDesktop(nullptr);
    recolorArtWdgt->setDesktop(nullptr);
    _subject.setDesktop(nullptr);
}

void FillAndStroke::selectionChanged(Selection *selection)
{
    if (selection->size() <= 1)
        recolorButtonTriger->hide();
    else
        recolorButtonTriger->show();

    if (!page_changed) {
        changed_fill = true;
        changed_stroke = true;
        changed_stroke_style = true;
        changed_recolor_art = true;
    }
    if (fillWdgt && npage == 0) {
        fillWdgt->performUpdate();
    }
    if (strokeWdgt && npage == 1) {
        strokeWdgt->performUpdate();
    }
    if (strokeStyleWdgt && npage == 2) {
        strokeStyleWdgt->selectionChangedCB();
    }
    // if (recolorArtWdgt && npage == 3) {
    //     // if (!recolorArtWdgt->isInPreviewMode())
    //     recolorArtWdgt->performUpdate();
    // }
}

void FillAndStroke::selectionModified(Selection *selection, guint flags)
{
    changed_fill = true;
    changed_stroke = true;
    changed_stroke_style = true;
    changed_recolor_art = true;
    if (fillWdgt && npage == 0) {
        fillWdgt->selectionModifiedCB(flags);
    }
    if (strokeWdgt && npage == 1) {
        strokeWdgt->selectionModifiedCB(flags);
    }
    if (strokeStyleWdgt && npage == 2) {
        strokeStyleWdgt->selectionModifiedCB(flags);
    }
    // if (recolorArtWdgt && npage == 3) {
    //     if (!recolorArtWdgt->isInPreviewMode()) {
    //         recolorArtWdgt->performUpdate();
    // }
    // }
}

void FillAndStroke::desktopReplaced()
{
    changed_fill = true;
    changed_stroke = true;
    changed_stroke_style = true;
    changed_recolor_art = true;
    if (fillWdgt) {
        fillWdgt->setDesktop(getDesktop());
    }
    if (strokeWdgt) {
        strokeWdgt->setDesktop(getDesktop());
    }
    if (strokeStyleWdgt) {
        strokeStyleWdgt->setDesktop(getDesktop());
    }
    if (recolorArtWdgt) {
        recolorArtWdgt->setDesktop(getDesktop());
    }
    _subject.setDesktop(getDesktop());
}

void FillAndStroke::_onSwitchPage(Gtk::Widget *page, guint pagenum)
{
    npage = pagenum;
    if (page->is_visible()) {
        bool update = false;
        if (npage == 0 && changed_fill) {
            update = true;
            changed_fill = false;
        } else if (npage == 1 && changed_stroke) {
            update = true;
            changed_stroke = false;
        } else if (npage == 2 && changed_stroke_style) {
            update = true;
            changed_stroke_style = false;
        } else if (npage == 3 && changed_recolor_art) {
            update = true;
            changed_recolor_art = false;
        }
        if (update) {
            page_changed = true;
            selectionChanged(getDesktop()->getSelection());
            page_changed = false;
        }
    }
    _savePagePref(pagenum);
}

void FillAndStroke::_savePagePref(guint page_num)
{
    // remember the current page
    Inkscape::Preferences *prefs = Inkscape::Preferences::get();
    prefs->setInt("/dialogs/fillstroke/page", page_num);
}

void FillAndStroke::_layoutPageFill()
{
    fillWdgt = Gtk::make_managed<UI::Widget::FillNStroke>(FILL);
    _page_fill->table().attach(*fillWdgt, 0, 0, 1, 1);
    _page_fill->append(*recolorButtonTriger);
}

void FillAndStroke::_layoutPageStrokePaint()
{
    strokeWdgt = Gtk::make_managed<UI::Widget::FillNStroke>(STROKE);
    _page_stroke_paint->table().attach(*strokeWdgt, 0, 0, 1, 1);
}

void FillAndStroke::_layoutPageStrokeStyle()
{
    strokeStyleWdgt = Gtk::make_managed<UI::Widget::StrokeStyle>();
    strokeStyleWdgt->set_hexpand();
    strokeStyleWdgt->set_halign(Gtk::Align::START);
    _page_stroke_style->table().attach(*strokeStyleWdgt, 0, 0, 1, 1);
}
void FillAndStroke::_layoutPageRecolorArt()
{
    recolorArtWdgt = Gtk::make_managed<UI::Widget::RecolorArt>();
    recolorArtWdgt->set_hexpand();
    recolorArtWdgt->set_halign(Gtk::Align::FILL);
    _page_recolor_art->table().attach(*recolorArtWdgt, 0, 0, 1, 1);
}

void FillAndStroke::showPageFill()
{
    blink();
    _notebook.set_current_page(0);
    _savePagePref(0);
}

void FillAndStroke::showPageStrokePaint()
{
    blink();
    _notebook.set_current_page(1);
    _savePagePref(1);
}

void FillAndStroke::showPageStrokeStyle()
{
    blink();
    _notebook.set_current_page(2);
    _savePagePref(2);
}

void FillAndStroke::showPageRecolorArt()
{
    blink();
    _notebook.set_current_page(3);
    _savePagePref(3);
}

Gtk::Box &FillAndStroke::_createPageTabLabel(Glib::ustring const &label, char const *label_image)
{
    auto const _tab_label_box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);

    auto img = Gtk::manage(sp_get_icon_image(label_image, Gtk::IconSize::NORMAL));
    _tab_label_box->append(*img);

    auto const _tab_label = Gtk::make_managed<Gtk::Label>(label, true);
    _tab_label_box->append(*_tab_label);

    return *_tab_label_box;
}

} // namespace Inkscape::UI::Dialog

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
