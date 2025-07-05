// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Author(s):
 *   Jabiertxo Arraiza Cenoz <jabier.arraiza@marker.es>
 *
 * Copyright (C) 2014 Author(s)
 *
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "lpe-trim-shape.h"
#include <glibmm/i18n.h>
#include "helper/geom.h"
#include "helper/geom-nodetype.h"
#include "object/sp-shape.h"
#include "svg/svg.h"
#include "ui/knot/knot-holder.h"
#include "ui/knot/knot-holder-entity.h"


template<typename T>
inline bool withinRange(T value, T low, T high) {
    return (value > low && value < high);
}

namespace Inkscape {
namespace LivePathEffect {

namespace TsH {
    class KnotHolderEntityAttachBegin : public LPEKnotHolderEntity {
    public:
        KnotHolderEntityAttachBegin(LPETrimShape * effect, size_t index) 
        : LPEKnotHolderEntity(effect)
        , _effect(effect)
        , _index(index) {};
        void knot_set(Geom::Point const &p, Geom::Point const &origin, guint state) override;
        void knot_click(guint state) override;
        Geom::Point knot_get() const override;
        bool valid_index(unsigned int index) const {
            return (_effect->attach_start._vector.size() > index);
        };
    private:
        size_t _index;
        LPETrimShape * _effect;
    };
        
    class KnotHolderEntityAttachEnd : public LPEKnotHolderEntity {
    public:
        KnotHolderEntityAttachEnd(LPETrimShape * effect, size_t index) 
        : LPEKnotHolderEntity(effect)
        , _effect(effect)
        , _index(index) {};
        void knot_set(Geom::Point const &p, Geom::Point const &origin, guint state) override;
        void knot_click(guint state) override;
        Geom::Point knot_get() const override;
        bool valid_index(unsigned int index) const {
            return (_effect->attach_end._vector.size() > index);
        };
    private:
        size_t _index;
        LPETrimShape * _effect;
    };
} // TsH

LPETrimShape::LPETrimShape(LivePathEffectObject *lpeobject)
    : Effect(lpeobject),
    subpath(_("Select subpath:"), _("Select the subpath you want to modify"), "subpath", &wr, this, 1.),
    attach_start(_("Start offset:"), _("Trim distance from path start"), "attach_start", &wr, this, 0.2),
    attach_end(_("End offset:"), _("The ending position of the trim"), "end_offset", &wr, this, 0.2)
{
    show_orig_path = true;
    _provides_knotholder_entities = true;
    //backward compat
    auto ss = this->getRepr()->attribute("start_shape");
    auto se = this->getRepr()->attribute("end_shape");
    if (!ss || !g_strcmp0(ss,"")){
        this->getRepr()->setAttribute("start_shape", "center");
        if (ss) {
            g_warning("Your trim stroke is not set correctly in LPE id: %s, defaulting to center mode", this->getRepr()->attribute("id"));
        }
    };
    if (!se || !g_strcmp0(se,"")){
        this->getRepr()->setAttribute("end_shape", "center");
        if (se) {
            g_warning("Your trim stroke is not set correctly in LPE id: %s, defaulting to center mode", this->getRepr()->attribute("id"));
        }
    };
    attach_start.param_set_digits(3);
    attach_end.param_set_digits(3);
    subpath.param_set_range(1, 1);
    subpath.param_set_increments(1, 1);
    subpath.param_set_digits(0);
    registerParameter(&subpath);
    registerParameter(&attach_start);
    registerParameter(&attach_end);
}

LPETrimShape::~LPETrimShape() = default;

void LPETrimShape::doOnApply(SPLPEItem const *lpeItem)
{
    SPLPEItem *splpeitem = const_cast<SPLPEItem *>(lpeItem);
    auto shape = cast<SPShape>(splpeitem);
    if (!shape) {
        g_warning("LPE Slice Nodes can only be applied to shapes (not groups).");
        SPLPEItem *item = const_cast<SPLPEItem *>(lpeItem);
        item->removeCurrentPathEffect(false);
    }
}

/**
 * @return Always returns a PathVector with three elements.
 *
 *  The positions of the effect knots are accessed to determine
 *  where exactly the input path should be split.
 */
Geom::Path LPETrimShape::doEffect_simplePath(Geom::Path const & path, size_t index, double start, double end)
{
    auto const endTime = std::max(path.size() - end, start);
    if (start == 0 && endTime == end) {
        return path;
    }
    return path.portion(start, endTime);
}

void LPETrimShape::doBeforeEffect(SPLPEItem const *lpeItem)
{
    using namespace Geom;
    Geom::PathVector pathv = pathv_to_linear_and_cubic_beziers(pathvector_before_effect);
    size_t sicepv = pathv.size();
    bool write = false;
    if (previous_size != sicepv) {
        subpath.param_set_range(1, sicepv);
        subpath.param_readSVGValue("1");
        if (!is_load) {
            attach_start._vector.clear();
            attach_end._vector.clear();
        }
        previous_size = sicepv;
    }
    if (!attach_start._vector.size()) {
        for (auto path : pathvector_before_effect) {
            attach_start._vector.push_back(0);
            attach_end._vector.push_back(0);
        }
        attach_start.param_set_default();
        attach_end.param_set_default();
        write = true;
    }

    if (prev_subpath != subpath) {
        attach_start.param_setActive(subpath - 1);
        attach_end.param_setActive(subpath - 1);
        prev_subpath = subpath;
        refresh_widgets = true;
        write = true;
    }
    std::vector<double> attach_startv;
    for (auto & doub : attach_start.data()) {
        attach_startv.push_back(doub);
    }
    std::vector<double> attach_endv;
    for (auto & doub : attach_end.data()) {
        attach_endv.push_back(doub);
    }
    if (write) {
        attach_start.param_set_and_write_new_value(attach_startv);
        attach_end.param_set_and_write_new_value(attach_endv);
    }
    pathv_out.clear();
    if (pathvector_before_effect.empty()) {
        return;
    }
    
    size_t index = 0;
    start_attach_point.clear();
    end_attach_point.clear();
    for (auto path : pathv) {
        Geom::Path first_cusp = path ;
        Geom::Path last_cusp = path.reversed();

        bool zeroStart = false; // [distance from start taper knot -> start of path] == 0
        bool zeroEnd = false; // [distance from end taper knot -> end of path] == 0
        bool metInMiddle = false; // knots are touching
        
        // there is a pretty good chance that people will try to drag the knots
        // on top of each other, so block it

        unsigned size = path.size();
        if (size == first_cusp.size()) {
            // check to see if the knots were dragged over each other
            // if so, reset the end offset, but still allow the start offset.
            if ( attach_startv[index] >= (size - attach_endv[index]) ) {
                attach_endv[index] = ( size - attach_startv[index] );
                metInMiddle = true;
            }
        }
        
        if (attach_startv[index] == size - attach_endv[index]) {
            metInMiddle = true;
        }
        if (attach_endv[index] == size - attach_startv[index]) {
            metInMiddle = true;
        }

        // don't let it be integer (TODO this is stupid!)
        {
            if (double(unsigned(attach_startv[index])) == attach_startv[index]) {
                attach_startv[index] = (attach_startv[index] - 0.00001);
            }
            if (double(unsigned(attach_endv[index])) == attach_endv[index]) {
                attach_endv[index] = (attach_endv[index] -     0.00001);
            }
        }

        unsigned allowed_start = first_cusp.size();
        unsigned allowed_end = last_cusp.size();

        // don't let the knots be farther than they are allowed to be
        {
            if ((unsigned)attach_startv[index] >= allowed_start) {
                attach_startv[index] = ((double)allowed_start - 0.00001);
            }
            if ((unsigned)attach_endv[index] >= allowed_end) {
                attach_endv[index] = ((double)allowed_end - 0.00001);
            }
        }
        
        // don't let it be zero (this is stupid too!)
        if (attach_startv[index] < 0.0000001 || withinRange(double(attach_startv[index]), 0.00000001, 0.000001)) {
            attach_startv[index] = ( 0.0000001 );
            zeroStart = true;
        }
        if (attach_endv[index] < 0.0000001 || withinRange(double(attach_endv[index]), 0.00000001, 0.000001)) {
            attach_endv[index] = ( 0.0000001 );
            zeroEnd = true;
        }
        
        // Path::operator () means get point at time t
        start_attach_point.push_back(first_cusp(attach_startv[index]));
        end_attach_point.push_back(last_cusp(attach_endv[index]));
        Geom::Path path_tmp = doEffect_simplePath(path, index, attach_startv[index], attach_endv[index]);
        pathv_out.push_back(path_tmp);
        index++;
    }
    /* attach_start.param_set_and_write_new_value(attach_startv);
    attach_end.param_set_and_write_new_value(attach_endv); */
    attach_startv.clear();
    attach_endv.clear();    
}

Geom::PathVector
LPETrimShape::doEffect_path(Geom::PathVector const &path_in)
{   
    return pathv_out;
}

void LPETrimShape::addKnotHolderEntities(KnotHolder *knotholder, SPItem *item)
{
    for (size_t i = 0 ; i < attach_start._vector.size(); i++) {
        KnotHolderEntity *e = new TsH::KnotHolderEntityAttachBegin(this, i);
        e->create(nullptr, item, knotholder, Inkscape::CANVAS_ITEM_CTRL_TYPE_LPE, "LPE:TrimShapeBegin",
                _("<b>Start point of the trim</b>: drag to alter the trim, <b>Shift+click</b> changes the trim direction"));
        knotholder->add(e);

        KnotHolderEntity *f = new TsH::KnotHolderEntityAttachEnd(this, i);
        f->create(nullptr, item, knotholder, Inkscape::CANVAS_ITEM_CTRL_TYPE_LPE, "LPE:TrimShapeEnd",
                _("<b>End point of the trim</b>: drag to alter the trim, <b>Shift+click</b> changes the trim direction"));
        knotholder->add(f);
    }
}

namespace TsH {

void KnotHolderEntityAttachBegin::knot_set(Geom::Point const &p, Geom::Point const&/*origin*/, guint state)
{
    using namespace Geom;

    if (!valid_index(_index) || _effect->start_attach_point.size() <= _index) {
        return;
    }

    Geom::Point const s = snap_knot_position(p, state);

    if (!is<SPShape>(_effect->sp_lpe_item)) {
        g_warning("LPEItem is not a path!");
        return;
    }
    
    if (!cast_unsafe<SPShape>(_effect->sp_lpe_item)->curve()) {
        // oops
        return;
    }
    // in case you are wondering, the above are simply sanity checks. we never want to actually
    // use that object.
    
    Geom::PathVector pathv = _effect->pathvector_before_effect;
    Piecewise<D2<SBasis> > pwd2;
    Geom::Path p_in = pathv[_index];
    pwd2.concat(p_in.toPwSb());

    double t0 = nearest_time(s, pwd2);
    _effect->attach_start._vector[_index] = t0;
    _effect->attach_start.write_to_SVG();
}

void KnotHolderEntityAttachEnd::knot_set(Geom::Point const &p, Geom::Point const& /*origin*/, guint state)
{
    using namespace Geom;

    if (!valid_index(_index) || _effect->end_attach_point.size() <= _index) {
        return;
    }

    Geom::Point const s = snap_knot_position(p, state);

    if (!is<SPShape>(_effect->sp_lpe_item)) {
        g_warning("LPEItem is not a path!");
        return;
    }
    
    if (!cast_unsafe<SPShape>(_effect->sp_lpe_item)->curve()) {
        // oops
        return;
    }
    Geom::PathVector pathv = _effect->pathvector_before_effect;
    Geom::Path p_in = pathv[_index].reversed();
    Piecewise<D2<SBasis>> pwd2 = p_in.toPwSb();
    
    double t0 = nearest_time(s, pwd2);
    _effect->attach_end._vector[_index] = t0;
    _effect->attach_end.write_to_SVG();
}

void KnotHolderEntityAttachBegin::knot_click(guint state)
{
    using namespace Geom;
    if (!(state & GDK_SHIFT_MASK)) {
        return;
    }

    if (!valid_index(_index) || _effect->start_attach_point.size() <= _index) {
        return;
    }

}

void KnotHolderEntityAttachEnd::knot_click(guint state)
{
    using namespace Geom;
    if (!(state & GDK_SHIFT_MASK)) {
        return;
    }

    if (!valid_index(_index) || _effect->end_attach_point.size() <= _index) {
        return;
    }

}

Geom::Point KnotHolderEntityAttachBegin::knot_get() const
{
    if (!valid_index(_index)) {
        return Geom::Point();
    }
    if (_effect && _effect->start_attach_point.size() > _index) {
        return _effect->start_attach_point[_index];
    }
    return Geom::Point();
}

Geom::Point KnotHolderEntityAttachEnd::knot_get() const
{
    if (!valid_index(_index)) {
        return Geom::Point();
    }
    if (_effect && _effect->end_attach_point.size() > _index) {
        return _effect->end_attach_point[_index];
    }
    return Geom::Point();
}

} // namespace TsH
} // namespace LivePathEffect
} // namespace Inkscape

/*
  Local Variables:
  mode:c++
  c-file-style:"stroustrup"
  c-file-offset:((innamespace . 0)(inline-open . 0)(case-label . +))
  indent-tabs-mode:nil
  fill-column:99
  End:
*/
// vim: filetype=cpp:expandtab:shiftwidth=4:tabstop=8:softtabstop=4 :
