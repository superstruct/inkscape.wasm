#ifndef INKSCAPE_LPE_ZIGZAG_H
#define INKSCAPE_LPE_ZIGZAG_H

#include "live_effects/effect.h"
#include "live_effects/parameter/parameter.h"
#include "live_effects/parameter/bool.h"
#include "live_effects/parameter/enum.h"
#include "live_effects/parameter/random.h"
#include "live_effects/parameter/scalar.h"
#include "live_effects/parameter/path.h"

namespace Inkscape {
namespace LivePathEffect {

enum ZigZagOffsetMethod {
    ZZ_ON_PATH,
    ZZ_ON_CENTER
};

class LPEZigZag : public Effect {
public:
    LPEZigZag(LivePathEffectObject *lpeobject);
    ~LPEZigZag() override;
    
    void doEffect(SPCurve *curve) override;
    
    // Static helper to register the LPE
    static const Util::EnumData<ZigZagOffsetMethod> ZigZagOffsetMethodData[];
    static const Util::EnumDataConverter<ZigZagOffsetMethod> ZigZagOffsetMethodConverter;

private:
    ScalarParam amplitude; // Point offset size along the normal
    ScalarParam relative_offset; // Point offset control relative to current position
    ScalarParam subdivisions; // How many zigzag lines (sampling frequency)
    BoolParam smooth_points; // Point interpretation (hard edges vs smooth curves)
    EnumParam<ZigZagOffsetMethod> offset_method; // Offset position relation to skeleton path
    
    // Optional variation controls
    BoolParam use_randomness;
    RandomParam random_amplitude; // Random variation in amplitude
    BoolParam use_gradient;
    PathParam gradient_path; // Path to sample lightness values from
    ScalarParam gradient_influence; // How much gradient affects amplitude
    
    // Helper methods
    Geom::Point calculateNormal(Geom::Path const &path, Geom::PathTime const &time);
    double getAmplitudeVariation(Geom::Point const &point);
};

} // namespace LivePathEffect
} // namespace Inkscape

#endif // INKSCAPE_LPE_ZIGZAG_H