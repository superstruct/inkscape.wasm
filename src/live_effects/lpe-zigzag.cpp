/*
 * ZigZag path effect
 *
 * Copyright (C) 2023 [Your Name]
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "lpe-zigzag.h"

#include <2geom/path.h>
#include <2geom/pathvector.h>
#include <2geom/bezier-curve.h>
#include <2geom/sbasis-to-bezier.h>

#include "display/curve.h"
#include "helper/geom.h"
#include "live_effects/parameter/enum.h"
#include "live_effects/parameter/random.h"
#include "object/sp-path.h"
#include "svg/svg.h"
#include "util/units.h"

namespace Inkscape {
namespace LivePathEffect {

// Define the enum data for offset method
const Util::EnumData<ZigZagOffsetMethod> LPEZigZag::ZigZagOffsetMethodData[] = {
    {ZZ_ON_PATH, N_("On Path"), "on_path"},
    {ZZ_ON_CENTER, N_("On Center"), "on_center"}
};
const Util::EnumDataConverter<ZigZagOffsetMethod> LPEZigZag::ZigZagOffsetMethodConverter(
    LPEZigZag::ZigZagOffsetMethodData, sizeof(LPEZigZag::ZigZagOffsetMethodData)/sizeof(*LPEZigZag::ZigZagOffsetMethodData));

LPEZigZag::LPEZigZag(LivePathEffectObject *lpeobject) :
    Effect(lpeobject),
    amplitude(_("Amplitude:"), _("Size of the zigzag"), "amplitude", &wr, this, 10.0),
    relative_offset(_("Relative offset:"), _("Offset control relative to current position"), "relative_offset", &wr, this, 0.0),
    subdivisions(_("Subdivisions:"), _("Number of zigzag segments"), "subdivisions", &wr, this, 10),
    smooth_points(_("Smooth points"), _("Use smooth curves instead of sharp corners"), "smooth_points", &wr, this, false),
    offset_method(_("Offset method:"), _("How to apply the offset"), "offset_method", ZigZagOffsetMethodConverter, &wr, this, ZZ_ON_PATH),
    use_randomness(_("Use randomness"), _("Add random variation to amplitude"), "use_randomness", &wr, this, false),
    random_amplitude(_("Random variation:"), _("Amount of random variation"), "random_amplitude", &wr, this, 0, 0, 100),
    use_gradient(_("Use gradient"), _("Vary amplitude based on lightness values"), "use_gradient", &wr, this, false),
    gradient_path(_("Gradient path:"), _("Path to sample lightness values from"), "gradient_path", &wr, this),
    gradient_influence(_("Gradient influence:"), _("How much gradient affects amplitude"), "gradient_influence", &wr, this, 50.0)
{
    registerParameter(&amplitude);
    registerParameter(&relative_offset);
    registerParameter(&subdivisions);
    registerParameter(&smooth_points);
    registerParameter(&offset_method);
    registerParameter(&use_randomness);
    registerParameter(&random_amplitude);
    registerParameter(&use_gradient);
    registerParameter(&gradient_path);
    registerParameter(&gradient_influence);
    
    // Set parameter ranges and units
    amplitude.param_set_range(0.01, 999.99);
    amplitude.param_set_increments(0.1, 1);
    amplitude.param_set_digits(2);
    amplitude.param_set_unit("px");
    
    subdivisions.param_set_range(1, 999);
    subdivisions.param_set_increments(1, 10);
    subdivisions.param_set_digits(0);
    
    gradient_influence.param_set_range(0.0, 100.0);
    gradient_influence.param_set_increments(1.0, 10.0);
    gradient_influence.param_set_digits(1);
    gradient_influence.param_set_unit("%");
}

LPEZigZag::~LPEZigZag() = default;

void LPEZigZag::doEffect(SPCurve *curve)
{
    if (!curve) {
        return;
    }
    
    // Get parameter values
    double amp = amplitude.get_value();
    double rel_offset = relative_offset.get_value();
    int subdiv = static_cast<int>(subdivisions.get_value());
    bool smooth = smooth_points.get_value();
    ZigZagOffsetMethod method = offset_method.get_value();
    
    // Get the original path
    Geom::PathVector path_in = curve->get_pathvector();
    Geom::PathVector path_out;
    
    // Process each path in the path vector
    for (const auto &path : path_in) {
        if (path.empty())
            continue;
            
        Geom::Path result;
        
        // Calculate total path length for even subdivision
        double path_length = path.length();
        double segment_length = path_length / subdiv;
        
        // Create zigzag path
        for (int i = 0; i <= subdiv; i++) {
            // Calculate position along the path
            double t = static_cast<double>(i) / subdiv;
            Geom::PathTime path_time = path.timeAtLength(t * path_length);
            
            // Get point on original path
            Geom::Point point = path.pointAt(path_time);
            
            // Calculate normal at this point
            Geom::Point normal = calculateNormal(path, path_time);
            
            // Determine amplitude variation
            double variation = 1.0;
            if (use_randomness.get_value()) {
                variation *= 1.0 + (random_amplitude.get_value() / 100.0) * 
                             (Inkscape::Util::Random::instance().uniform() - 0.5) * 2.0;
            }
            
            if (use_gradient.get_value() && !gradient_path.get_pathvector().empty()) {
                // Sample gradient (implementation would depend on how you want to sample)
                // This is a simplified placeholder
                variation *= getAmplitudeVariation(point);
            }
            
            // Calculate offset
            double offset_factor = 0.0;
            if (method == ZZ_ON_PATH) {
                // Offset only every n-point
                offset_factor = (i % 2 == 0) ? variation * amp : 0;
            } else { // ZZ_ON_CENTER
                // Offset all points by half, with alternating directions
                offset_factor = (i % 2 == 0) ? variation * amp / 2.0 : -variation * amp / 2.0;
            }
            
            // Apply relative offset if needed
            if (rel_offset != 0) {
                offset_factor += rel_offset * i;
            }
            
            // Apply offset to point
            Geom::Point offset_point = point + normal * offset_factor;
            
            // Add point to result path
            if (i == 0) {
                result.start(offset_point);
            } else {
                if (smooth) {
                    // Create smooth curve (this is simplified - would need proper control points)
                    Geom::Point prev_point = result.finalPoint();
                    Geom::Point ctrl1 = prev_point + (offset_point - prev_point) / 3;
                    Geom::Point ctrl2 = offset_point - (offset_point - prev_point) / 3;
                    result.appendNew<Geom::CubicBezier>(ctrl1, ctrl2, offset_point);
                } else {
                    // Create straight line
                    result.appendNew<Geom::LineSegment>(offset_point);
                }
            }
        }
        
        // Close the path if the original was closed
        if (path.closed()) {
            result.close();
        }
        
        // Add the processed path to the output
        path_out.push_back(result);
    }
    
    // Set the output curve
    curve->set_pathvector(path_out);
}

Geom::Point LPEZigZag::calculateNormal(Geom::Path const &path, Geom::PathTime const &time)
{
    // Get tangent at the point
    Geom::Point tangent = path.tangentAt(time);
    
    // Normalize tangent
    tangent = Geom::unit_vector(tangent);
    
    // Calculate normal (perpendicular to tangent)
    Geom::Point normal(-tangent[1], tangent[0]);
    
    return normal;
}

double LPEZigZag::getAmplitudeVariation(Geom::Point const &point)
{
    // This is a placeholder - actual implementation would depend on how you want to
    // sample lightness values from the gradient path
    // For now, return a value between 0.5 and 1.5 based on position
    
    // Simple implementation: use distance to gradient path
    double min_dist = std::numeric_limits<double>::max();
    
    for (const auto &gradient_subpath : gradient_path.get_pathvector()) {
        for (Geom::Path::const_iterator it = gradient_subpath.begin(); it != gradient_subpath.end_open(); ++it) {
            Geom::Curve const &curve = *it;
            double dist = Geom::distance(point, curve.nearestPoint(point));
            min_dist = std::min(min_dist, dist);
        }
    }
    
    // Convert distance to a factor (closer = higher value)
    double factor = 1.0;
    if (min_dist < 100) {
        factor = 1.0 + (gradient_influence.get_value() / 100.0) * (1.0 - min_dist / 100.0);
    }
    
    return factor;
}

// Register the LPE with the system
LPEPathEffectEnabled<LPEZigZag> lpe_zigzag;

} // namespace LivePathEffect
} // namespace Inkscape