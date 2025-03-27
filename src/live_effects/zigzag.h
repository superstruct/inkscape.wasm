#ifndef INKSCAPE_LPE_ZIGZAG_H
#define INKSCAPE_LPE_ZIGZAG_H

#include "live_effects/effect.h"
#include "live_effects/parameter/parameter.h"
#include "live_effects/parameter/bool.h"
#include "live_effects/parameter/enum.h"
#include "live_effects/parameter/random.h"
#include "live_effects/parameter/point.h"
#include "live_effects/parameter/path.h"

namespace Inkscape {
namespace LivePathEffect {

enum OffsetMethod {
    ON_PATH,
    ON_CENTER
};

class LPEZigZag : public Effect {
public:
    LPEZigZag(LivePathEffectObject *lpeobject);
    ~LPEZigZag() override;

    Geom::PathVector doEffect_path(Geom::PathVector const &path_in) override;

private:
    ScalarParameter amplitude; // Point offset size along the normal
    ScalarParameter relative_offset; // Point offset control relative to current position
    ScalarParameter subdivisions; // How many zigzag lines (sampling frequency)
    BoolParam smooth_points; // Point interpretation (hard edges vs smooth curves)
    EnumParam<OffsetMethod> offset_method; // Offset position relation to skeleton path
    
    // Optional variation controls
    BoolParam use_randomness;
    RandomParam random_amplitude; // Random variation in amplitude
    BoolParam use_gradient;
    PathParam gradient_path; // Path to sample lightness values from
    ScalarParameter gradient_influence; // How much gradient affects amplitude
    
    // Helper methods
    Geom::Point calculateNormal(Geom::Path const &path, Geom::PathTime const &time);
    double getAmplitudeVariation(Geom::Point const &point);
};

} // namespace LivePathEffect
} // namespace Inkscape

#endif // INKSCAPE_LPE_ZIGZAG_H